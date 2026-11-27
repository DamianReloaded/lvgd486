#include "Nes.hpp"
#include "Cpu6502.hpp"

#include "../vgd/Display/DisplayMode13h.hpp"
#include "../vgd/Input/Keyboard.hpp"
#include "../vgd/Input/Joystick.hpp"
#include "../vgd/Util/Clock.hpp"
#include "../vgd/Font/BmpFont.hpp"
#include "../vgd/Font/FontArcade01.hpp"
#include "../vgd/Sound/Sound.hpp"
#include "../vgd/Sound/AudioMixer.hpp"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <stdint.h>

using namespace vgd;

static volatile sig_atomic_t StopRequested = 0;

static const uint8_t NesMasterPalette[64][3] =
{
    {0x7C,0x7C,0x7C},{0x00,0x00,0xFC},{0x00,0x00,0xBC},{0x44,0x28,0xBC},
    {0x94,0x00,0x84},{0xA8,0x00,0x20},{0xA8,0x10,0x00},{0x88,0x14,0x00},
    {0x50,0x30,0x00},{0x00,0x78,0x00},{0x00,0x68,0x00},{0x00,0x58,0x00},
    {0x00,0x40,0x58},{0x00,0x00,0x00},{0x00,0x00,0x00},{0x00,0x00,0x00},
    {0xBC,0xBC,0xBC},{0x00,0x78,0xF8},{0x00,0x58,0xF8},{0x68,0x44,0xFC},
    {0xD8,0x00,0xCC},{0xE4,0x00,0x58},{0xF8,0x38,0x00},{0xE4,0x5C,0x10},
    {0xAC,0x7C,0x00},{0x00,0xB8,0x00},{0x00,0xA8,0x00},{0x00,0xA8,0x44},
    {0x00,0x88,0x88},{0x00,0x00,0x00},{0x00,0x00,0x00},{0x00,0x00,0x00},
    {0xF8,0xF8,0xF8},{0x3C,0xBC,0xFC},{0x68,0x88,0xFC},{0x98,0x78,0xF8},
    {0xF8,0x78,0xF8},{0xF8,0x58,0x98},{0xF8,0x78,0x58},{0xFC,0xA0,0x44},
    {0xF8,0xB8,0x00},{0xB8,0xF8,0x18},{0x58,0xD8,0x54},{0x58,0xF8,0x98},
    {0x00,0xE8,0xD8},{0x78,0x78,0x78},{0x00,0x00,0x00},{0x00,0x00,0x00},
    {0xFC,0xFC,0xFC},{0xA4,0xE4,0xFC},{0xB8,0xB8,0xF8},{0xD8,0xB8,0xF8},
    {0xF8,0xB8,0xF8},{0xF8,0xA4,0xC0},{0xF0,0xD0,0xB0},{0xFC,0xE0,0xA8},
    {0xF8,0xD8,0x78},{0xD8,0xF8,0x78},{0xB8,0xF8,0xB8},{0xB8,0xF8,0xD8},
    {0x00,0xFC,0xFC},{0xF8,0xD8,0xF8},{0x00,0x00,0x00},{0x00,0x00,0x00}
};

static void HandleSignal(int signalNumber)
{
    (void)signalNumber;
    StopRequested = 1;
}

struct Application
{
    DisplayMode13h Display;
    Keyboard KeyboardInput;
    Joystick JoystickInput;
    Sound SoundDevice;
    AudioMixer Mixer;

    vgdnes::Nes<vgdnes::Cpu6502> Nes;
    vgdnes::VideoSurface VideoSurface;

    Clock FrameClock;
    FontArcade01 FpsFont;

    uint64_t FpsLastUpdate;
    unsigned int FpsFrameCount;
    unsigned int Fps;
    unsigned int TargetFps;

    bool DisplayInitialized;
    bool KeyboardInitialized;
    bool JoystickInitialized;
    bool SoundInitialized;
    bool MixerInitialized;
    bool NesInitialized;

    Application()
        : FpsLastUpdate(0),
          FpsFrameCount(0),
          Fps(60),
          TargetFps(60),
          DisplayInitialized(false),
          KeyboardInitialized(false),
          JoystickInitialized(false),
          SoundInitialized(false),
          MixerInitialized(false),
          NesInitialized(false)
    {
        FrameClock.Reset();
    }

    bool InitializePalette()
    {
        uint8_t palette[256 * 3];
        memset(palette, 0, sizeof(palette));
        memcpy(palette, NesMasterPalette, sizeof(NesMasterPalette));

        if (!Display.SetPalette(palette))
        {
            fprintf(stderr, "vgdnes: failed to initialize VGA palette.\n");
            return false;
        }

        return true;
    }

