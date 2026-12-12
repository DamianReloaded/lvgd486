
#include "MarioMusic.hpp"
#include "vgd/Sound/AudioMixer.hpp"

namespace Mario
{

static const int LeadVoice = 0;
static const int HarmonyVoice = 1;
static const int BassVoice = 2;
static const int PercussionVoice = 3;

static const int LeadVolume = 1500;
static const int HarmonyVolume = 750;
static const int BassVolume = 1125;
static const int PercussionVolume = 1125;

static const int AudioLookAheadSteps = 3;
static const int MaxScheduledStepsPerUpdate = 8;



static const int OverworldLead[] =
{
    185, 247, 277, 294, 330, 370, 294, 370,
    349, 277, 349, 330, 262, 330, 247, 277,
    294, 330, 370, 294, 370, 494, 440, 370,
    440, 370, 294, 370, 440, 370, 294, 247,

    185, 247, 277, 294, 330, 370, 294, 370,
    349, 277, 349, 330, 262, 330, 247, 277,
    294, 330, 370, 440, 494, 440, 370, 440,
    494, 587, 659, 740, 880, 740, 659, 740
};

static const int OverworldHarmony[] =
{
    123, 165, 185, 196, 220, 247, 196, 247,
    233, 185, 233, 220, 175, 220, 165, 185,
    196, 220, 247, 196, 247, 330, 294, 247,
    294, 247, 196, 247, 294, 247, 196, 165,

    123, 165, 185, 196, 220, 247, 196, 247,
    233, 185, 233, 220, 175, 220, 165, 185,
    196, 220, 247, 294, 330, 294, 247, 294,
    330, 392, 440, 494, 587, 494, 440, 494
};

static const int OverworldBass[] =
{
    123, 92, 123, 92, 123, 92, 123, 92,
    110, 82, 110, 82, 110, 82, 110, 82,
    123, 92, 123, 92, 123, 92, 123, 92,
    110, 82, 110, 82, 110, 82, 110, 82,

    123, 92, 123, 92, 123, 92, 123, 92,
    110, 82, 110, 82, 110, 82, 110, 82,
    123, 92, 123, 92, 147, 110, 147, 110,
    165, 123, 165, 123, 185, 147, 185, 123
};

static const int OverworldPercussion[] =
{
    1, 0, 0, 0, 1, 0, 0, 0,
    1, 0, 0, 0, 1, 0, 0, 0,
    1, 0, 0, 0, 1, 0, 0, 0,
    1, 0, 0, 0, 1, 0, 1, 0,

    1, 0, 1, 0, 1, 0, 1, 0,
    1, 0, 1, 0, 1, 0, 1, 0,
    1, 0, 1, 0, 1, 0, 1, 0,
    1, 0, 1, 0, 1, 1, 1, 1
};

static const int UndergroundLead[] =
{
    185, 247, 277, 294, 330, 370, 294, 370,
    349, 277, 349, 330, 262, 330, 247, 277,
    185, 247, 277, 294, 330, 370, 294, 370,
    349, 277, 349, 330, 262, 330, 247, 185
};

static const int UndergroundHarmony[] =
{
    92, 123, 139, 147, 165, 185, 147, 185,
    175, 139, 175, 165, 131, 165, 123, 139,
    92, 123, 139, 147, 165, 185, 147, 185,
    175, 139, 175, 165, 131, 165, 123, 92
};

static const int UndergroundBass[] =
{
    62, 0, 92, 0, 62, 0, 92, 0,
    55, 0, 82, 0, 55, 0, 82, 0,
    62, 0, 92, 0, 62, 0, 92, 0,
    55, 0, 82, 0, 55, 0, 62, 0
};

static const int UndergroundPercussion[] =
{
    1, 0, 0, 0, 0, 0, 1, 0,
    0, 0, 0, 0, 1, 0, 0, 0,
    1, 0, 0, 0, 0, 0, 1, 0,
    0, 0, 0, 0, 1, 0, 0, 0
};

static const int BossLead[] =
{
    370, 494, 554, 587, 659, 740, 587, 740,
    698, 554, 698, 659, 523, 659, 494, 554,
    587, 659, 740, 587, 740, 988, 880, 740,
    880, 740, 587, 740, 880, 740, 587, 494,

    370, 494, 554, 587, 659, 740, 587, 740,
    698, 554, 698, 659, 523, 659, 494, 554,
    587, 659, 740, 880, 988, 880, 740, 880,
    988, 1175, 1318, 1480, 1760, 1480, 1318, 1480
};

static const int BossHarmony[] =
{
    247, 330, 370, 392, 440, 494, 392, 494,
    466, 370, 466, 440, 349, 440, 330, 370,
    392, 440, 494, 392, 494, 659, 587, 494,
    587, 494, 392, 494, 587, 494, 392, 330,

    247, 330, 370, 392, 440, 494, 392, 494,
    466, 370, 466, 440, 349, 440, 330, 370,
    392, 440, 494, 587, 659, 587, 494, 587,
    659, 784, 880, 988, 1175, 988, 880, 988
};

static const int BossBass[] =
{
    123, 185, 123, 185, 123, 185, 123, 185,
    110, 165, 110, 165, 110, 165, 110, 165,
    123, 185, 123, 185, 123, 185, 123, 185,
    110, 165, 110, 165, 110, 165, 110, 165,

    123, 185, 123, 185, 123, 185, 123, 185,
    110, 165, 110, 165, 110, 165, 110, 165,
    123, 185, 123, 185, 147, 220, 147, 220,
    165, 247, 165, 247, 185, 277, 185, 247
};

static const int BossPercussion[] =
{
    1, 0, 1, 0, 1, 0, 1, 0,
    1, 0, 1, 0, 1, 0, 1, 0,
    1, 0, 1, 0, 1, 0, 1, 0,
    1, 0, 1, 0, 1, 1, 1, 0,

    1, 0, 1, 0, 1, 0, 1, 0,
    1, 0, 1, 0, 1, 0, 1, 0,
    1, 0, 1, 0, 1, 0, 1, 0,
    1, 1, 1, 0, 1, 1, 1, 1
};

static const int VictoryLead[] =
{
    370, 440, 494, 587, 659, 740, 880, 988,
    880, 988, 1175, 1318, 1175, 1480, 1760, 1976
};

static const int VictoryHarmony[] =
{
    247, 294, 330, 392, 440, 494, 587, 659,
    587, 659, 784, 880, 784, 988, 1175, 1318
};

static const int VictoryBass[] =
{
    123, 147, 165, 196, 220, 247, 294, 330,
    294, 330, 392, 440, 392, 494, 587, 659
};

static const int VictoryPercussion[] =
{
    1, 0, 1, 0, 1, 0, 1, 0,
    1, 0, 1, 0, 1, 0, 1, 1
};

static const int GameOverLead[] =
{
    494, 440, 370, 330, 294, 247, 220, 185,
    165, 147, 139, 123, 110, 98, 92, 62
};

static const int GameOverHarmony[] =
{
    247, 220, 185, 165, 147, 123, 110, 92,
    82, 73, 69, 62, 55, 49, 46, 31
};

static const int GameOverBass[] =
{
    123, 110, 92, 82, 73, 62, 55, 46,
    41, 37, 35, 31, 27, 25, 23, 20
};

static const int GameOverPercussion[] =
{
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0
};


static const MarioMusic::Song OverworldSong =
{
    OverworldLead, OverworldHarmony, OverworldBass,
    OverworldPercussion, 32, 180
};

static const MarioMusic::Song UndergroundSong =
{
    UndergroundLead, UndergroundHarmony, UndergroundBass,
    UndergroundPercussion, 16, 220
};

static const MarioMusic::Song BossSong =
{
    BossLead, BossHarmony, BossBass,
    BossPercussion, 16, 125
};

static const MarioMusic::Song VictorySong =
{
    VictoryLead, VictoryHarmony, VictoryBass,
    VictoryPercussion, 8, 180
};

static const MarioMusic::Song GameOverSong =
{
    GameOverLead, GameOverHarmony, GameOverBass,
    GameOverPercussion, 8, 240
};

MarioMusic::MarioMusic()
    : m_Mixer(0),
      m_SampleRate(0),
      m_Track(TrackStopped),
      m_NextStepFrame(0),
      m_PreviousAudioFrame(0),
      m_CurrentStep(0),
      m_Initialized(false)
{
}

bool MarioMusic::Initialize(vgd::AudioMixer& mixer, int sampleRate)
{
    if (sampleRate <= 0)
        return false;

    m_Mixer = &mixer;
    m_SampleRate = sampleRate;
    m_Track = TrackStopped;
    m_CurrentStep = 0;
    m_Initialized = true;

    ResetTimeline();
    return true;
}

void MarioMusic::Shutdown()
{
    Stop();

    m_Mixer = 0;
    m_SampleRate = 0;
    m_Initialized = false;
}

void MarioMusic::ResetTimeline()
{
    if (!m_Mixer)
        return;

    m_PreviousAudioFrame = m_Mixer->GetMixedFramePosition();
    m_NextStepFrame = m_PreviousAudioFrame + 128;
}

const MarioMusic::Song* MarioMusic::GetSong(Track track) const
{
    switch (track)
    {
        case TrackOverworld: return &OverworldSong;
        case TrackUnderground: return &UndergroundSong;
        case TrackBoss: return &BossSong;
        case TrackVictory: return &VictorySong;
        case TrackGameOver: return &GameOverSong;
        default: return 0;
    }
}

void MarioMusic::Play(Track track)
{
    if (!m_Initialized || !m_Mixer)
        return;

    if (track == m_Track)
        return;

    Stop();

    if (!GetSong(track))
        return;

    m_Track = track;
    m_CurrentStep = 0;
    ResetTimeline();
}

void MarioMusic::Stop()
{
    if (m_Mixer)
    {
        const uint64_t frame = m_Mixer->GetMixedFramePosition();

        m_Mixer->ScheduleOscillator(frame, LeadVoice, 440, 0);
        m_Mixer->ScheduleOscillator(frame, HarmonyVoice, 440, 0);
        m_Mixer->ScheduleOscillator(frame, BassVoice, 440, 0);
    }

    m_Track = TrackStopped;
    m_CurrentStep = 0;
}

bool MarioMusic::ScheduleStep(int step, uint64_t frame)
{
    const Song* song = GetSong(m_Track);

    if (!song || step < 0 || step >= song->NoteCount)
        return false;

    if (!m_Mixer->ScheduleOscillator(
            frame, LeadVoice, song->Lead[step], LeadVolume))
        return false;

    if (!m_Mixer->ScheduleOscillator(
            frame, HarmonyVoice, song->Harmony[step], HarmonyVolume))
        return false;

    if (!m_Mixer->ScheduleOscillator(
            frame, BassVoice, song->Bass[step], BassVolume))
        return false;

    if (song->Percussion[step])
    {
        const uint64_t stepFrames =
            (static_cast<uint64_t>(m_SampleRate) *
             song->TempoMs) / 1000ULL;

        if (!m_Mixer->ScheduleNoiseHit(
                frame, PercussionVoice, stepFrames,
                PercussionVolume))
            return false;
    }

    return true;
}

bool MarioMusic::ScheduleCurrentStep(uint64_t frame)
{
    const Song* song = GetSong(m_Track);

    if (!song)
        return false;

    if (!ScheduleStep(m_CurrentStep, frame))
        return false;

    m_CurrentStep = (m_CurrentStep + 1) % song->NoteCount;
    return true;
}

void MarioMusic::Update()
{
    if (!m_Initialized || !m_Mixer || m_Track == TrackStopped)
        return;

    const Song* song = GetSong(m_Track);

    if (!song)
        return;

    const uint64_t audioFrame = m_Mixer->GetMixedFramePosition();

    const uint64_t stepFrames =
        (static_cast<uint64_t>(m_SampleRate) *
         song->TempoMs) / 1000ULL;

    if (stepFrames == 0)
        return;

    if (!m_Mixer->IsPlaying())
    {
        if (audioFrame >= m_PreviousAudioFrame)
            m_NextStepFrame += audioFrame - m_PreviousAudioFrame;

        m_PreviousAudioFrame = audioFrame;
        return;
    }

    const uint64_t lookAheadFrames =
        stepFrames * AudioLookAheadSteps;

    int scheduled = 0;

    while (m_NextStepFrame <= audioFrame + lookAheadFrames &&
           scheduled < MaxScheduledStepsPerUpdate)
    {
        if (!ScheduleCurrentStep(m_NextStepFrame))
            return;

        m_NextStepFrame += stepFrames;
        ++scheduled;
    }

    if (scheduled == MaxScheduledStepsPerUpdate &&
        m_NextStepFrame <= audioFrame + lookAheadFrames)
    {
        m_NextStepFrame = audioFrame + lookAheadFrames + 128;
    }

    m_PreviousAudioFrame = audioFrame;
}

MarioMusic::Track MarioMusic::GetTrack() const
{
    return m_Track;
}

bool MarioMusic::IsPlaying() const
{
    return m_Initialized &&
           m_Mixer &&
           m_Track != TrackStopped &&
           m_Mixer->IsPlaying();
}

}
