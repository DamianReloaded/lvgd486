
#include "NesSynthesizer.hpp"

#include <string.h>

namespace vgdnes
{

NesSynthesizer::NesSynthesizer()
    : m_pMixer(NULL),
      m_Region(RegionNTSC),
      m_SampleRate(44100),
      m_CpuFrequency(CpuFrequencyNTSC),
      m_IsInitialized(false),
      m_NoiseMode(-1),
      m_NoisePeriod(4),
      m_NoiseVolume(0),
      m_NoiseEnabled(false)
{
    memset(m_Registers, 0, sizeof(m_Registers));
    memset(m_PulseSamples, 0, sizeof(m_PulseSamples));
    memset(m_TriangleSamples, 0, sizeof(m_TriangleSamples));
    memset(m_NoiseSamples, 0, sizeof(m_NoiseSamples));
    memset(m_VoicePlaying, 0, sizeof(m_VoicePlaying));

    m_PulseDuty[0] = -1;
    m_PulseDuty[1] = -1;
}

bool NesSynthesizer::Initialize(vgd::AudioMixer& mixer, VideoRegion region, int sampleRate)
{
    Shutdown();

    m_pMixer = &mixer;
    m_Region = region;
    m_SampleRate = sampleRate > 0 ? sampleRate : 44100;
    m_CpuFrequency = region == RegionPAL ? CpuFrequencyPAL : CpuFrequencyNTSC;

    m_pMixer->SetUsesPcmMidi(false);

    memset(m_Registers, 0, sizeof(m_Registers));
    memset(m_VoicePlaying, 0, sizeof(m_VoicePlaying));

    m_PulseDuty[0] = -1;
    m_PulseDuty[1] = -1;

    m_NoiseMode = -1;
    m_NoisePeriod = 4;
    m_NoiseVolume = 0;
    m_NoiseEnabled = false;

    GenerateWaveforms();

    m_IsInitialized = true;
    return true;
}

void NesSynthesizer::Shutdown()
{
    if (m_pMixer != NULL)
    {
        int i;

        for (i = 0; i < 4; ++i)
        {
            if (m_VoicePlaying[i])
                m_pMixer->ScheduleStop(m_pMixer->GetMixedFramePosition(), i, false);
        }
    }

    memset(m_VoicePlaying, 0, sizeof(m_VoicePlaying));

    m_pMixer = NULL;
    m_IsInitialized = false;
}

void NesSynthesizer::Reset()
{
    int i;

    if (m_pMixer != NULL)
    {
        for (i = 0; i < 4; ++i)
            StopVoice(i);
    }

    memset(m_Registers, 0, sizeof(m_Registers));

    m_PulseDuty[0] = -1;
    m_PulseDuty[1] = -1;

    m_NoiseMode = -1;
    m_NoisePeriod = 4;
    m_NoiseVolume = 0;
    m_NoiseEnabled = false;
}

void NesSynthesizer::GenerateWaveforms()
{
    static const int dutyLengths[4] = { 8, 16, 24, 4 };

    int channel;
    int duty;
    int i;

    for (channel = 0; channel < 2; ++channel)
    {
        for (duty = 0; duty < 4; ++duty)
        {
            for (i = 0; i < WaveformSize; ++i)
            {
                m_PulseSamples[channel][duty][i] =
                    i < dutyLengths[duty] ? 12000 : -12000;
            }
        }
    }

    for (i = 0; i < WaveformSize; ++i)
    {
        int position = i < 16 ? i : 31 - i;
        m_TriangleSamples[i] = (int16_t)(-12000 + (position * 1600));
    }

    GenerateNoiseWaveform(0);
    GenerateNoiseWaveform(1);
}

void NesSynthesizer::GenerateNoiseWaveform(int mode)
{
    unsigned int lfsr;
    unsigned int feedback;
    unsigned int tap;
    int sampleCount;
    int i;

    lfsr = 1;
    tap = mode == 0 ? 1 : 6;
    sampleCount = mode == 0 ? NoiseWaveformSize : NoiseShortWaveformSize;

    for (i = 0; i < sampleCount; ++i)
    {
        /*
         * The NES noise channel is muted when bit 0 is set.
         * Centering the two states avoids adding a large DC offset
         * to the mixer's signed PCM signal.
         */
        m_NoiseSamples[mode][i] = (lfsr & 1) ? -12000 : 12000;

        feedback = (lfsr ^ (lfsr >> tap)) & 1;
        lfsr = (lfsr >> 1) | (feedback << 14);
    }
}

void NesSynthesizer::OnApuRegisterWrite(Word address, Byte data, QWord cycle)
{
    int channel;

    (void)cycle;

    if (!m_IsInitialized || address < 0x4000 || address > 0x4017)
        return;

    m_Registers[address - 0x4000] = data;

    if (address == 0x4015)
    {
        for (channel = 0; channel < 4; ++channel)
            UpdateChannel(channel);

        return;
    }

    if (address >= 0x4000 && address <= 0x4003)
        UpdatePulse(0);
    else if (address >= 0x4004 && address <= 0x4007)
        UpdatePulse(1);
    else if (address >= 0x4008 && address <= 0x400B)
        UpdateTriangle();
    else if (address >= 0x400C && address <= 0x400F)
        UpdateNoise();
}

void NesSynthesizer::OnApuChannelStopped(int channel)
{
    if (!m_IsInitialized || channel < 0 || channel > 3)
        return;

    if (channel < 2)
        m_PulseDuty[channel] = -1;

    if (channel == NoiseVoice)
        m_NoiseEnabled = false;

    StopVoice(channel);
}

void NesSynthesizer::OnApuNoiseUpdated(int period, int volume, int mode, bool enabled)
{
    if (!m_IsInitialized)
        return;

    if (m_NoiseMode != mode)
        StopVoice(NoiseVoice);

    m_NoiseMode = mode;
    m_NoisePeriod = period;
    m_NoiseVolume = volume;
    m_NoiseEnabled = enabled;

    UpdateNoise();
}

void NesSynthesizer::UpdateChannel(int channel)
{
    switch (channel)
    {
        case 0:
        case 1:
            UpdatePulse(channel);
            break;

        case 2:
            UpdateTriangle();
            break;

        case 3:
            UpdateNoise();
            break;
    }
}

int NesSynthesizer::GetPulseFrequency(int channel) const
{
    int base;
    int timer;

    base = channel == 0 ? 0x00 : 0x04;

    timer = m_Registers[base + 2] |
            ((m_Registers[base + 3] & 0x07) << 8);

    if (timer < 8)
        return 0;

    return m_CpuFrequency / (16 * (timer + 1));
}

int NesSynthesizer::GetTriangleFrequency() const
{
    int timer;

    timer = m_Registers[0x0A] |
            ((m_Registers[0x0B] & 0x07) << 8);

    if (timer < 2)
        return 0;

    return m_CpuFrequency / (32 * (timer + 1));
}

int NesSynthesizer::GetChannelVolume(int channel) const
{
    int index;
    int volume;

    index = channel == 0 ? 0x00 :
            channel == 1 ? 0x04 : -1;

    if (index < 0)
        return 10000;

    volume = m_Registers[index] & 0x0F;

    return (volume * 10000) / 15;
}

bool NesSynthesizer::StartOrUpdateVoice(int voice, const int16_t* samples, uint64_t sampleFrames, int sourceRate, int volume)
{
    uint64_t frame;

    if (m_pMixer == NULL || sourceRate <= 0 || volume <= 0)
    {
        StopVoice(voice);
        return false;
    }

    frame = m_pMixer->GetMixedFramePosition();

    if (!m_VoicePlaying[voice])
    {
        if (!m_pMixer->SchedulePlay(
                frame,
                voice,
                samples,
                sampleFrames,
                sourceRate,
                volume,
                volume,
                true,
                false))
        {
            return false;
        }

        m_VoicePlaying[voice] = true;
    }
    else
    {
        if (!m_pMixer->ScheduleUpdate(
                frame,
                voice,
                sourceRate,
                volume,
                volume,
                false))
        {
            return false;
        }
    }

    return true;
}

void NesSynthesizer::StopVoice(int voice)
{
    if (m_pMixer == NULL || voice < 0 || voice > 3)
        return;

    if (m_VoicePlaying[voice])
    {
        m_pMixer->ScheduleStop(
            m_pMixer->GetMixedFramePosition(),
            voice,
            false);

        m_VoicePlaying[voice] = false;
    }
}

void NesSynthesizer::UpdatePulse(int channel)
{
    int base;
    int duty;
    int frequency;
    int volume;

    base = channel == 0 ? 0x00 : 0x04;

    if ((m_Registers[0x15] & (1 << channel)) == 0)
    {
        StopVoice(channel);
        m_PulseDuty[channel] = -1;
        return;
    }

    duty = (m_Registers[base] >> 6) & 0x03;

    if (m_VoicePlaying[channel] && m_PulseDuty[channel] != duty)
        StopVoice(channel);

    frequency = GetPulseFrequency(channel);

    if (frequency > m_SampleRate / 2)
        frequency = m_SampleRate / 2;

    volume = GetChannelVolume(channel);

    if (StartOrUpdateVoice(
            channel,
            m_PulseSamples[channel][duty],
            WaveformSize,
            frequency * WaveformSize,
            volume))
    {
        m_PulseDuty[channel] = duty;
    }
}

void NesSynthesizer::UpdateTriangle()
{
    int frequency;

    if ((m_Registers[0x15] & 0x04) == 0)
    {
        StopVoice(TriangleVoice);
        return;
    }

    frequency = GetTriangleFrequency();

    if (frequency > m_SampleRate / 2)
        frequency = m_SampleRate / 2;

    StartOrUpdateVoice(
        TriangleVoice,
        m_TriangleSamples,
        WaveformSize,
        frequency * WaveformSize,
        10000);
}

void NesSynthesizer::UpdateNoise()
{
    int frequency;
    int volume;
    int sampleCount;

    if (!m_NoiseEnabled || m_NoisePeriod <= 0 || m_NoiseVolume <= 0)
    {
        StopVoice(NoiseVoice);
        return;
    }

    frequency = m_CpuFrequency / (2 * m_NoisePeriod);

    if (frequency > m_SampleRate / 2)
        frequency = m_SampleRate / 2;

    volume = (m_NoiseVolume * 10000) / 15;

    sampleCount = m_NoiseMode == 0 ?
        NoiseWaveformSize : NoiseShortWaveformSize;

    StartOrUpdateVoice(
        NoiseVoice,
        m_NoiseSamples[m_NoiseMode],
        sampleCount,
        frequency,
        volume);
}

}
