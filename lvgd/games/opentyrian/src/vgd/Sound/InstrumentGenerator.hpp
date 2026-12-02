#ifndef VGD_INSTRUMENT_GENERATOR_HPP
#define VGD_INSTRUMENT_GENERATOR_HPP

#include <stdint.h>

namespace vgd
{

class InstrumentGenerator
{
public:
    enum Waveform
    {
        WaveSine,
        WaveTriangle,
        WaveSaw,
        WaveSquare,
        WavePulse,
        WaveNoise,
        WavePlucked
    };

    struct Instrument
    {
        Waveform Type;
        float Harmonics[16];
        float Attack;
        float Decay;
        float Sustain;
        float Release;
        float Brightness;
        float Noise;
        float Detune;
    };

    InstrumentGenerator();

    bool SetInstrument(int program, const Instrument& instrument);
    const Instrument* GetInstrument(int program) const;

    float GenerateWaveform(const Instrument& instrument, float phase, float frequency, float time, int note, int velocity, int sampleRate, int brightness) const;
    float GenerateHarmonics(const Instrument& instrument, float phase, float frequency, float time, int note, int velocity, int sampleRate, int brightness) const;
    float GenerateNoise(unsigned int& seed) const;
    float GenerateEnvelope(const Instrument& instrument, float time, float duration, int attackMs, int decayMs, int releaseMs) const;

    static float Clamp(float value, float minimum, float maximum);

private:
    enum
    {
        InstrumentCount = 128
    };

    Instrument m_Instruments[InstrumentCount];

    void InitializeInstruments();
    void InitializeInstrument(int program, Instrument& instrument);
};

}

#endif