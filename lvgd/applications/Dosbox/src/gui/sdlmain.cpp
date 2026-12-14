
/*
 *  Copyright (C) 2002-2010  The DOSBox Team
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111-1307, USA.
 */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <unistd.h>
#include <stdarg.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <string>
#include <utility>

#include "config.h"
#include "timer.h"
#include "video.h"
#include "cross.h"
#include "dosbox.h"
#include "setup.h"
#include "debug.h"
#include "mapper.h"
#include "keyboard.h"
#include "mouse.h"
#include "cpu.h"
#include "control.h"
#include "VgdKeyMapper.hpp"

#include "vgd/Display/IDisplay.hpp"
#include "vgd/Display/DisplayMode13h.hpp"
#include "vgd/Display/DisplayVesa12.hpp"
#include "vgd/Input/Keyboard.hpp"
#include "vgd/Input/Joystick.hpp"
#include "vgd/Input/Mouse.hpp"
#include "vgd/Util/UniquePtr.hpp"

#define MAPPERFILE "mapper-" VERSION ".map"

#if !(ENVIRON_INCLUDED)
extern char** environ;
#endif

#if C_SET_PRIORITY
#include <sys/resource.h>
#define PRIO_TOTAL (PRIO_MAX - PRIO_MIN)
#endif

bool ForceMode13h = true;
bool autofire = false;
bool startup_state_numlock = false;
bool startup_state_capslock = false;

enum PRIORITY_LEVELS
{
    PRIORITY_LEVEL_PAUSE,
    PRIORITY_LEVEL_LOWEST,
    PRIORITY_LEVEL_LOWER,
    PRIORITY_LEVEL_NORMAL,
    PRIORITY_LEVEL_HIGHER,
    PRIORITY_LEVEL_HIGHEST
};

static vgd::UniquePtr<vgd::IDisplay> Display;
static vgd::Keyboard Keyboard;

static vgd::Joystick VgdJoystick;
static bool VgdJoystickInitialized = false;
static bool VgdJoystickKeyStates[8] = {};

static vgd::Mouse MouseInput;
static bool MouseInitialized = false;
static bool MouseButtonState[vgd::Mouse::ButtonCount] = { false };

static VgdKeyMapper VgdMapper(VgdJoystick);

struct VideoBlockType
{
    bool active;
    bool updating;
    bool inited;
    bool wait_on_error;
    bool keyboard_inited;

    Bit16u width;
    Bit16u height;
    Bit8u bpp;

    GFX_CallBack_t callback;

    Bit8u* framebuffer;
    Bitu pitch;

    PRIORITY_LEVELS priority_focus;
    PRIORITY_LEVELS priority_nofocus;
};

static VideoBlockType VideoBlock = {};
static Bit8u VideoPalette[256 * 3] = {};
static bool VideoPaletteValid = false;

extern const char* RunningProgram;
extern bool CPU_CycleAutoAdjust;

static void PauseDOSBox(bool pressed)
{
    (void)pressed;
}

static void KillSwitch(bool pressed)
{
    if (pressed)
        throw 1;
}

static void SetPriority(PRIORITY_LEVELS level)
{
#if C_SET_PRIORITY
    if ((VideoBlock.priority_focus != VideoBlock.priority_nofocus) && getuid() != 0)
        return;
#endif

    switch (level)
    {
#ifdef C_SET_PRIORITY
        case PRIORITY_LEVEL_PAUSE:
        case PRIORITY_LEVEL_LOWEST:
            setpriority(PRIO_PGRP, 0, PRIO_MAX);
            break;

        case PRIORITY_LEVEL_LOWER:
            setpriority(PRIO_PGRP, 0, PRIO_MAX - (PRIO_TOTAL / 3));
            break;

        case PRIORITY_LEVEL_NORMAL:
            setpriority(PRIO_PGRP, 0, PRIO_MAX - (PRIO_TOTAL / 2));
            break;

        case PRIORITY_LEVEL_HIGHER:
            setpriority(PRIO_PGRP, 0, PRIO_MAX - ((3 * PRIO_TOTAL) / 5));
            break;

        case PRIORITY_LEVEL_HIGHEST:
            setpriority(PRIO_PGRP, 0, PRIO_MAX - ((3 * PRIO_TOTAL) / 4));
            break;
#endif
        default:
            break;
    }
}

