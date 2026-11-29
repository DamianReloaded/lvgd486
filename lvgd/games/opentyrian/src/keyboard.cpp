/*
 * OpenTyrian: A modern cross-platform port of Tyrian
 * Copyright (C) The OpenTyrian Development Team
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */
#include "keyboard.h"

#include "joystick.h"
#include "mouse.h"

#include "nortsong.h"
#include "opentyr.h"

#include "vgd/Input/Keyboard.hpp"

#include <assert.h>
#include <chrono>
#include <string.h>
#include <thread>

#define INPUT_POLL_INTERVAL 10

namespace
{
    static vgd::Keyboard* KeyboardDevice = NULL;
    static vgd::Mouse* MouseDevice = NULL;

    static KeyboardInput keyboardInputs[32];
    static size_t keyboardInputsFront;
    static size_t keyboardInputsBack;
    static size_t keyboardInputsCount;

    static MouseInput mouseInputs[4];
    static size_t mouseInputsFront;
    static size_t mouseInputsBack;
    static size_t mouseInputsCount;
    static bool mouseHasMotionInput;

    static bool mouseRelativeEnabled;
    static Sint32 mouseWindowXRelative;
    static Sint32 mouseWindowYRelative;

    static Uint16 GetModifiers()
    {
        Uint16 mod = KMOD_NONE;

        if (KeyboardDevice->IsDown(vgd::Keyboard::KeyLeftShift) ||
            KeyboardDevice->IsDown(vgd::Keyboard::KeyRightShift))
        {
            mod |= KMOD_SHIFT;
        }

        if (KeyboardDevice->IsDown(vgd::Keyboard::KeyLeftCtrl) ||
            KeyboardDevice->IsDown(vgd::Keyboard::KeyRightCtrl))
        {
            mod |= KMOD_CTRL;
        }

        if (KeyboardDevice->IsDown(vgd::Keyboard::KeyLeftAlt) ||
            KeyboardDevice->IsDown(vgd::Keyboard::KeyRightAlt))
        {
            mod |= KMOD_ALT;
        }

        return mod;
    }