    bool Initialize(const char* romPath, int verticalOffset)
    {
        if (!Display.Initialize())
        {
            fprintf(stderr, "vgdnes: display initialization failed.\n");
            return false;
        }

        DisplayInitialized = true;

        if (!InitializePalette())
            return false;

        if (!KeyboardInput.Initialize())
        {
            fprintf(stderr, "vgdnes: keyboard initialization failed.\n");
            return false;
        }

        KeyboardInitialized = true;

        if (JoystickInput.Initialize())
        {
            JoystickInitialized = true;
            JoystickInput.SetDeadZone(6000);
            printf("vgdnes: joystick initialized (%d buttons).\n",
                JoystickInput.GetButtonCount());
        }
        else
        {
            printf("vgdnes: no compatible joystick found; using keyboard.\n");
        }

        Sound::Configuration soundConfiguration;

        if (!SoundDevice.Initialize(soundConfiguration))
        {
            fprintf(stderr, "vgdnes: sound initialization failed.\n");
            return false;
        }
        SoundInitialized = true;

        if (!Mixer.Initialize(SoundDevice.GetSampleRate(), soundConfiguration.Channels))
        {
            fprintf(stderr, "vgdnes: audio mixer initialization failed.\n");
            return false;
        }
        MixerInitialized = true;

        if (!Mixer.Attach(SoundDevice))
        {
            fprintf(stderr, "vgdnes: failed to attach sound device.\n");
            return false;
        }

        if (!SoundDevice.StartWorker())
        {
            fprintf(stderr, "vgdnes: failed to start audio worker.\n");
            return false;
        }

        Mixer.Play();


        vgdnes::Configuration configuration;
        configuration.Region = vgdnes::RegionNTSC;
        configuration.EnableAudio = true;
        configuration.EnableRendering = true;

        if (Nes.Initialize(configuration, SoundDevice.GetSampleRate()) != vgdnes::ResultOK)
        {
            fprintf(stderr, "vgdnes: runtime initialization failed.\n");
            return false;
        }

        NesInitialized = true;

        if (configuration.EnableAudio)
        {
            if (!Nes.InitializeAudio(Mixer, SoundDevice.GetSampleRate()))
                return false;
        }

        vgdnes::Result result = Nes.LoadRom(romPath);

        if (result != vgdnes::ResultOK)
        {
            fprintf(stderr, "vgdnes: ROM loading failed (error %d).\n",
                (int)result);
            return false;
        }

        VideoSurface.Pixels = Display.GetBackBuffer();
        VideoSurface.Width = Display.GetWidth();
        VideoSurface.Height = Display.GetHeight();
        VideoSurface.Pitch = Display.GetBackBufferPitch();
        VideoSurface.VerticalOffset = verticalOffset;

        if (!VideoSurface.Pixels)
        {
            fprintf(stderr, "vgdnes: invalid display framebuffer.\n");
            return false;
        }

        Nes.SetVideoSurface(VideoSurface);

        printf("vgdnes: running %s\n", romPath);
        return true;
    }

    uint8_t GetControllerButtons()
    {
        uint8_t buttons = 0;

        if (KeyboardInput.IsDown(Keyboard::KeyZ) ||
            (JoystickInitialized && JoystickInput.GetButtonCount() > 0 &&
             JoystickInput.IsButtonPressed(0)))
            buttons |= 0x01;

        if (KeyboardInput.IsDown(Keyboard::KeyX) ||
            (JoystickInitialized && JoystickInput.GetButtonCount() > 1 &&
             JoystickInput.IsButtonPressed(1)))
            buttons |= 0x02;

        if (KeyboardInput.IsDown(Keyboard::KeyRightCtrl) ||
            (JoystickInitialized && JoystickInput.GetButtonCount() > 2 &&
             JoystickInput.IsButtonPressed(2)))
            buttons |= 0x04;

        if (KeyboardInput.IsDown(Keyboard::KeyEnter) ||
            (JoystickInitialized && JoystickInput.GetButtonCount() > 3 &&
             JoystickInput.IsButtonPressed(3)))
            buttons |= 0x08;

        if (KeyboardInput.IsDown(Keyboard::KeyUp) ||
            (JoystickInitialized &&
             (JoystickInput.IsDirectionPressed(Joystick::DirectionUp) ||
              JoystickInput.GetAxisY() < -6000)))
            buttons |= 0x10;

        if (KeyboardInput.IsDown(Keyboard::KeyDown) ||
            (JoystickInitialized &&
             (JoystickInput.IsDirectionPressed(Joystick::DirectionDown) ||
              JoystickInput.GetAxisY() > 6000)))
            buttons |= 0x20;

        if (KeyboardInput.IsDown(Keyboard::KeyLeft) ||
            (JoystickInitialized &&
             (JoystickInput.IsDirectionPressed(Joystick::DirectionLeft) ||
              JoystickInput.GetAxisX() < -6000)))
            buttons |= 0x40;

        if (KeyboardInput.IsDown(Keyboard::KeyRight) ||
            (JoystickInitialized &&
             (JoystickInput.IsDirectionPressed(Joystick::DirectionRight) ||
              JoystickInput.GetAxisX() > 6000)))
            buttons |= 0x80;

        return buttons;
    }