static bool InitializeDisplay(Bitu width, Bitu height)
{
    if (Display.IsValid() &&
        VideoBlock.width == width &&
        VideoBlock.height == height)
        return true;

    /*
     * Shut down the existing display before constructing another one.
     * Display shutdown restores the console to text mode.
     */
    if (Display.IsValid())
    {
        Display->Shutdown();
        Display.Reset();
    }

    VideoBlock.inited = false;
    VideoBlock.updating = false;
    VideoBlock.framebuffer = NULL;
    VideoBlock.pitch = 0;

    if (width == 320 && height == 200)
    {
        vgd::UniquePtr<vgd::DisplayMode13h> newDisplay;
        newDisplay.MakeNewInstance();
        Display = std::move(newDisplay);
    }
    else if (width == 640 && (height == 400 || height == 480))
    {
        vgd::UniquePtr<vgd::DisplayVesa12> newDisplay;
        newDisplay.MakeNewInstance();
        Display = std::move(newDisplay);
    }
    else
    {
        E_Exit("VGD: Unsupported video resolution");
        return false;
    }

	DelayMilliseconds(1000);
    if (!Display->Initialize())
    {
        Display->Shutdown();
        Display.Reset();
        E_Exit("VGD: Could not initialize requested video mode");
        return false;
    }

    VideoBlock.inited = true;
    VideoBlock.width = (Bit16u)width;
    VideoBlock.height = (Bit16u)height;
    VideoBlock.bpp = 8;

    if (VideoPaletteValid && !Display->SetPalette(VideoPalette))
        E_Exit("VGD: Could not restore video palette");

    printf("VGD: Active video mode: %lux%lu\n",
        (unsigned long)width,
        (unsigned long)height);
    fflush(stdout);

    return true;
}

void GFX_SetTitle(Bit32s cycles, Bits frameskip, Bits paused)
{
    (void)cycles;
    (void)frameskip;
    (void)paused;
}

void GFX_ResetScreen(void)
{
    GFX_Stop();

    if (VideoBlock.callback)
        VideoBlock.callback(GFX_CallBackReset);

    GFX_Start();

    CPU_Reset_AutoAdjust();
}

Bitu GFX_SetSize(Bitu width, Bitu height, Bitu flags, double scalex, double scaley, GFX_CallBack_t callback)
{
    printf("VGD: Requested video mode: %lux%lu, flags=0x%lX, scale=%.2fx%.2f\n",
        (unsigned long)width,
        (unsigned long)height,
        (unsigned long)flags,
        scalex,
        scaley);
    fflush(stdout);

    if (VideoBlock.updating)
        GFX_EndUpdate(0);

    if (!(flags & GFX_CAN_8))
        E_Exit("VGD: Only 8-bit video modes are supported");

    if (ForceMode13h)
    {
        if (width < 320 || height < 200)
            E_Exit("VGD: Mode 13h requires a source of at least 320x200");

        InitializeDisplay(320, 200);
    }
    else
    {
        if ((width != 320 || height != 200) &&
            (width != 640 || (height != 480 && height != 400)))
            E_Exit("VGD: Supported video modes are 320x200, 640x400 and 640x480");

        InitializeDisplay(width, height);
    }

    VideoBlock.callback = callback;
    VideoBlock.framebuffer = NULL;
    VideoBlock.pitch = 0;

    if (VideoBlock.active)
        GFX_Start();

    return GFX_CAN_8 | GFX_CAN_RANDOM;
}