    static SDL_Scancode GetScanCode(vgd::Keyboard::Key key)
    {
        using K = vgd::Keyboard;

        switch (key)
        {
            case K::KeyA: return SDL_SCANCODE_A;
            case K::KeyB: return SDL_SCANCODE_B;
            case K::KeyC: return SDL_SCANCODE_C;
            case K::KeyD: return SDL_SCANCODE_D;
            case K::KeyE: return SDL_SCANCODE_E;
            case K::KeyF: return SDL_SCANCODE_F;
            case K::KeyG: return SDL_SCANCODE_G;
            case K::KeyH: return SDL_SCANCODE_H;
            case K::KeyI: return SDL_SCANCODE_I;
            case K::KeyJ: return SDL_SCANCODE_J;
            case K::KeyK: return SDL_SCANCODE_K;
            case K::KeyL: return SDL_SCANCODE_L;
            case K::KeyM: return SDL_SCANCODE_M;
            case K::KeyN: return SDL_SCANCODE_N;
            case K::KeyO: return SDL_SCANCODE_O;
            case K::KeyP: return SDL_SCANCODE_P;
            case K::KeyQ: return SDL_SCANCODE_Q;
            case K::KeyR: return SDL_SCANCODE_R;
            case K::KeyS: return SDL_SCANCODE_S;
            case K::KeyT: return SDL_SCANCODE_T;
            case K::KeyU: return SDL_SCANCODE_U;
            case K::KeyV: return SDL_SCANCODE_V;
            case K::KeyW: return SDL_SCANCODE_W;
            case K::KeyX: return SDL_SCANCODE_X;
            case K::KeyY: return SDL_SCANCODE_Y;
            case K::KeyZ: return SDL_SCANCODE_Z;

            case K::Key1: return SDL_SCANCODE_1;
            case K::Key2: return SDL_SCANCODE_2;
            case K::Key3: return SDL_SCANCODE_3;
            case K::Key4: return SDL_SCANCODE_4;
            case K::Key5: return SDL_SCANCODE_5;
            case K::Key6: return SDL_SCANCODE_6;
            case K::Key7: return SDL_SCANCODE_7;
            case K::Key8: return SDL_SCANCODE_8;
            case K::Key9: return SDL_SCANCODE_9;
            case K::Key0: return SDL_SCANCODE_0;

            case K::KeyEscape: return SDL_SCANCODE_ESCAPE;
            case K::KeyEnter: return SDL_SCANCODE_RETURN;
            case K::KeyBackspace: return SDL_SCANCODE_BACKSPACE;
            case K::KeyTab: return SDL_SCANCODE_TAB;
            case K::KeySpace: return SDL_SCANCODE_SPACE;
            case K::KeyMinus: return SDL_SCANCODE_MINUS;
            case K::KeyEquals: return SDL_SCANCODE_EQUALS;
            case K::KeyLeftBracket: return SDL_SCANCODE_LEFTBRACKET;
            case K::KeyRightBracket: return SDL_SCANCODE_RIGHTBRACKET;
            case K::KeyBackslash: return SDL_SCANCODE_BACKSLASH;
            case K::KeySemicolon: return SDL_SCANCODE_SEMICOLON;
            case K::KeyApostrophe: return SDL_SCANCODE_APOSTROPHE;
            case K::KeyGrave: return SDL_SCANCODE_GRAVE;
            case K::KeyComma: return SDL_SCANCODE_COMMA;
            case K::KeyPeriod: return SDL_SCANCODE_PERIOD;
            case K::KeySlash: return SDL_SCANCODE_SLASH;

            case K::KeyCapsLock: return SDL_SCANCODE_CAPSLOCK;
            case K::KeyF1: return SDL_SCANCODE_F1;
            case K::KeyF2: return SDL_SCANCODE_F2;
            case K::KeyF3: return SDL_SCANCODE_F3;
            case K::KeyF4: return SDL_SCANCODE_F4;
            case K::KeyF5: return SDL_SCANCODE_F5;
            case K::KeyF6: return SDL_SCANCODE_F6;
            case K::KeyF7: return SDL_SCANCODE_F7;
            case K::KeyF8: return SDL_SCANCODE_F8;
            case K::KeyF9: return SDL_SCANCODE_F9;
            case K::KeyF10: return SDL_SCANCODE_F10;
            case K::KeyF11: return SDL_SCANCODE_F11;
            case K::KeyF12: return SDL_SCANCODE_F12;

            case K::KeyNumLock: return SDL_SCANCODE_NUMLOCKCLEAR;
            case K::KeyScrollLock: return SDL_SCANCODE_SCROLLLOCK;
            case K::KeyKeypadMultiply: return SDL_SCANCODE_KP_MULTIPLY;
            case K::KeyKeypadMinus: return SDL_SCANCODE_KP_MINUS;
            case K::KeyKeypadPlus: return SDL_SCANCODE_KP_PLUS;
            case K::KeyKeypad7: return SDL_SCANCODE_KP_7;
            case K::KeyKeypad8: return SDL_SCANCODE_KP_8;
            case K::KeyKeypad9: return SDL_SCANCODE_KP_9;
            case K::KeyKeypad4: return SDL_SCANCODE_KP_4;
            case K::KeyKeypad5: return SDL_SCANCODE_KP_5;
            case K::KeyKeypad6: return SDL_SCANCODE_KP_6;
            case K::KeyKeypad1: return SDL_SCANCODE_KP_1;
            case K::KeyKeypad2: return SDL_SCANCODE_KP_2;
            case K::KeyKeypad3: return SDL_SCANCODE_KP_3;
            case K::KeyKeypad0: return SDL_SCANCODE_KP_0;
            case K::KeyKeypadPeriod: return SDL_SCANCODE_KP_PERIOD;

            case K::KeyLeftCtrl: return SDL_SCANCODE_LCTRL;
            case K::KeyRightCtrl: return SDL_SCANCODE_RCTRL;
            case K::KeyLeftShift: return SDL_SCANCODE_LSHIFT;
            case K::KeyRightShift: return SDL_SCANCODE_RSHIFT;
            case K::KeyLeftAlt: return SDL_SCANCODE_LALT;
            case K::KeyRightAlt: return SDL_SCANCODE_RALT;

            case K::KeyInsert: return SDL_SCANCODE_INSERT;
            case K::KeyDelete: return SDL_SCANCODE_DELETE;
            case K::KeyHome: return SDL_SCANCODE_HOME;
            case K::KeyEnd: return SDL_SCANCODE_END;
            case K::KeyPageUp: return SDL_SCANCODE_PAGEUP;
            case K::KeyPageDown: return SDL_SCANCODE_PAGEDOWN;
            case K::KeyUp: return SDL_SCANCODE_UP;
            case K::KeyDown: return SDL_SCANCODE_DOWN;
            case K::KeyLeft: return SDL_SCANCODE_LEFT;
            case K::KeyRight: return SDL_SCANCODE_RIGHT;

            default: return SDL_SCANCODE_UNKNOWN;
        }
    }