    void DrawFpsOverlay()
    {
        uint64_t now = Clock::GetTimeNanoseconds();

        if (!FpsLastUpdate)
            FpsLastUpdate = now;

        ++FpsFrameCount;

        uint64_t elapsed = now - FpsLastUpdate;

        if (elapsed >= 1000000000ULL)
        {
            Fps = (unsigned int)((uint64_t)FpsFrameCount *
                1000000000ULL / elapsed);

            FpsFrameCount = 0;
            FpsLastUpdate = now;
        }

        char text[16];
        snprintf(text, sizeof(text), "FPS %u", Fps);
        Display.DrawText(FpsFont, text, 4, 4, 1);
    }

    void LimitFrameRate()
    {
        if (!TargetFps)
        {
            FrameClock.Reset();
            return;
        }

        const uint64_t frameDuration = 1000000000ULL / TargetFps;
        uint64_t elapsed = FrameClock.GetElapsedNanoseconds();

        if (elapsed < frameDuration)
        {
            while (elapsed < frameDuration)
                elapsed = FrameClock.GetElapsedNanoseconds();
        }

        FrameClock.Reset();
    }

    int Run()
    {
        // Refresh the borrowed pointer in case the display changes buffers.
        VideoSurface.Pixels = Display.GetBackBuffer();
        VideoSurface.Width = Display.GetWidth();
        VideoSurface.Height = Display.GetHeight();
        VideoSurface.Pitch = Display.GetBackBufferPitch();
        Nes.SetVideoSurface(VideoSurface);

        while (!StopRequested)
        {
            KeyboardInput.Update();

            if (JoystickInitialized)
                JoystickInput.Update();

            if (!KeyboardInput.IsConsoleActive() ||
                KeyboardInput.IsDown(Keyboard::KeyEscape))
                break;

            Nes.SetControllerButtons(0, GetControllerButtons());

            vgdnes::Result result = Nes.RunFrame();

            if (result != vgdnes::ResultOK)
            {
                fprintf(stderr, "vgdnes: frame execution failed (%d).\n",
                    (int)result);
                return 1;
            }
            
            //Display.Clear(0);
            DrawFpsOverlay();

            if (!Display.Present())
            {
                fprintf(stderr, "vgdnes: display presentation failed.\n");
                return 1;
            }

            if (SoundDevice.WorkerFailed())
            {
                fprintf(stderr, "vgdnes: audio worker failed.\n");
                return 1;
            }

            LimitFrameRate();
        }

        return 0;
    }

    void Shutdown()
    {
        if (NesInitialized)
        {
            Nes.Shutdown();
            NesInitialized = false;
        }

        if (MixerInitialized)
        {
            Mixer.TogglePlayback();
            MixerInitialized = false;
        }

        if (SoundInitialized)
        {
            SoundDevice.Shutdown();
            SoundInitialized = false;
        }

        if (JoystickInitialized)
        {
            JoystickInput.Shutdown();
            JoystickInitialized = false;
        }

        if (KeyboardInitialized)
        {
            KeyboardInput.Shutdown();
            KeyboardInitialized = false;
        }

        if (DisplayInitialized)
        {
            Display.Shutdown();
            DisplayInitialized = false;
        }
    }
};

int main(int argc, char** argv)
{
    struct sigaction action;
    memset(&action, 0, sizeof(action));
    action.sa_handler = HandleSignal;
    sigemptyset(&action.sa_mask);

    sigaction(SIGINT, &action, NULL);
    sigaction(SIGTERM, &action, NULL);
    sigaction(SIGHUP, &action, NULL);

    const char* romPath = argc > 1 ? argv[1] : "smb.nes";
    int verticalOffset = 20;

    if (argc > 2)
    {
        char* end = NULL;
        long value = strtol(argv[2], &end, 10);

        if (end == argv[2] || *end != '\0' || value < 0 || value > 40)
        {
            fprintf(stderr, "Usage: %s [rom-path] [vertical-offset: 0-40]\n",
                argv[0]);
            return 1;
        }

        verticalOffset = (int)value;
    }

    Application application;

    bool initialized = application.Initialize(romPath, verticalOffset);
    int result = initialized ? application.Run() : 1;

    application.Shutdown();
    return result;
}
    