bool GFX_StartUpdate(Bit8u*& pixels, Bitu& pitch)
{
    if (!VideoBlock.active || VideoBlock.updating || !Display.IsValid())
        return false;

    pixels = Display->GetBackBuffer();

    if (!pixels)
        return false;

    pitch = Display->GetBackBufferPitch();

    VideoBlock.framebuffer = pixels;
    VideoBlock.pitch = pitch;
    VideoBlock.updating = true;

    return true;
}

void GFX_EndUpdate(const Bit16u* changedLines)
{
    (void)changedLines;

    if (!VideoBlock.updating)
        return;

    VideoBlock.updating = false;

    if (!Display.IsValid() || !Display->Present())
        E_Exit("VGD: Could not present video framebuffer");

    VideoBlock.framebuffer = NULL;
}

void GFX_SetPalette(Bitu start, Bitu count, GFX_PalEntry* entries)
{
    if (!entries || start + count > 256)
        E_Exit("VGD: Invalid VGA palette range");

    for (Bitu i = 0; i < count; i++)
    {
        Bitu index = start + i;
        VideoPalette[index * 3 + 0] = entries[i].r;
        VideoPalette[index * 3 + 1] = entries[i].g;
        VideoPalette[index * 3 + 2] = entries[i].b;
    }

    VideoPaletteValid = true;

    if (Display.IsValid() && !Display->SetPalette(VideoPalette))
        E_Exit("VGD: Could not set video palette");
}

Bitu GFX_GetRGB(Bit8u red, Bit8u green, Bit8u blue)
{
    (void)red;
    (void)green;
    (void)blue;
    return 0;
}

void GFX_Stop(void)
{
    if (VideoBlock.updating)
        GFX_EndUpdate(0);

    VideoBlock.active = false;
}

void GFX_Start(void)
{
    VideoBlock.active = true;
}

void GUI_ShutDown(Section* sec = NULL)
{
    (void)sec;

    VideoBlock.active = false;
    VideoBlock.updating = false;
    VideoBlock.framebuffer = NULL;
    VideoBlock.pitch = 0;

    if (VideoBlock.keyboard_inited)
    {
        Keyboard.Shutdown();
        VideoBlock.keyboard_inited = false;
    }

    if (MouseInitialized)
    {
        MouseInput.Shutdown();
        MouseInitialized = false;
    }
    memset(MouseButtonState, 0, sizeof(MouseButtonState));
    
    if (VgdJoystickInitialized)
    {
        VgdJoystick.Shutdown();
        VgdJoystickInitialized = false;
    }

    if (Display.IsValid())
    {
        Display->Shutdown();
        Display.Reset();
    }

    VideoBlock.inited = false;
}

