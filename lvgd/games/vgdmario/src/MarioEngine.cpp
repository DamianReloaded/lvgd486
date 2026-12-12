
#include "Mario.hpp"
#include "MarioMusic.hpp"

#include "vgd/Display/DisplayMode13h.hpp"
#include "vgd/Input/Keyboard.hpp"
#include "vgd/Sound/Sound.hpp"
#include "vgd/Sound/AudioMixer.hpp"

#include <sys/time.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>

namespace Mario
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
    VoiceStart = 4,
    VoiceJump,
    VoiceFireball,
    VoiceCoin,
    VoiceEnemyKilled,
    VoicePlayerHit,
    VoiceExtraLife,
    VoiceGameOver,
    VoiceCount
};

static uint64_t MillisecondsToFrames(int sampleRate, int milliseconds)
{
    return (static_cast<uint64_t>(sampleRate) *
            static_cast<uint64_t>(milliseconds)) / 1000ULL;
}

static bool ScheduleTone(vgd::AudioMixer& mixer, uint64_t frame,
                         int voice, int frequency, int volume,
                         uint64_t duration)
{
    if (!mixer.ScheduleOscillator(frame, voice, frequency, volume))
        return false;

    return mixer.ScheduleOscillator(frame + duration, voice, frequency, 0);
}

static bool ScheduleSequence(vgd::AudioMixer& mixer, uint64_t frame,
                             int voice, const int* notes, int noteCount,
                             int noteDurationMs, int sampleRate, int volume)
{
    if (noteCount <= 0 || sampleRate <= 0)
        return false;

    uint64_t noteFrames = MillisecondsToFrames(sampleRate, noteDurationMs);

    if (noteFrames == 0)
        return false;

    for (int i = 0; i < noteCount; ++i)
    {
        if (!mixer.ScheduleOscillator(frame + static_cast<uint64_t>(i) * noteFrames,
                                      voice, notes[i], volume))
            return false;
    }

    return mixer.ScheduleOscillator(
        frame + static_cast<uint64_t>(noteCount) * noteFrames,
        voice, notes[noteCount - 1], 0);
}

MarioEngine::MarioEngine()
    : m_Mixer(NULL), m_SampleRate(0)
{
}

uint64_t MarioEngine::GetTimeNanoseconds() const
{
    struct timeval tv;
    gettimeofday(&tv, NULL);

    return static_cast<uint64_t>(tv.tv_sec) * 1000000000ULL +
           static_cast<uint64_t>(tv.tv_usec) * 1000ULL;
}

void MarioEngine::SoundThunk(void* context, int event)
{
    if (context)
        static_cast<MarioEngine*>(context)->PlaySound(event);
}

void MarioEngine::PlaySound(int event)
{
    if (!m_Mixer || m_SampleRate <= 0)
        return;

    vgd::AudioMixer& mixer = *m_Mixer;
    uint64_t frame = mixer.GetMixedFramePosition();

    switch (event)
    {
        case SoundStart:
        {
            static const int notes[] = {523, 659, 784, 1047};
            ScheduleSequence(mixer, frame, VoiceStart, notes, 4, 65,
                             m_SampleRate, 6500);
            break;
        }

        case SoundJump:
            ScheduleTone(mixer, frame, VoiceJump, 660, 5500,
                         MillisecondsToFrames(m_SampleRate, 65));
            break;

        case SoundFireball:
            ScheduleTone(mixer, frame, VoiceFireball, 240, 4500,
                         MillisecondsToFrames(m_SampleRate, 45));
            break;

        case SoundCoin:
        {
            static const int notes[] = {988, 1318};
            ScheduleSequence(mixer, frame, VoiceCoin, notes, 2, 45,
                             m_SampleRate, 6000);
            break;
        }

        case SoundEnemyKilled:
        {
            static const int notes[] = {880, 660, 523};
            ScheduleSequence(mixer, frame, VoiceEnemyKilled, notes, 3, 45,
                             m_SampleRate, 6000);
            break;
        }

        case SoundPlayerHit:
            mixer.ScheduleNoiseHit(frame, VoicePlayerHit,
                                   MillisecondsToFrames(m_SampleRate, 220),
                                   7500);
            break;

        case SoundExtraLife:
        {
            static const int notes[] = {659, 784, 988, 1318};
            ScheduleSequence(mixer, frame, VoiceExtraLife, notes, 4, 65,
                             m_SampleRate, 6500);
            break;
        }

        case SoundGameOver:
        {
            static const int notes[] = {523, 440, 349, 262};
            ScheduleSequence(mixer, frame, VoiceGameOver, notes, 4, 150,
                             m_SampleRate, 6500);
            break;
        }

        default:
            break;
    }
}