    static SDL_Keycode GetKeySymbol(vgd::Keyboard::Key key)
    {
        SDL_Scancode scanCode = GetScanCode(key);

        if (scanCode >= SDL_SCANCODE_A && scanCode <= SDL_SCANCODE_Z)
        {
            return 'a' + (scanCode - SDL_SCANCODE_A);
        }

        if (scanCode >= SDL_SCANCODE_1 && scanCode <= SDL_SCANCODE_9)
        {
            return '1' + (scanCode - SDL_SCANCODE_1);
        }

        if (scanCode == SDL_SCANCODE_0)
        {
            return '0';
        }

        if (scanCode == SDL_SCANCODE_SPACE)
        {
            return ' ';
        }

        if (scanCode == SDL_SCANCODE_RETURN)
        {
            return '\r';
        }

        return scanCode == SDL_SCANCODE_UNKNOWN ? -1 : (0x40000000 | scanCode);
    }

    static void AddKeyboardInput(const KeyboardInput& input)
    {
        if (keyboardInputsCount >= COUNTOF(keyboardInputs))
        {
            return;
        }

        keyboardInputs[keyboardInputsBack] = input;
        keyboardInputsBack = (keyboardInputsBack + 1) % COUNTOF(keyboardInputs);
        ++keyboardInputsCount;
    }

    static void UpdateKeyState(vgd::Keyboard::Key key, bool down)
    {
        SDL_Scancode scanCode = GetScanCode(key);

        if (scanCode < SDL_NUM_SCANCODES)
        {
            keysactive[scanCode] = down;
        }

        SDL_Keycode sym = GetKeySymbol(key);

        for (size_t i = 0; i < COUNTOF(lordKeySyms); ++i)
        {
            if (sym == lordKeySyms[i])
            {
                lordKeySymsDown[i] = down;
            }
        }
    }

    static void ProcessKeyboardEvents()
    {
        while (KeyboardDevice->HasEvent())
        {
            vgd::Keyboard::Event event = KeyboardDevice->ReadEvent();

            if (event.type == vgd::Keyboard::EventKeyDown)
            {
                UpdateKeyState(event.key, true);

                KeyboardInput input;
                input.sym = GetKeySymbol(event.key);
                input.scancode = GetScanCode(event.key);
                input.mod = GetModifiers();
                input.ch = 0;

                AddKeyboardInput(input);
                mouseInactive = true;

                if (event.key == vgd::Keyboard::KeyEscape)
                {
                    ESCPressed = true;
                }
            }
            else if (event.type == vgd::Keyboard::EventKeyUp)
            {
                UpdateKeyState(event.key, false);
            }
            else if (event.type == vgd::Keyboard::EventCharacter)
            {
                KeyboardInput input;
                input.sym = -1;
                input.scancode = 0xFFFF;
                input.mod = GetModifiers();
                input.ch = event.character;

                AddKeyboardInput(input);
            }
        }
    }

    static void SleepMilliseconds(Uint32 milliseconds)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
    }

    static void PollInput()
    {
        //NETWORK_KEEP_ALIVE();
        push_joysticks_as_keyboard();
        handleInput();
    }
}

JE_boolean ESCPressed;
bool windowHasFocus;
bool keysactive[SDL_NUM_SCANCODES];

const SDL_Keycode lordKeySyms[4] = { SDLK_l, SDLK_o, SDLK_r, SDLK_d };
bool lordKeySymsDown[4] = { false, false, false, false };

Sint32 mouseX;
Sint32 mouseY;
Uint8 mouseButtonsDown;

void init_keyboard(void)
{
    if (!KeyboardDevice->Initialize())
    {
        fprintf(stderr, "Failed to initialize vgd keyboard\n");
        exit(EXIT_FAILURE);
    }

    memset(keysactive, 0, sizeof(keysactive));
    memset(lordKeySymsDown, 0, sizeof(lordKeySymsDown));

    keyboardClearInput();
    mouseClearInput();

    windowHasFocus = KeyboardDevice->IsConsoleActive();
    ESCPressed = false;
}

bool keyboardHasInput(void)
{
    return keyboardInputsCount > 0;
}

bool keyboardGetInput(KeyboardInput* out_input)
{
    if (keyboardInputsCount == 0)
    {
        return false;
    }

    assert(keyboardInputsFront < COUNTOF(keyboardInputs));

    if (out_input != NULL)
    {
        *out_input = keyboardInputs[keyboardInputsFront];
    }

    keyboardInputsFront = (keyboardInputsFront + 1) % COUNTOF(keyboardInputs);
    --keyboardInputsCount;

    return true;
}