static void GUI_StartUp(Section* sec)
{
    sec->AddDestroyFunction(&GUI_ShutDown);

    Section_prop* section = static_cast<Section_prop*>(sec);

    VideoBlock.active = false;
    VideoBlock.updating = false;
    VideoBlock.inited = false;
    VideoBlock.keyboard_inited = false;
    VideoBlock.framebuffer = NULL;
    VideoBlock.pitch = 0;
    VideoBlock.width = 0;
    VideoBlock.height = 0;
    VideoBlock.bpp = 0;

    if (!Keyboard.Initialize())
        E_Exit("Could not initialize VGD keyboard");

    VgdJoystickInitialized = VgdJoystick.Initialize();

    MouseInitialized = MouseInput.Initialize();
    if (!MouseInitialized)
        LOG_MSG("VGD: Unable to initialize mouse");

    if (VgdJoystickInitialized)
    {
        VgdJoystick.SetDeadZone(12000);
    }

    VgdMapper.LoadForExecutable(DOS_GetExecutableHostPath());

    VideoBlock.keyboard_inited = true;
    VideoBlock.active = true;
    VideoBlock.wait_on_error = section->Get_bool("waitonerror");

    Prop_multival* priority = section->Get_multival("priority");

    std::string focus = priority->GetSection()->Get_string("active");
    std::string notfocus = priority->GetSection()->Get_string("inactive");

    VideoBlock.priority_focus = PRIORITY_LEVEL_HIGHER;
    VideoBlock.priority_nofocus = PRIORITY_LEVEL_NORMAL;

    if (focus == "lowest") VideoBlock.priority_focus = PRIORITY_LEVEL_LOWEST;
    else if (focus == "lower") VideoBlock.priority_focus = PRIORITY_LEVEL_LOWER;
    else if (focus == "normal") VideoBlock.priority_focus = PRIORITY_LEVEL_NORMAL;
    else if (focus == "higher") VideoBlock.priority_focus = PRIORITY_LEVEL_HIGHER;
    else if (focus == "highest") VideoBlock.priority_focus = PRIORITY_LEVEL_HIGHEST;

    if (notfocus == "lowest") VideoBlock.priority_nofocus = PRIORITY_LEVEL_LOWEST;
    else if (notfocus == "lower") VideoBlock.priority_nofocus = PRIORITY_LEVEL_LOWER;
    else if (notfocus == "normal") VideoBlock.priority_nofocus = PRIORITY_LEVEL_NORMAL;
    else if (notfocus == "higher") VideoBlock.priority_nofocus = PRIORITY_LEVEL_HIGHER;
    else if (notfocus == "highest") VideoBlock.priority_nofocus = PRIORITY_LEVEL_HIGHEST;
    else if (notfocus == "pause") VideoBlock.priority_nofocus = PRIORITY_LEVEL_PAUSE;

    SetPriority(VideoBlock.priority_focus);

    MAPPER_AddHandler(KillSwitch, MK_f9, MMOD1, "shutdown", "ShutDown");

#if !C_DEBUG
    MAPPER_AddHandler(&PauseDOSBox, MK_pause, MMOD2, "pause", "Pause");
#endif
}

void GFX_LosingFocus(void)
{
    MAPPER_LosingFocus();
}

