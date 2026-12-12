#include "Galaga.hpp"

#include "vgd/Display/DisplayMode13h.hpp"
#include "vgd/Input/Keyboard.hpp"
#include "vgd/Sound/Sound.hpp"
#include "vgd/Sound/AudioMixer.hpp"

#include <sys/time.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>

namespace Galaga
{

static volatile sig_atomic_t StopRequested = 0;

static void HandleSignal(int signalNumber)
{
    (void)signalNumber;
    StopRequested = 1;
}

static const uint64_t UpdateStepNs = 16666667ULL;
static const uint64_t MaxElapsedNs = 100000000ULL;

enum SoundVoice
{
    VoiceStart = 0,
    VoiceShoot,
    VoiceEnemyHit,
    VoiceEnemyKilled,
    VoicePlayerHit,
    VoiceBonus,
    VoiceLevel,
    VoiceCount
};

// -----------------------------------------------------------------------------
// Sound scheduling helpers
// -----------------------------------------------------------------------------

static uint64_t MillisecondsToFrames(int sampleRate, int milliseconds)
{
    return (static_cast<uint64_t>(sampleRate) * milliseconds) / 1000ULL;
}

static bool ScheduleTone(
    vgd::AudioMixer& mixer,
    uint64_t frame,
    int voice,
    int frequency,
    int volume,
    uint64_t duration)
{
    if (!mixer.ScheduleOscillator(frame, voice, frequency, volume))
    {
        return false;
    }

    return mixer.ScheduleOscillator(
        frame + duration, voice, frequency, 0);
}

static bool ScheduleSequence(
    vgd::AudioMixer& mixer,
    uint64_t frame,
    int voice,
    const int* notes,
    int noteCount,
    int noteDurationMs,
    int sampleRate,
    int volume)
{
    const uint64_t noteFrames =
        MillisecondsToFrames(sampleRate, noteDurationMs);

    if (noteFrames == 0 || noteCount <= 0)
    {
        return false;
    }

    for (int i = 0; i < noteCount; ++i)
    {
        if (!mixer.ScheduleOscillator(
                frame + static_cast<uint64_t>(i) * noteFrames,
                voice,
                notes[i],
                volume))
        {
            return false;
        }
    }

    return mixer.ScheduleOscillator(
        frame + static_cast<uint64_t>(noteCount) * noteFrames,
        voice,
        notes[noteCount - 1],
        0);
}

// -----------------------------------------------------------------------------
// Engine
// -----------------------------------------------------------------------------

GalagaEngine::GalagaEngine()
    : m_Mixer(NULL),
      m_SampleRate(0)
{
}

uint64_t GalagaEngine::GetTimeNanoseconds() const
{
    struct timeval tv;
    gettimeofday(&tv, NULL);

    return static_cast<uint64_t>(tv.tv_sec) * 1000000000ULL +
           static_cast<uint64_t>(tv.tv_usec) * 1000ULL;
}

void GalagaEngine::SoundThunk(void* context, int event)
{
    if (context)
    {
        static_cast<GalagaEngine*>(context)->PlaySound(event);
    }
}

// -----------------------------------------------------------------------------
// Sound effects
// -----------------------------------------------------------------------------

void GalagaEngine::PlaySound(int event)
{
    if (!m_Mixer || m_SampleRate <= 0)
    {
        return;
    }

    vgd::AudioMixer& mixer = *m_Mixer;

    // Schedule immediately at the current mixer position, as in Doom.
    const uint64_t frame = mixer.GetMixedFramePosition();

    switch (event)
    {
        case SoundStart:
        {
            static const int notes[] =
            {
                523, 659, 784, 1047
            };

            ScheduleSequence(
                mixer, frame, VoiceStart,
                notes, 4, 65, m_SampleRate, 6500);

            break;
        }

        case SoundShoot:
        {
            ScheduleTone(
                mixer, frame, VoiceShoot,
                1200, 5000,
                MillisecondsToFrames(m_SampleRate, 35));

            break;
        }

        case SoundEnemyHit:
        {
            ScheduleTone(
                mixer, frame, VoiceEnemyHit,
                330, 4500,
                MillisecondsToFrames(m_SampleRate, 65));

            break;
        }

        case SoundEnemyKilled:
        {
            static const int notes[] =
            {
                880, 660, 440
            };

            ScheduleSequence(
                mixer, frame, VoiceEnemyKilled,
                notes, 3, 55, m_SampleRate, 6500);

            break;
        }

        case SoundPlayerHit:
        {
            mixer.ScheduleNoiseHit(
                frame,
                VoicePlayerHit,
                MillisecondsToFrames(m_SampleRate, 180),
                7500);

            break;
        }

        case SoundBonus:
        {
            static const int notes[] =
            {
                659, 784, 988, 1175
            };

            ScheduleSequence(
                mixer, frame, VoiceBonus,
                notes, 4, 55, m_SampleRate, 6000);

            break;
        }

        case SoundLevel:
        {
            static const int notes[] =
            {
                523, 659, 784, 1047, 1318
            };

            ScheduleSequence(
                mixer, frame, VoiceLevel,
                notes, 5, 75, m_SampleRate, 6500);

            break;
        }

        default:
            break;
    }
}

// -----------------------------------------------------------------------------
// Main loop
// -----------------------------------------------------------------------------

int GalagaEngine::Run(int argc, char* argv[])
{
    (void)argc;
    (void)argv;

    vgd::DisplayMode13h display;
    vgd::Keyboard keyboard;
    vgd::Sound sound;
    vgd::AudioMixer mixer;

    vgd::Sound::Configuration configuration;

    bool displayInitialized = false;
    bool keyboardInitialized = false;
    bool soundInitialized = false;

    int result = 0;

    if (!display.Initialize())
    {
        fprintf(stderr, "GALAGA: display initialization failed.\n");
        return 1;
    }

    displayInitialized = true;

    if (!display.SetFrameRate(60))
    {
        fprintf(stderr, "GALAGA: could not set display frame rate.\n");
        result = 1;
        goto cleanup;
    }

    if (!keyboard.Initialize())
    {
        fprintf(stderr, "GALAGA: keyboard initialization failed.\n");
        result = 1;
        goto cleanup;
    }

    keyboardInitialized = true;

    if (!sound.Initialize(configuration))
    {
        fprintf(stderr, "GALAGA: sound initialization failed.\n");
        result = 1;
        goto cleanup;
    }

    soundInitialized = true;

    m_SampleRate = sound.GetSampleRate();

    if (!m_SampleRate)
    {
        fprintf(stderr, "GALAGA: invalid audio sample rate.\n");
        result = 1;
        goto cleanup;
    }

    if (!mixer.Initialize(
            m_SampleRate,
            configuration.Channels))
    {
        fprintf(stderr, "GALAGA: audio mixer initialization failed.\n");
        result = 1;
        goto cleanup;
    }

    if (!mixer.Attach(sound))
    {
        fprintf(stderr, "GALAGA: audio callback setup failed.\n");
        result = 1;
        goto cleanup;
    }

    {
        uint8_t* frameBuffer = display.GetBackBuffer();
        const int pitch = display.GetBackBufferPitch();

        if (!frameBuffer || pitch < ScreenWidth)
        {
            fprintf(stderr, "GALAGA: invalid VGA framebuffer.\n");
            result = 1;
            goto cleanup;
        }

        m_Mixer = &mixer;

        GalagaGameplay game;
        game.Initialize(frameBuffer, pitch, SoundThunk, this);

        uint64_t previousTime = GetTimeNanoseconds();
        uint64_t accumulator = 0;

        // Start mixing before starting the audio worker, matching Doom.
        mixer.Play();

        if (!sound.StartWorker())
        {
            fprintf(stderr, "GALAGA: audio worker could not start.\n");
            result = 1;
        }
        else
        {
            while (!StopRequested)
            {
                const uint64_t currentTime = GetTimeNanoseconds();

                uint64_t elapsed = currentTime >= previousTime
                    ? currentTime - previousTime
                    : 0;

                previousTime = currentTime;

                if (elapsed > MaxElapsedNs)
                {
                    elapsed = MaxElapsedNs;
                }

                accumulator += elapsed;

                keyboard.Update();

                if (!keyboard.IsConsoleActive())
                {
                    break;
                }

                GameInput input;

                input.Left =
                    keyboard.IsDown(vgd::Keyboard::KeyLeft) ||
                    keyboard.IsDown(vgd::Keyboard::KeyA);

                input.Right =
                    keyboard.IsDown(vgd::Keyboard::KeyRight) ||
                    keyboard.IsDown(vgd::Keyboard::KeyD);

                input.Fire =
                    keyboard.IsDown(vgd::Keyboard::KeySpace) ||
                    keyboard.IsDown(vgd::Keyboard::KeyLeftCtrl) ||
                    keyboard.IsDown(vgd::Keyboard::KeyRightCtrl);

                input.Start =
                    keyboard.WasPressed(vgd::Keyboard::KeyEnter);

                input.Escape =
                    keyboard.IsDown(vgd::Keyboard::KeyEscape);

                if (input.Escape)
                {
                    break;
                }

                int catchUpSteps = 0;

                while (accumulator >= UpdateStepNs &&
                       catchUpSteps < 5)
                {
                    game.Update(input);

                    accumulator -= UpdateStepNs;
                    ++catchUpSteps;
                }

                if (accumulator >= UpdateStepNs)
                {
                    accumulator %= UpdateStepNs;
                }

                game.Draw();

                if (!display.Present())
                {
                    fprintf(stderr, "GALAGA: display presentation failed.\n");
                    result = 1;
                    break;
                }

                if (sound.WorkerFailed())
                {
                    fprintf(stderr, "GALAGA: audio worker failed.\n");
                    result = 1;
                    break;
                }
            }
        }

        m_Mixer = NULL;
    }

cleanup:

    // Stop the audio worker before destroying its mixer.
    if (soundInitialized)
    {
        sound.Shutdown();
    }

    if (keyboardInitialized)
    {
        keyboard.Shutdown();
    }

    if (displayInitialized)
    {
        display.Shutdown();
    }

    m_Mixer = NULL;
    m_SampleRate = 0;

    return result;
}

}

// -----------------------------------------------------------------------------
// Entry point
// -----------------------------------------------------------------------------

int main(int argc, char* argv[])
{
    struct sigaction action;
    memset(&action, 0, sizeof(action));

    action.sa_handler = Galaga::HandleSignal;
    sigemptyset(&action.sa_mask);

    sigaction(SIGINT, &action, NULL);
    sigaction(SIGTERM, &action, NULL);
    sigaction(SIGHUP, &action, NULL);

    Galaga::GalagaEngine engine;
    return engine.Run(argc, argv);
}