void keyboardClearInput(void)
{
    keyboardInputsFront = 0;
    keyboardInputsBack = 0;
    keyboardInputsCount = 0;
}

bool mouseHasInput(InputFlags flags)
{
    return mouseInputsCount > 0 ||
        ((flags & INPUT_NO_MOTION) == 0 && mouseHasMotionInput);
}

bool mouseGetInput(InputFlags flags, MouseInput* out_input)
{
    if (mouseInputsCount > 0)
    {
        assert(mouseInputsFront < COUNTOF(mouseInputs));

        if (out_input != NULL)
        {
            *out_input = mouseInputs[mouseInputsFront];
        }

        mouseInputsFront = (mouseInputsFront + 1) % COUNTOF(mouseInputs);
        --mouseInputsCount;
        return true;
    }

    if ((flags & INPUT_NO_MOTION) == 0 && mouseHasMotionInput)
    {
        if (out_input != NULL)
        {
            out_input->x = mouseX;
            out_input->y = mouseY;
            out_input->button = 0;
        }

        mouseHasMotionInput = false;
        return true;
    }

    return false;
}

void mouseClearInput(void)
{
    mouseInputsFront = 0;
    mouseInputsBack = 0;
    mouseInputsCount = 0;
    mouseHasMotionInput = false;
}

void mouseSetRelative(bool enable)
{
    mouseRelativeEnabled = enable;
    mouseWindowXRelative = 0;
    mouseWindowYRelative = 0;
}

void mouseGetRelativePosition(Sint32* out_x, Sint32* out_y)
{
    if (out_x != NULL)
    {
        *out_x = mouseWindowXRelative;
    }

    if (out_y != NULL)
    {
        *out_y = mouseWindowYRelative;
    }

    mouseWindowXRelative = 0;
    mouseWindowYRelative = 0;
}

void handleInput(void)
{
    KeyboardDevice->Update();

    windowHasFocus = KeyboardDevice->IsConsoleActive();

    if (!windowHasFocus)
    {
        memset(keysactive, 0, sizeof(keysactive));
        memset(lordKeySymsDown, 0, sizeof(lordKeySymsDown));
    }

    ProcessKeyboardEvents();
}

void handleSdlEvents(void)
{
    handleInput();
}

bool hasInput(InputFlags flags)
{
    return keyboardHasInput() || mouseHasInput(flags);
}

bool getInput(void)
{
    return keyboardGetInput(NULL) || mouseGetInput(INPUT_NO_MOTION, NULL);
}

void waitUntilHasInput(InputFlags flags)
{
    while (true)
    {
        PollInput();

        if (hasInput(flags))
        {
            return;
        }

        SleepMilliseconds(INPUT_POLL_INTERVAL);
    }
}

void waitUntilGetInput(void)
{
    while (true)
    {
        PollInput();

        if (getInput())
        {
            return;
        }

        SleepMilliseconds(INPUT_POLL_INTERVAL);
    }
}

void waitUntilElapsed(void)
{
    while (true)
    {
        PollInput();

        Uint32 delay = getFrameCountTicks();

        if (delay == 0)
        {
            return;
        }

        SleepMilliseconds(MIN(delay, INPUT_POLL_INTERVAL));
    }
}

bool waitUntilHasInputOrElapsed(void)
{
    while (true)
    {
        PollInput();

        if (hasInput(INPUT_NO_MOTION))
        {
            return true;
        }

        Uint32 delay = getFrameCountTicks();

        if (delay == 0)
        {
            return false;
        }

        SleepMilliseconds(MIN(delay, INPUT_POLL_INTERVAL));
    }
}

bool waitUntilGetInputOrElapsed(void)
{
    while (true)
    {
        PollInput();

        if (getInput())
        {
            return true;
        }

        Uint32 delay = getFrameCountTicks();

        if (delay == 0)
        {
            return false;
        }

        SleepMilliseconds(MIN(delay, INPUT_POLL_INTERVAL));
    }
}

void keyboard_set_devices(vgd::Keyboard* keyboard, vgd::Mouse* mouse)
{
    KeyboardDevice = keyboard;
    MouseDevice = mouse;
}

vgd::Mouse* keyboard_get_mouse(void)
{
    return MouseDevice;
}