static KBD_KEYS GetDOSBoxKey(vgd::Keyboard::Key key)
{
    using K = vgd::Keyboard;

    switch (key)
    {
        case K::Key1: return KBD_1;
        case K::Key2: return KBD_2;
        case K::Key3: return KBD_3;
        case K::Key4: return KBD_4;
        case K::Key5: return KBD_5;
        case K::Key6: return KBD_6;
        case K::Key7: return KBD_7;
        case K::Key8: return KBD_8;
        case K::Key9: return KBD_9;
        case K::Key0: return KBD_0;

        case K::KeyQ: return KBD_q;
        case K::KeyW: return KBD_w;
        case K::KeyE: return KBD_e;
        case K::KeyR: return KBD_r;
        case K::KeyT: return KBD_t;
        case K::KeyY: return KBD_y;
        case K::KeyU: return KBD_u;
        case K::KeyI: return KBD_i;
        case K::KeyO: return KBD_o;
        case K::KeyP: return KBD_p;

        case K::KeyA: return KBD_a;
        case K::KeyS: return KBD_s;
        case K::KeyD: return KBD_d;
        case K::KeyF: return KBD_f;
        case K::KeyG: return KBD_g;
        case K::KeyH: return KBD_h;
        case K::KeyJ: return KBD_j;
        case K::KeyK: return KBD_k;
        case K::KeyL: return KBD_l;
        case K::KeyZ: return KBD_z;
        case K::KeyX: return KBD_x;
        case K::KeyC: return KBD_c;
        case K::KeyV: return KBD_v;
        case K::KeyB: return KBD_b;
        case K::KeyN: return KBD_n;
        case K::KeyM: return KBD_m;

        case K::KeyF1: return KBD_f1;
        case K::KeyF2: return KBD_f2;
        case K::KeyF3: return KBD_f3;
        case K::KeyF4: return KBD_f4;
        case K::KeyF5: return KBD_f5;
        case K::KeyF6: return KBD_f6;
        case K::KeyF7: return KBD_f7;
        case K::KeyF8: return KBD_f8;
        case K::KeyF9: return KBD_f9;
        case K::KeyF10: return KBD_f10;
        case K::KeyF11: return KBD_f11;
        case K::KeyF12: return KBD_f12;

        case K::KeyEscape: return KBD_esc;
        case K::KeyTab: return KBD_tab;
        case K::KeyBackspace: return KBD_backspace;
        case K::KeyEnter: return KBD_enter;
        case K::KeySpace: return KBD_space;

        case K::KeyLeftAlt: return KBD_leftalt;
        case K::KeyRightAlt: return KBD_rightalt;
        case K::KeyLeftCtrl: return KBD_leftctrl;
        case K::KeyRightCtrl: return KBD_rightctrl;
        case K::KeyLeftShift: return KBD_leftshift;
        case K::KeyRightShift: return KBD_rightshift;

        case K::KeyCapsLock: return KBD_capslock;
        case K::KeyScrollLock: return KBD_scrolllock;
        case K::KeyNumLock: return KBD_numlock;

        case K::KeyGrave: return KBD_grave;
        case K::KeyMinus: return KBD_minus;
        case K::KeyEquals: return KBD_equals;
        case K::KeyBackslash: return KBD_backslash;
        case K::KeyLeftBracket: return KBD_leftbracket;
        case K::KeyRightBracket: return KBD_rightbracket;
        case K::KeySemicolon: return KBD_semicolon;
        case K::KeyApostrophe: return KBD_quote;
        case K::KeyPeriod: return KBD_period;
        case K::KeyComma: return KBD_comma;
        case K::KeySlash: return KBD_slash;

        case K::KeyInsert: return KBD_insert;
        case K::KeyHome: return KBD_home;
        case K::KeyPageUp: return KBD_pageup;
        case K::KeyDelete: return KBD_delete;
        case K::KeyEnd: return KBD_end;
        case K::KeyPageDown: return KBD_pagedown;

        case K::KeyLeft: return KBD_left;
        case K::KeyUp: return KBD_up;
        case K::KeyDown: return KBD_down;
        case K::KeyRight: return KBD_right;

        case K::KeyKeypad1: return KBD_kp1;
        case K::KeyKeypad2: return KBD_kp2;
        case K::KeyKeypad3: return KBD_kp3;
        case K::KeyKeypad4: return KBD_kp4;
        case K::KeyKeypad5: return KBD_kp5;
        case K::KeyKeypad6: return KBD_kp6;
        case K::KeyKeypad7: return KBD_kp7;
        case K::KeyKeypad8: return KBD_kp8;
        case K::KeyKeypad9: return KBD_kp9;
        case K::KeyKeypad0: return KBD_kp0;
        case K::KeyKeypadMultiply: return KBD_kpmultiply;
        case K::KeyKeypadMinus: return KBD_kpminus;
        case K::KeyKeypadPlus: return KBD_kpplus;
        case K::KeyKeypadPeriod: return KBD_kpperiod;

        default:
            return KBD_NONE;
    }
}

void MAPPER_ReloadVgdKeyMap(void)
{
    VgdMapper.LoadForExecutable(DOS_GetExecutableHostPath());
}

static void ProcessMouseEvents(void)
{
    if (!MouseInitialized)
        return;

    MouseInput.Update();

    int deltaX = MouseInput.GetDeltaX();
    int deltaY = MouseInput.GetDeltaY();

    if (deltaX || deltaY)
    {
        Mouse_CursorMoved(
            static_cast<float>(deltaX),
            static_cast<float>(deltaY),
            0.0f,
            0.0f,
            true);
    }

    for (int button = 0; button < vgd::Mouse::ButtonCount; ++button)
    {
        bool pressed = MouseInput.IsDown(
            static_cast<vgd::Mouse::Button>(button));

        if (pressed == MouseButtonState[button])
            continue;

        if (pressed)
            Mouse_ButtonPressed(button);
        else
            Mouse_ButtonReleased(button);

        MouseButtonState[button] = pressed;
    }
}