int MarioEngine::Run(int argc, char* argv[])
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
        fprintf(stderr, "MARIO: display initialization failed.\n");
        return 1;
    }

    displayInitialized = true;

    if (!display.SetFrameRate(60))
    {
        fprintf(stderr, "MARIO: could not set display frame rate.\n");
        result = 1;
        goto cleanup;
    }

    if (!keyboard.Initialize())
    {
        fprintf(stderr, "MARIO: keyboard initialization failed.\n");
        result = 1;
        goto cleanup;
    }

    keyboardInitialized = true;

    if (!sound.Initialize(configuration))
    {
        fprintf(stderr, "MARIO: sound initialization failed.\n");
        result = 1;
        goto cleanup;
    }

    soundInitialized = true;
    m_SampleRate = sound.GetSampleRate();

    if (m_SampleRate <= 0)
    {
        fprintf(stderr, "MARIO: invalid audio sample rate.\n");
        result = 1;
        goto cleanup;
    }

    if (!mixer.Initialize(m_SampleRate, configuration.Channels))
    {
        fprintf(stderr, "MARIO: audio mixer initialization failed.\n");
        result = 1;
        goto cleanup;
    }

    if (!mixer.Attach(sound))
    {
        fprintf(stderr, "MARIO: audio callback setup failed.\n");
        result = 1;
        goto cleanup;
    }

    {
        uint8_t* frameBuffer = display.GetBackBuffer();
        int pitch = display.GetBackBufferPitch();

        if (!frameBuffer || pitch < ScreenWidth)
        {
            fprintf(stderr, "MARIO: invalid VGA framebuffer.\n");
            result = 1;
            goto cleanup;
        }

        m_Mixer = &mixer;

        MarioGameplay game;
        game.Initialize(frameBuffer, pitch, SoundThunk, this);

        uint64_t previousTime = GetTimeNanoseconds();
        uint64_t accumulator = 0;
        bool startPressedPending = false;

        mixer.Play();

        MarioMusic music;

        if (!music.Initialize(mixer, m_SampleRate))
        {
            fprintf(stderr, "MARIO: music initialization failed.\n");
            result = 1;
            goto cleanup;
        }

        music.Update();
        music.Play(MarioMusic::TrackOverworld);

        if (!sound.StartWorker())
        {
            fprintf(stderr, "MARIO: audio worker could not start.\n");
            result = 1;
        }
        else
        {
            while (!StopRequested)
            {
                uint64_t currentTime = GetTimeNanoseconds();

                uint64_t elapsed = currentTime >= previousTime
                    ? currentTime - previousTime
                    : 0;

                previousTime = currentTime;

                if (elapsed > 250000000ULL)
                    elapsed = 250000000ULL;

                accumulator += elapsed;

                keyboard.Update();
                
                music.Update();

                if (!keyboard.IsConsoleActive())
                    break;

                if (keyboard.WasPressed(vgd::Keyboard::KeyEnter))
                    startPressedPending = true;

                GameInput input;

                input.Left =
                    keyboard.IsDown(vgd::Keyboard::KeyLeft) ||
                    keyboard.IsDown(vgd::Keyboard::KeyA);

                input.Right =
                    keyboard.IsDown(vgd::Keyboard::KeyRight) ||
                    keyboard.IsDown(vgd::Keyboard::KeyD);

                input.Jump =
                    keyboard.IsDown(vgd::Keyboard::KeySpace) ||
                    keyboard.IsDown(vgd::Keyboard::KeyUp) ||
                    keyboard.IsDown(vgd::Keyboard::KeyW);

                input.Fire =
                    keyboard.IsDown(vgd::Keyboard::KeyLeftCtrl) ||
                    keyboard.IsDown(vgd::Keyboard::KeyRightCtrl) ||
                    keyboard.IsDown(vgd::Keyboard::KeyZ);

                input.Start = false;
                input.Escape = keyboard.IsDown(vgd::Keyboard::KeyEscape);

                if (input.Escape)
                    break;

                while (accumulator >= UpdateStepNs)
                {
                    input.Start = startPressedPending;

                    game.Update(input);

                    startPressedPending = false;
                    input.Start = false;

                    accumulator -= UpdateStepNs;

                    if (StopRequested)
                        break;
                }

                game.Draw();

                if (!display.Present())
                {
                    fprintf(stderr, "MARIO: display presentation failed.\n");
                    result = 1;
                    break;
                }

                if (sound.WorkerFailed())
                {
                    fprintf(stderr, "MARIO: audio worker failed.\n");
                    result = 1;
                    break;
                }
            }
        }

        m_Mixer = NULL;

        music.Shutdown();
    }

cleanup:

    if (soundInitialized)
        sound.Shutdown();

    if (keyboardInitialized)
        keyboard.Shutdown();

    if (displayInitialized)
        display.Shutdown();

    m_Mixer = NULL;
    m_SampleRate = 0;

    return result;
}

}

int main(int argc, char* argv[])
{
    struct sigaction action;
    memset(&action, 0, sizeof(action));

    action.sa_handler = Mario::HandleSignal;
    sigemptyset(&action.sa_mask);

    sigaction(SIGINT, &action, NULL);
    sigaction(SIGTERM, &action, NULL);
    sigaction(SIGHUP, &action, NULL);

    Mario::MarioEngine engine;
    return engine.Run(argc, argv);
}