int keyboardGetKeyFromName(const char* name)
{
    if (name == NULL || name[0] == '\0')
        return SDL_SCANCODE_UNKNOWN;

    if (name[1] == '\0')
    {
        char c = name[0];

        if (c >= 'a' && c <= 'z')
            return SDL_SCANCODE_A + (c - 'a');

        if (c >= 'A' && c <= 'Z')
            return SDL_SCANCODE_A + (c - 'A');

        if (c >= '1' && c <= '9')
            return SDL_SCANCODE_1 + (c - '1');

        if (c == '0')
            return SDL_SCANCODE_0;
    }

    struct KeyName
    {
        const char* name;
        SDL_Scancode scancode;
    };

    static const KeyName keys[] =
    {
        { "up", SDL_SCANCODE_UP },
        { "down", SDL_SCANCODE_DOWN },
        { "left", SDL_SCANCODE_LEFT },
        { "right", SDL_SCANCODE_RIGHT },
        { "space", SDL_SCANCODE_SPACE },
        { "return", SDL_SCANCODE_RETURN },
        { "enter", SDL_SCANCODE_RETURN },
        { "escape", SDL_SCANCODE_ESCAPE },
        { "backspace", SDL_SCANCODE_BACKSPACE },
        { "tab", SDL_SCANCODE_TAB },
        { "delete", SDL_SCANCODE_DELETE },
        { "left shift", SDL_SCANCODE_LSHIFT },
        { "right shift", SDL_SCANCODE_RSHIFT },
        { "left ctrl", SDL_SCANCODE_LCTRL },
        { "right ctrl", SDL_SCANCODE_RCTRL },
        { "left alt", SDL_SCANCODE_LALT },
        { "right alt", SDL_SCANCODE_RALT },
        { "f1", SDL_SCANCODE_F1 },
        { "f2", SDL_SCANCODE_F2 },
        { "f3", SDL_SCANCODE_F3 },
        { "f4", SDL_SCANCODE_F4 },
        { "f5", SDL_SCANCODE_F5 },
        { "f6", SDL_SCANCODE_F6 },
        { "f7", SDL_SCANCODE_F7 },
        { "f8", SDL_SCANCODE_F8 },
        { "f9", SDL_SCANCODE_F9 },
        { "f10", SDL_SCANCODE_F10 },
        { "f11", SDL_SCANCODE_F11 },
        { "f12", SDL_SCANCODE_F12 }
    };

    for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i)
    {
        if (strcasecmp(name, keys[i].name) == 0)
            return keys[i].scancode;
    }

    return SDL_SCANCODE_UNKNOWN;
}

const char* keyboardGetKeyName(uint16_t scancode)
{
    static const char* const names[] =
    {
        "unknown", "unknown", "unknown", "unknown",
        "a", "b", "c", "d", "e", "f", "g", "h",
        "i", "j", "k", "l", "m", "n", "o", "p",
        "q", "r", "s", "t", "u", "v", "w", "x",
        "y", "z", "1", "2", "3", "4", "5", "6",
        "7", "8", "9", "0", "return", "escape", "backspace",
        "tab", "space", "-", "=", "[", "]", "\\",
        "unknown", ";", "'", "`", ",", ".", "/",
        "capslock"
    };

    if (scancode < sizeof(names) / sizeof(names[0]))
        return names[scancode];

    switch (scancode)
    {
        case SDL_SCANCODE_UP: return "up";
        case SDL_SCANCODE_DOWN: return "down";
        case SDL_SCANCODE_LEFT: return "left";
        case SDL_SCANCODE_RIGHT: return "right";
        case SDL_SCANCODE_LCTRL: return "left ctrl";
        case SDL_SCANCODE_LSHIFT: return "left shift";
        case SDL_SCANCODE_LALT: return "left alt";
        case SDL_SCANCODE_RCTRL: return "right ctrl";
        case SDL_SCANCODE_RSHIFT: return "right shift";
        case SDL_SCANCODE_RALT: return "right alt";
        case SDL_SCANCODE_F1: return "f1";
        case SDL_SCANCODE_F2: return "f2";
        case SDL_SCANCODE_F3: return "f3";
        case SDL_SCANCODE_F4: return "f4";
        case SDL_SCANCODE_F5: return "f5";
        case SDL_SCANCODE_F6: return "f6";
        case SDL_SCANCODE_F7: return "f7";
        case SDL_SCANCODE_F8: return "f8";
        case SDL_SCANCODE_F9: return "f9";
        case SDL_SCANCODE_F10: return "f10";
        case SDL_SCANCODE_F11: return "f11";
        case SDL_SCANCODE_F12: return "f12";
        case SDL_SCANCODE_INSERT: return "insert";
        case SDL_SCANCODE_HOME: return "home";
        case SDL_SCANCODE_PAGEUP: return "pageup";
        case SDL_SCANCODE_DELETE: return "delete";
        case SDL_SCANCODE_END: return "end";
        case SDL_SCANCODE_PAGEDOWN: return "pagedown";
        default: return "unknown";
    }
}