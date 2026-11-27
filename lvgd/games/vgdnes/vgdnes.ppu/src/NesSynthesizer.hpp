
#pragma once

#include "Types.hpp"
#include "Apu.hpp"
#include "AudioMixer.hpp"

#include <stdint.h>

namespace vgdnes
{

class NesSynthesizer : public ApuListener
{
public:
    enum
    {
        PulseVoice1 = 0,
        PulseVoice2 = 1,
        TriangleVoice = 2,
        NoiseVoice = 3,
        WaveformSize = 32,
        NoiseWaveformSize = 32767,
        NoiseShortWaveformSize = 93
    };

    NesSynthesizer();

    bool Initialize(vgd::AudioMixer& mixer, VideoRegion region, int sampleRate);
    void Shutdown();
    void Reset();

    virtual void OnApuRegisterWrite(Word address, Byte data, QWord cycle);
    virtual void OnApuChannelStopped(int channel);
    virtual void OnApuNoiseUpdated(int period, int volume, int mode, bool enabled);

private:
    void GenerateWaveforms();
    void GenerateNoiseWaveform(int mode);

    void UpdateChannel(int channel);
    void UpdatePulse(int channel);
    void UpdateTriangle();
    void UpdateNoise();

    int GetPulseFrequency(int channel) const;
    int GetTriangleFrequency() const;
    int GetChannelVolume(int channel) const;

    bool StartOrUpdateVoice(int voice, const int16_t* samples, uint64_t sampleFrames, int sourceRate, int volume);
    void StopVoice(int voice);

    vgd::AudioMixer* m_pMixer;

    VideoRegion m_Region;
    int m_SampleRate;
    int m_CpuFrequency;

    Byte m_Registers[0x18];

    int16_t m_PulseSamples[2][4][WaveformSize];
    int16_t m_TriangleSamples[WaveformSize];
    int16_t m_NoiseSamples[2][NoiseWaveformSize];

    bool m_VoicePlaying[4];
    bool m_IsInitialized;

    int m_PulseDuty[2];

    int m_NoiseMode;
    int m_NoisePeriod;
    int m_NoiseVolume;
    bool m_NoiseEnabled;
};

}