void GFX_Events(void)
{
    static bool consoleActive = true;

    Keyboard.Update();
    ProcessMouseEvents();

    bool active = Keyboard.IsConsoleActive();

    if (active != consoleActive)
    {
        consoleActive = active;

        if (!active)
        {
            GFX_LosingFocus();
            KEYBOARD_ClrBuffer();
        }
    }

    VgdMapper.Update(active);

    if (!active)
        return;

    while (Keyboard.HasEvent())
    {
        vgd::Keyboard::Event event = Keyboard.ReadEvent();

        if (event.type != vgd::Keyboard::EventKeyDown &&
            event.type != vgd::Keyboard::EventKeyUp)
            continue;

        KBD_KEYS key = GetDOSBoxKey(event.key);

        if (key != KBD_NONE)
            KEYBOARD_AddKey(key, event.type == vgd::Keyboard::EventKeyDown);
    }

    MAPPER_UpdateJoysticks();
}

static bool no_stdout = false;

void GFX_ShowMsg(char const* format, ...)
{
    char buffer[512];

    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer) - 2, format, args);
    va_end(args);

    size_t length = strlen(buffer);

    if (length < sizeof(buffer) - 1)
    {
        buffer[length++] = '\n';
        buffer[length] = '\0';
    }

    if (!no_stdout)
        printf("%s", buffer);
}

void Config_Add_VGD(void)
{
    Section_prop* section = control->AddSection_prop("vgd", &GUI_StartUp);
    section->AddInitFunction(&MAPPER_StartUp);

    Prop_bool* booleanProperty;
    Prop_string* stringProperty;
    Prop_multival* multiProperty;

    booleanProperty = section->Add_bool("waitonerror", Property::Changeable::Always, true);
    booleanProperty->Set_help("Wait before closing the console if DOSBox has an error.");

    multiProperty = section->Add_multi("priority", Property::Changeable::Always, ",");
    multiProperty->SetValue("higher,normal");
    multiProperty->Set_help("Priority levels for DOSBox.");

    const char* activePriorities[] = { "lowest", "lower", "normal", "higher", "highest", "pause", 0 };
    const char* inactivePriorities[] = { "lowest", "lower", "normal", "higher", "highest", "pause", 0 };

    stringProperty = multiProperty->GetSection()->Add_string("active", Property::Changeable::Always, "higher");
    stringProperty->Set_values(activePriorities);

    stringProperty = multiProperty->GetSection()->Add_string("inactive", Property::Changeable::Always, "normal");
    stringProperty->Set_values(inactivePriorities);

    stringProperty = section->Add_path("mapperfile", Property::Changeable::Always, MAPPERFILE);
    stringProperty->Set_help("File used to load and save key/event mappings.");
}

static void show_warning(char const* message)
{
    printf("%s", message);
}

static void launcheditor(void)
{
    std::string path, file;

    Cross::CreatePlatformConfigDir(path);
    Cross::GetPlatformConfigName(file);
    path += file;

    FILE* f = fopen(path.c_str(), "r");

    if (!f && !control->PrintConfig(path.c_str()))
    {
        printf("tried creating %s. but failed.\n", path.c_str());
        exit(1);
    }

    if (f)
        fclose(f);

    std::string edit;

    while (control->cmdline->FindString("-editconf", edit, true))
        execlp(edit.c_str(), edit.c_str(), path.c_str(), (char*)0);

    printf("can't find editor(s) specified at the command line.\n");
    exit(1);
}

static void launchcaptures(std::string const& edit)
{
    std::string path, file;
    Section* section = control->GetSection("dosbox");

    if (section)
        file = section->GetPropValue("captures");

    if (!section || file == NO_SUCH_PROPERTY)
    {
        printf("Config system messed up.\n");
        exit(1);
    }

    Cross::CreatePlatformConfigDir(path);
    path += file;
    Cross::CreateDir(path);

    struct stat cstat;

    if (stat(path.c_str(), &cstat) || (cstat.st_mode & S_IFDIR) == 0)
    {
        printf("%s doesn't exist or isn't a directory.\n", path.c_str());
        exit(1);
    }

    execlp(edit.c_str(), edit.c_str(), path.c_str(), (char*)0);

    printf("can't find filemanager %s\n", edit.c_str());
    exit(1);
}

