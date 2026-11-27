
#include "Apu.hpp"

#include <string.h>

namespace vgdnes
{

static const Word LengthTable[32] =
{
    10, 254, 20, 2, 40, 4, 80, 6,
    160, 8, 60, 10, 14, 12, 26, 14,
    12, 16, 24, 18, 48, 20, 96, 22,
    192, 24, 72, 26, 16, 28, 32, 30
};

static const Word NoisePeriodsNTSC[16] =
{
    4, 8, 16, 32, 64, 96, 128, 160,
    202, 254, 380, 508, 762, 1016, 2034, 4068
};

static const Word NoisePeriodsPAL[16] =
{
    4, 8, 14, 30, 60, 88, 118, 148,
    188, 236, 354, 472, 708, 944, 1890, 3778
};

Apu::Apu()
    : m_Region(RegionNTSC),
      m_SampleRate(44100),
      m_CycleCount(0),
      m_pListener(NULL),
      m_FrameCycle(0),
      m_FrameStep(0),
      m_FramePeriod(7457),
      m_FiveStepMode(false),
      m_FrameIrqInhibit(false),
      m_NoiseTimerPeriod(4),
      m_NoiseTimerCounter(0),
      m_NoiseShiftRegister(1),
      m_NoiseEnvelopePeriod(0),
      m_NoiseEnvelopeDivider(0),
      m_NoiseEnvelopeDecay(0),
      m_NoiseEnabled(false),
      m_NoiseMode(false),
      m_NoiseConstantVolume(false),
      m_NoiseLengthHalt(false),
      m_NoiseEnvelopeStart(false),
      m_LastNoisePeriod(0),
      m_LastNoiseVolume(-1),
      m_LastNoiseMode(-1),
      m_LastNoiseEnabled(false),
      m_NoiseStateValid(false),
      m_IsInitialized(false)
{
    memset(m_Registers, 0, sizeof(m_Registers));
    memset(m_LengthCounters, 0, sizeof(m_LengthCounters));
}

void Apu::Initialize(VideoRegion region, int sampleRate)
{
    m_Region = region;
    m_SampleRate = sampleRate > 0 ? sampleRate : 44100;
    m_IsInitialized = true;
    Reset();
}

void Apu::Reset()
{
    memset(m_Registers, 0, sizeof(m_Registers));
    memset(m_LengthCounters, 0, sizeof(m_LengthCounters));

    m_CycleCount = 0;
    m_FrameCycle = 0;
    m_FrameStep = 0;
    m_FramePeriod = m_Region == RegionPAL ? 8313 : 7457;
    m_FiveStepMode = false;
    m_FrameIrqInhibit = false;

    m_NoiseTimerPeriod = m_Region == RegionPAL ?
        NoisePeriodsPAL[0] : NoisePeriodsNTSC[0];

    m_NoiseTimerCounter = 0;
    m_NoiseShiftRegister = 1;
    m_NoiseEnvelopePeriod = 0;
    m_NoiseEnvelopeDivider = 0;
    m_NoiseEnvelopeDecay = 0;

    m_NoiseEnabled = false;
    m_NoiseMode = false;
    m_NoiseConstantVolume = false;
    m_NoiseLengthHalt = false;
    m_NoiseEnvelopeStart = false;

    m_NoiseStateValid = false;

    if (m_pListener != NULL)
    {
        m_pListener->OnApuChannelStopped(0);
        m_pListener->OnApuChannelStopped(1);
        m_pListener->OnApuChannelStopped(2);
        m_pListener->OnApuChannelStopped(3);

        NotifyNoiseState();
    }
}

void Apu::Shutdown()
{
    Reset();
    m_IsInitialized = false;
}

void Apu::SetListener(ApuListener* listener)
{
    m_pListener = listener;
    m_NoiseStateValid = false;

    if (m_pListener != NULL)
        NotifyNoiseState();
}

void Apu::Clock()
{
    if (!m_IsInitialized)
        return;

    ++m_CycleCount;

    ClockFrameSequencer();

    /*
     * The noise timer is clocked at half the CPU clock rate.
     */
    if ((m_CycleCount & 1) == 0)
        ClockNoiseTimer();
}

void Apu::ClockFrameSequencer()
{
    int quarterFrame = 0;
    int halfFrame = 0;

    ++m_FrameCycle;

    if (m_FrameCycle >= m_FramePeriod)
    {
        m_FrameCycle = 0;
        ++m_FrameStep;

        if (m_FrameStep == 1 || m_FrameStep == 3)
            quarterFrame = 1;

        if (m_FrameStep == 2)
        {
            quarterFrame = 1;
            halfFrame = 1;
        }

        if (m_FrameStep >= (m_FiveStepMode ? 5 : 4))
        {
            if (!m_FiveStepMode)
            {
                quarterFrame = 1;
                halfFrame = 1;
            }

            m_FrameStep = 0;
        }
    }

    if (quarterFrame)
        ClockNoiseEnvelope();

    if (halfFrame)
        ClockLengthCounters();
}

void Apu::ClockLengthCounters()
{
    if (m_LengthCounters[0] != 0 &&
        (m_Registers[0x00] & 0x20) == 0)
    {
        --m_LengthCounters[0];

        if (m_LengthCounters[0] == 0 && m_pListener != NULL)
            m_pListener->OnApuChannelStopped(0);
    }

    if (m_LengthCounters[1] != 0 &&
        (m_Registers[0x04] & 0x20) == 0)
    {
        --m_LengthCounters[1];

        if (m_LengthCounters[1] == 0 && m_pListener != NULL)
            m_pListener->OnApuChannelStopped(1);
    }

    if (m_LengthCounters[2] != 0 &&
        (m_Registers[0x08] & 0x80) == 0)
    {
        --m_LengthCounters[2];

        if (m_LengthCounters[2] == 0 && m_pListener != NULL)
            m_pListener->OnApuChannelStopped(2);
    }

    if (m_LengthCounters[3] != 0 &&
        (m_Registers[0x0C] & 0x20) == 0)
    {
        --m_LengthCounters[3];

        if (m_LengthCounters[3] == 0 && m_pListener != NULL)
            m_pListener->OnApuChannelStopped(3);
    }

    NotifyNoiseState();
}

void Apu::ClockNoiseTimer()
{
    unsigned int tap;
    unsigned int feedback;

    if (m_NoiseTimerCounter != 0)
    {
        --m_NoiseTimerCounter;
        return;
    }

    /*
     * Reload with period - 1 because the current timer tick is
     * the tick that performs the shift.
     */
    m_NoiseTimerCounter = m_NoiseTimerPeriod - 1;

    tap = m_NoiseMode ? 6 : 1;

    feedback = (m_NoiseShiftRegister ^
                (m_NoiseShiftRegister >> tap)) & 1;

    m_NoiseShiftRegister =
        (Word)((m_NoiseShiftRegister >> 1) | (feedback << 14));
}

void Apu::ClockNoiseEnvelope()
{
    if (m_NoiseEnvelopeStart)
    {
        m_NoiseEnvelopeStart = false;
        m_NoiseEnvelopeDecay = 15;
        m_NoiseEnvelopeDivider = m_NoiseEnvelopePeriod;
        NotifyNoiseState();
        return;
    }

    if (m_NoiseEnvelopeDivider != 0)
    {
        --m_NoiseEnvelopeDivider;
        return;
    }

    m_NoiseEnvelopeDivider = m_NoiseEnvelopePeriod;

    if (m_NoiseEnvelopeDecay != 0)
        --m_NoiseEnvelopeDecay;
    else if (m_NoiseLengthHalt)
        m_NoiseEnvelopeDecay = 15;

    NotifyNoiseState();
}

void Apu::NotifyNoiseState()
{
    int volume;
    int period;
    int mode;
    bool enabled;

    if (m_pListener == NULL)
        return;

    period = m_NoiseTimerPeriod;
    mode = m_NoiseMode ? 1 : 0;
    enabled = m_NoiseEnabled && m_LengthCounters[3] != 0;

    volume = m_NoiseConstantVolume ?
        m_NoiseEnvelopePeriod : m_NoiseEnvelopeDecay;

    if (!enabled)
        volume = 0;

    if (m_NoiseStateValid &&
        m_LastNoisePeriod == period &&
        m_LastNoiseVolume == volume &&
        m_LastNoiseMode == mode &&
        m_LastNoiseEnabled == enabled)
        return;

    m_LastNoisePeriod = period;
    m_LastNoiseVolume = volume;
    m_LastNoiseMode = mode;
    m_LastNoiseEnabled = enabled;
    m_NoiseStateValid = true;

    m_pListener->OnApuNoiseUpdated(period, volume, mode, enabled);
}

void Apu::SetChannelEnabled(int channel, bool enabled)
{
    if (!enabled)
    {
        m_LengthCounters[channel] = 0;

        if (m_pListener != NULL)
            m_pListener->OnApuChannelStopped(channel);
    }
}

void Apu::WriteRegister(Word address, Byte data)
{
    int index;

    if (address < 0x4000 || address > 0x4017)
        return;

    index = address - 0x4000;

    if (address == 0x4015)
    {
        m_Registers[index] = data;

        SetChannelEnabled(0, (data & 0x01) != 0);
        SetChannelEnabled(1, (data & 0x02) != 0);
        SetChannelEnabled(2, (data & 0x04) != 0);

        m_NoiseEnabled = (data & 0x08) != 0;
        SetChannelEnabled(3, m_NoiseEnabled);

        NotifyNoiseState();
    }
    else if (address == 0x4017)
    {
        m_Registers[index] = data;

        m_FiveStepMode = (data & 0x80) != 0;
        m_FrameIrqInhibit = (data & 0x40) != 0;

        m_FrameCycle = 0;
        m_FrameStep = 0;

        if (m_FiveStepMode)
        {
            ClockLengthCounters();
            ClockNoiseEnvelope();
        }
    }
    else
    {
        m_Registers[index] = data;

        if (address == 0x400C)
        {
            m_NoiseLengthHalt = (data & 0x20) != 0;
            m_NoiseConstantVolume = (data & 0x10) != 0;
            m_NoiseEnvelopePeriod = data & 0x0F;
            NotifyNoiseState();
        }
        else if (address == 0x400E)
        {
            int modeIndex = data & 0x0F;

            m_NoiseMode = (data & 0x80) != 0;

            m_NoiseTimerPeriod = m_Region == RegionPAL ?
                NoisePeriodsPAL[modeIndex] : NoisePeriodsNTSC[modeIndex];

            m_NoiseTimerCounter = 0;
            NotifyNoiseState();
        }
        else if (address == 0x400F)
        {
            if (m_NoiseEnabled)
                m_LengthCounters[3] = LengthTable[(data >> 3) & 0x1F];

            m_NoiseEnvelopeStart = true;
            NotifyNoiseState();
        }
        else if (address == 0x4003 ||
                 address == 0x4007 ||
                 address == 0x400B)
        {
            int channel;

            channel = address == 0x4003 ? 0 :
                      address == 0x4007 ? 1 : 2;

            if ((m_Registers[0x15] & (1 << channel)) != 0)
                m_LengthCounters[channel] =
                    LengthTable[(data >> 3) & 0x1F];
        }
    }

    if (m_pListener != NULL)
        m_pListener->OnApuRegisterWrite(address, data, m_CycleCount);
}

Byte Apu::ReadRegister(Word address)
{
    Byte status = 0;

    if (address != 0x4015)
        return 0;

    if (m_LengthCounters[0] != 0)
        status |= 0x01;

    if (m_LengthCounters[1] != 0)
        status |= 0x02;

    if (m_LengthCounters[2] != 0)
        status |= 0x04;

    if (m_LengthCounters[3] != 0)
        status |= 0x08;

    return status;
}

int Apu::GenerateSamples(float* buffer, int sampleCount)
{
    if (buffer == NULL || sampleCount <= 0)
        return 0;

    memset(buffer, 0, (size_t)sampleCount * sizeof(float));
    return sampleCount;
}

bool Apu::IsInitialized() const
{
    return m_IsInitialized;
}

QWord Apu::GetCycleCount() const
{
    return m_CycleCount;
}

}
