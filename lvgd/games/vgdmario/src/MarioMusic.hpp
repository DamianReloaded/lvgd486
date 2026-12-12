
#ifndef MARIO_MUSIC_HPP
#define MARIO_MUSIC_HPP

#include <stdint.h>

namespace vgd
{
    class AudioMixer;
}

namespace Mario
{

class MarioMusic
{
public:
    enum Track
    {
        TrackStopped = 0,
        TrackOverworld,
        TrackUnderground,
        TrackBoss,
        TrackVictory,
        TrackGameOver
    };

    MarioMusic();

    bool Initialize(vgd::AudioMixer& mixer, int sampleRate);
    void Shutdown();

    void Play(Track track);
    void Stop();
    void Update();

    Track GetTrack() const;
    bool IsPlaying() const;

    struct Song
    {
        const int* Lead;
        const int* Harmony;
        const int* Bass;
        const int* Percussion;
        int NoteCount;
        int TempoMs;
    };

private:

    bool ScheduleStep(int step, uint64_t frame);
    bool ScheduleCurrentStep(uint64_t frame);
    const Song* GetSong(Track track) const;
    void ResetTimeline();

    vgd::AudioMixer* m_Mixer;
    int m_SampleRate;
    Track m_Track;

    uint64_t m_NextStepFrame;
    uint64_t m_PreviousAudioFrame;
    int m_CurrentStep;

    bool m_Initialized;
};

}

#endif