static void printconfiglocation(void)
{
    std::string path, file;

    Cross::CreatePlatformConfigDir(path);
    Cross::GetPlatformConfigName(file);
    path += file;

    FILE* f = fopen(path.c_str(), "r");

    if (!f && !control->PrintConfig(path.c_str()))
    {
        printf("tried creating %s. but failed", path.c_str());
        exit(1);
    }

    if (f)
        fclose(f);

    printf("%s\n", path.c_str());
    exit(0);
}

static void eraseconfigfile(void)
{
    FILE* f = fopen("dosbox.conf", "r");

    if (f)
    {
        fclose(f);
        show_warning("Warning: dosbox.conf exists in current working directory.\nThis will override the configuration file at runtime.\n");
    }

    std::string path, file;

    Cross::GetPlatformConfigDir(path);
    Cross::GetPlatformConfigName(file);
    path += file;

    f = fopen(path.c_str(), "r");

    if (!f)
        exit(0);

    fclose(f);
    unlink(path.c_str());
    exit(0);
}

static void erasemapperfile(void)
{
    FILE* g = fopen("dosbox.conf", "r");

    if (g)
    {
        fclose(g);
        show_warning("Warning: dosbox.conf exists in current working directory.\nKeymapping might not be properly reset.\nPlease reset configuration as well and delete the dosbox.conf.\n");
    }

    std::string path, file = MAPPERFILE;

    Cross::GetPlatformConfigDir(path);
    path += file;

    FILE* f = fopen(path.c_str(), "r");

    if (!f)
        exit(0);

    fclose(f);
    unlink(path.c_str());
    exit(0);
}

static struct termios OriginalTerminalState;
static bool OriginalTerminalStateValid = false;

static void SaveTerminalState(void)
{
    OriginalTerminalStateValid = (tcgetattr(STDIN_FILENO, &OriginalTerminalState) == 0);
}

static void RestoreTerminalState(void)
{
    if (OriginalTerminalStateValid)
    {
        tcsetattr(STDIN_FILENO, TCSANOW, &OriginalTerminalState);
        OriginalTerminalStateValid = false;
    }
}

