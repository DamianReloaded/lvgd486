
#pragma once

#include "Types.hpp"

namespace vgdnes
{

class ApuListener
{
public:
    virtual ~ApuListener() {}

    virtual void OnApuRegisterWrite(Word address, Byte data, QWord cycle) = 0;
    virtual void OnApuChannelStopped(int channel) = 0;

    virtual void OnApuNoiseUpdated(int period, int volume, int mode, bool enabled)
    {
        (void)period;
        (void)volume;
        (void)mode;
        (void)enabled;
    }
};

class Apu
{
public:
    Apu();

    void Initialize(VideoRegion region, int sampleRate);
    void Reset();
    void Shutdown();

    void Clock();

    void WriteRegister(Word address, Byte data);
    Byte ReadRegister(Word address);

    void SetListener(ApuListener* listener);

    int GenerateSamples(float* buffer, int sampleCount);

    bool IsInitialized() const;
    QWord GetCycleCount() const;

private:
    void ClockFrameSequencer();
    void ClockLengthCounters();
    void ClockNoiseTimer();
    void ClockNoiseEnvelope();
    void SetChannelEnabled(int channel, bool enabled);
    void NotifyNoiseState();

    VideoRegion m_Region;
    int m_SampleRate;
    QWord m_CycleCount;

    Byte m_Registers[0x18];
    Word m_LengthCounters[4];

    ApuListener* m_pListener;

    int m_FrameCycle;
    int m_FrameStep;
    int m_FramePeriod;
    bool m_FiveStepMode;
    bool m_FrameIrqInhibit;

    Word m_NoiseTimerPeriod;
    Word m_NoiseTimerCounter;
    Word m_NoiseShiftRegister;

    Byte m_NoiseEnvelopePeriod;
    Byte m_NoiseEnvelopeDivider;
    Byte m_NoiseEnvelopeDecay;

    bool m_NoiseEnabled;
    bool m_NoiseMode;
    bool m_NoiseConstantVolume;
    bool m_NoiseLengthHalt;
    bool m_NoiseEnvelopeStart;

    int m_LastNoisePeriod;
    int m_LastNoiseVolume;
    int m_LastNoiseMode;
    bool m_LastNoiseEnabled;
    bool m_NoiseStateValid;

    bool m_IsInitialized;
};

}
