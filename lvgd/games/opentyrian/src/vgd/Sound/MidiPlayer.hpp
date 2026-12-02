
#ifndef VGD_MIDI_PLAYER_HPP
#define VGD_MIDI_PLAYER_HPP

#include "MidiSong.hpp"
#include "Midi.hpp"
#include <pthread.h>

namespace vgd
{
    class MidiPlayer
    {
    public:
        MidiPlayer();
        ~MidiPlayer();
        bool Initialize(IMidi* midi);
        bool Play(const MidiSong& song);
        void Stop();
        void Shutdown();
        bool IsPlaying() const;
        bool HasError() const;
        double GetStartTime() const;
        double GetSongDuration() const;
        const MidiSong* GetSong() const;
        IMidi* GetMidi() { return Output; }

    private:
        IMidi* Output;
        const MidiSong* Song;
        pthread_t Thread;
        bool Initialized;
        bool ThreadStarted;
        bool ThreadFinished;
        bool StopRequested;
        bool Error;
        double StartTime;
        mutable pthread_mutex_t Mutex;
        bool MutexInitialized;

        static void* ThreadEntry(void* p);
        void Run();
        bool WaitUntil(double deadline);
        bool IsStopRequested() const;
        void SetError();
        void ReapFinishedThread();
        static double ClockSeconds();

        MidiPlayer(const MidiPlayer&);
        MidiPlayer& operator=(const MidiPlayer&);
    };
}

#endif
