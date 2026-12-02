
#include "MidiPlayer.hpp"
#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#include <sys/select.h>
#include <errno.h>

namespace vgd
{
    MidiPlayer::MidiPlayer()
        : Output(0), Song(0), Initialized(false), ThreadStarted(false),
          ThreadFinished(false), StopRequested(false), Error(false),
          StartTime(0.0), MutexInitialized(false)
    {
        MutexInitialized = pthread_mutex_init(&Mutex, 0) == 0;
    }

    MidiPlayer::~MidiPlayer()
    {
        Shutdown();
        if (MutexInitialized)
        {
            pthread_mutex_destroy(&Mutex);
            MutexInitialized = false;
        }
    }

    double MidiPlayer::ClockSeconds()
    {
        struct timeval tv;
        gettimeofday(&tv, 0);
        return (double)tv.tv_sec + (double)tv.tv_usec / 1000000.0;
    }

    bool MidiPlayer::Initialize(IMidi* midi)
    {
        if (!MutexInitialized || !midi)
            return false;

        pthread_mutex_lock(&Mutex);

        if (Initialized)
        {
            pthread_mutex_unlock(&Mutex);
            return true;
        }

        Output = midi;
        Initialized = midi->IsInitialized();

        pthread_mutex_unlock(&Mutex);
        return Initialized;
    }

    void MidiPlayer::ReapFinishedThread()
    {
        pthread_t thread;

        pthread_mutex_lock(&Mutex);

        if (!ThreadStarted || !ThreadFinished)
        {
            pthread_mutex_unlock(&Mutex);
            return;
        }

        thread = Thread;
        pthread_mutex_unlock(&Mutex);

        pthread_join(thread, 0);

        pthread_mutex_lock(&Mutex);
        ThreadStarted = false;
        ThreadFinished = false;
        Song = 0;
        pthread_mutex_unlock(&Mutex);
    }

    bool MidiPlayer::Play(const MidiSong& song)
    {
        if (!MutexInitialized)
            return false;

        ReapFinishedThread();

        pthread_mutex_lock(&Mutex);

        if (!Initialized || ThreadStarted || !song.IsBuilt() ||
            song.GetMidiEventCount() <= 0)
        {
            pthread_mutex_unlock(&Mutex);
            return false;
        }

        Error = false;
        StopRequested = false;
        ThreadFinished = false;

        pthread_mutex_unlock(&Mutex);

        Output->SilenceAll();

        for (int i = 0; i < song.GetInstrumentCount(); ++i)
        {
            const MidiSong::Instrument* instrument = song.GetInstrument(i);

            if (!instrument ||
                (instrument->Program >= 0 &&
                 !Output->ProgramChange(instrument->Channel, instrument->Program)) ||
                (instrument->Volume >= 0 &&
                 !Output->ControlChange(instrument->Channel, 7, instrument->Volume)))
            {
                Output->SilenceAll();
                SetError();
                return false;
            }
        }

        pthread_mutex_lock(&Mutex);

        Song = &song;
        StartTime = ClockSeconds();

        int rc = pthread_create(&Thread, 0, ThreadEntry, this);

        if (rc != 0)
        {
            Song = 0;
            Error = true;
            pthread_mutex_unlock(&Mutex);

            fprintf(stderr, "MIDI: pthread_create failed: %s\n", strerror(rc));
            Output->SilenceAll();
            return false;
        }

        ThreadStarted = true;
        pthread_mutex_unlock(&Mutex);

        return true;
    }

    void MidiPlayer::Stop()
    {
        if (!MutexInitialized)
            return;

        pthread_t thread;
        bool joinThread;

        pthread_mutex_lock(&Mutex);

        StopRequested = true;
        joinThread = ThreadStarted;

        if (joinThread)
            thread = Thread;

        pthread_mutex_unlock(&Mutex);

        if (joinThread)
            pthread_join(thread, 0);

        pthread_mutex_lock(&Mutex);

        ThreadStarted = false;
        ThreadFinished = false;
        Song = 0;

        pthread_mutex_unlock(&Mutex);

        if (Initialized && Output)
            Output->SilenceAll();
    }