int main(int argc, char* argv[])
{
	SaveTerminalState();

    try
    {
        ForceMode13h = true;

        for (int i = 1; i < argc; )
        {
            if (strcmp(argv[i], "-vesa") == 0)
            {
                ForceMode13h = false;

                for (int j = i; j < argc - 1; j++)
                    argv[j] = argv[j + 1];

                argv[--argc] = NULL;
            }
            else
            {
                i++;
            }
        }

        CommandLine com_line(argc, argv);
        Config myconf(&com_line);
        control = &myconf;

        Config_Add_VGD();
        DOSBOX_Init();

        std::string editor;

        if (control->cmdline->FindString("-editconf", editor, false))
            launcheditor();

        if (control->cmdline->FindString("-opencaptures", editor, true))
            launchcaptures(editor);

        if (control->cmdline->FindExist("-eraseconf") ||
            control->cmdline->FindExist("-resetconf"))
            eraseconfigfile();

        if (control->cmdline->FindExist("-erasemapper") ||
            control->cmdline->FindExist("-resetmapper"))
            erasemapperfile();

        if (control->cmdline->FindExist("-version") ||
            control->cmdline->FindExist("--version"))
        {
            printf("\nDOSBox version %s, copyright 2002-2010 DOSBox Team.\n\n", VERSION);
            printf("DOSBox is written by the DOSBox Team (See AUTHORS file)\n");
            printf("DOSBox comes with ABSOLUTELY NO WARRANTY. This is free software,\n");
            printf("and you are welcome to redistribute it under certain conditions;\n");
            printf("please read the COPYING file thoroughly before doing so.\n\n");
            return 0;
        }

        if (control->cmdline->FindExist("-printconf"))
            printconfiglocation();

#if C_DEBUG
        DEBUG_SetupConsole();
#endif

        LOG_MSG("DOSBox version %s", VERSION);
        LOG_MSG("Copyright 2002-2010 DOSBox Team, published under GNU GPL.");
        LOG_MSG("---");

        std::string config_file;
        std::string config_path;
        bool parsed_anyconfigfile = false;

        if (control->cmdline->FindExist("-userconf", true))
        {
            config_file.clear();
            Cross::GetPlatformConfigDir(config_path);
            Cross::GetPlatformConfigName(config_file);
            config_path += config_file;

            if (control->ParseConfigFile(config_path.c_str()))
                parsed_anyconfigfile = true;

            if (!parsed_anyconfigfile)
            {
                config_file.clear();
                Cross::CreatePlatformConfigDir(config_path);
                Cross::GetPlatformConfigName(config_file);
                config_path += config_file;

                if (control->PrintConfig(config_path.c_str()))
                {
                    LOG_MSG("CONFIG: Generating default configuration.\nWriting it to %s", config_path.c_str());

                    if (control->ParseConfigFile(config_path.c_str()))
                        parsed_anyconfigfile = true;
                }
            }
        }

        while (control->cmdline->FindString("-conf", config_file, true))
        {
            if (control->ParseConfigFile(config_file.c_str()))
                parsed_anyconfigfile = true;
        }

        config_file = "dosbox.conf";

        if (!parsed_anyconfigfile && control->ParseConfigFile(config_file.c_str()))
            parsed_anyconfigfile = true;

        if (!parsed_anyconfigfile)
        {
            config_file.clear();
            Cross::GetPlatformConfigDir(config_path);
            Cross::GetPlatformConfigName(config_file);
            config_path += config_file;

            if (control->ParseConfigFile(config_path.c_str()))
                parsed_anyconfigfile = true;
        }

        if (!parsed_anyconfigfile)
        {
            config_file.clear();
            Cross::CreatePlatformConfigDir(config_path);
            Cross::GetPlatformConfigName(config_file);
            config_path += config_file;

            if (control->PrintConfig(config_path.c_str()))
            {
                LOG_MSG("CONFIG: Generating default configuration.\nWriting it to %s", config_path.c_str());
                control->ParseConfigFile(config_path.c_str());
            }
            else
            {
                LOG_MSG("CONFIG: Using default settings. Create a configfile to change them");
            }
        }

#if (ENVIRON_LINKED)
        control->ParseEnv(environ);
#endif

        control->Init();
        MAPPER_Init();

        if (control->cmdline->FindExist("-startmapper"))
            MAPPER_RunInternal();

        control->StartUp();
    }
    catch (char* error)
    {
        GFX_ShowMsg("Exit to error: %s", error);
        fflush(NULL);

        if (VideoBlock.wait_on_error)
        {
#if C_DEBUG
            GFX_ShowMsg("Press enter to continue");
            fflush(NULL);
            fgetc(stdin);
#endif
        }
    }
    catch (int)
    {
        /* Killswitch requested shutdown. */
    }
    catch (...)
    {
        GUI_ShutDown();
        throw;
    }

    GUI_ShutDown();
	RestoreTerminalState();

    return 0;
}

void GFX_GetSize(int& width, int& height, bool& fullscreen)
{
    if (Display.IsValid())
    {
        width = Display->GetWidth();
        height = Display->GetHeight();
    }
    else
    {
        width = 320;
        height = 200;
    }

    fullscreen = true;
}

Bitu GFX_GetBestMode(Bitu flags)
{
    if (!(flags & GFX_CAN_8))
        return 0;

    return GFX_CAN_8 | GFX_CAN_RANDOM;
}

void Mouse_AutoLock(bool enable)
{
    (void)enable;
}

void GFX_SetTitle(Bit32s cycles, Bits frameskip, bool paused){
	(void)cycles;
	(void)frameskip;
	(void)paused;
}