    void MidiPlayer::Shutdown()
    {
        Stop();

        if (MutexInitialized)
        {
            pthread_mutex_lock(&Mutex);
            Initialized = false;
            pthread_mutex_unlock(&Mutex);
        }
    }

    bool MidiPlayer::IsPlaying() const
    {
        if (!MutexInitialized)
            return false;

        pthread_mutex_lock(&Mutex);
        bool playing = ThreadStarted && !ThreadFinished &&
                       !StopRequested && !Error;
        pthread_mutex_unlock(&Mutex);

        return playing;
    }

    bool MidiPlayer::HasError() const
    {
        if (!MutexInitialized)
            return true;

        pthread_mutex_lock(&Mutex);
        bool error = Error;
        pthread_mutex_unlock(&Mutex);

        return error;
    }

    double MidiPlayer::GetStartTime() const
    {
        if (!MutexInitialized)
            return 0.0;

        pthread_mutex_lock(&Mutex);
        double value = StartTime;
        pthread_mutex_unlock(&Mutex);

        return value;
    }

    double MidiPlayer::GetSongDuration() const
    {
        if (!MutexInitialized)
            return 0.0;

        pthread_mutex_lock(&Mutex);
        double value = Song ? Song->GetDurationSeconds() : 0.0;
        pthread_mutex_unlock(&Mutex);

        return value;
    }

    const MidiSong* MidiPlayer::GetSong() const
    {
        if (!MutexInitialized)
            return 0;

        pthread_mutex_lock(&Mutex);
        const MidiSong* song = Song;
        pthread_mutex_unlock(&Mutex);

        return song;
    }

    void* MidiPlayer::ThreadEntry(void* p)
    {
        ((MidiPlayer*)p)->Run();
        return 0;
    }

    bool MidiPlayer::IsStopRequested() const
    {
        pthread_mutex_lock(&Mutex);
        bool stop = StopRequested;
        pthread_mutex_unlock(&Mutex);

        return stop;
    }

    void MidiPlayer::SetError()
    {
        pthread_mutex_lock(&Mutex);
        Error = true;
        pthread_mutex_unlock(&Mutex);
    }

    bool MidiPlayer::WaitUntil(double deadline)
    {
        while (!IsStopRequested())
        {
            double remaining = deadline - ClockSeconds();

            if (remaining <= 0.0)
                return true;

            if (remaining > 0.01)
                remaining = 0.01;

            struct timeval timeout;
            timeout.tv_sec = (long)remaining;
            timeout.tv_usec = (long)((remaining - timeout.tv_sec) * 1000000.0);

            if (select(0, 0, 0, 0, &timeout) < 0 && errno != EINTR)
                return false;
        }

        return false;
    }

    void MidiPlayer::Run()
    {
        const MidiSong* song = Song;

        if (!song)
        {
            SetError();
        }
        else
        {
            const int count = song->GetMidiEventCount();

            if (count <= 0)
            {
                SetError();
            }
            else
            {
                unsigned long long loop = 0;
                int index = 0;

                while (!IsStopRequested())
                {
                    const MidiSong::MidiEvent* event = song->GetMidiEvent(index);

                    if (!event)
                    {
                        SetError();
                        break;
                    }

                    const double deadline =
                        StartTime + loop * song->GetDurationSeconds() +
                        song->GetSecondsAtTick(event->Tick);

                    if (!WaitUntil(deadline))
                    {
                        if (!IsStopRequested())
                            SetError();

                        break;
                    }

                    if (IsStopRequested())
                        break;

                    if (!Output->SendMessage(event->Status, event->Data1, event->Data2))
                    {
                        SetError();
                        break;
                    }

                    ++index;

                    if (index >= count)
                    {
                        if (!song->IsLooping())
                            break;

                        index = 0;
                        ++loop;
                    }
                }
            }
        }

        pthread_mutex_lock(&Mutex);
        ThreadFinished = true;
        pthread_mutex_unlock(&Mutex);
    }
}
