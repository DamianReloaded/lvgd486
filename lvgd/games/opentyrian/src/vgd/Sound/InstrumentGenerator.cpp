#include "InstrumentGenerator.hpp"

#include <math.h>
#include <string.h>

namespace vgd
{

static const float Pi = 3.14159265358979323846f;
static const float TwoPi = 6.28318530717958647692f;

InstrumentGenerator::InstrumentGenerator()
{
    InitializeInstruments();
}

bool InstrumentGenerator::SetInstrument(int program, const Instrument& instrument)
{
    if (program < 0 || program >= InstrumentCount)
        return false;

    m_Instruments[program] = instrument;
    return true;
}

const InstrumentGenerator::Instrument* InstrumentGenerator::GetInstrument(int program) const
{
    if (program < 0 || program >= InstrumentCount)
        return 0;

    return &m_Instruments[program];
}

float InstrumentGenerator::Clamp(float value, float minimum, float maximum)
{
    if (value < minimum)
        return minimum;

    if (value > maximum)
        return maximum;

    return value;
}

void InstrumentGenerator::InitializeInstruments()
{
    for (int i = 0; i < InstrumentCount; ++i)
        InitializeInstrument(i, m_Instruments[i]);
}

void InstrumentGenerator::InitializeInstrument(int program, Instrument& instrument)
{
    memset(&instrument, 0, sizeof(instrument));

    instrument.Type = WaveSine;
    instrument.Attack = 0.02f;
    instrument.Decay = 0.2f;
    instrument.Sustain = 0.7f;
    instrument.Release = 0.25f;
    instrument.Brightness = 1.0f;

    const int family = program / 8;

    switch (family)
    {
        case 0:
            instrument.Type = WavePlucked;
            instrument.Attack = 0.002f;
            instrument.Decay = 0.35f;
            instrument.Sustain = 0.45f;
            instrument.Release = 0.25f;
            instrument.Brightness = 1.3f;
            instrument.Harmonics[0] = 1.0f;
            instrument.Harmonics[1] = 0.55f;
            instrument.Harmonics[2] = 0.30f;
            instrument.Harmonics[3] = 0.18f;
            instrument.Harmonics[4] = 0.08f;
            instrument.Noise = 0.015f;
            break;

        case 1:
            instrument.Type = WaveSine;
            instrument.Attack = 0.005f;
            instrument.Decay = 0.4f;
            instrument.Sustain = 0.35f;
            instrument.Release = 0.3f;
            instrument.Harmonics[0] = 1.0f;
            instrument.Harmonics[1] = 0.35f;
            instrument.Harmonics[2] = 0.12f;
            instrument.Harmonics[3] = 0.05f;
            break;

        case 2:
            instrument.Type = WaveTriangle;
            instrument.Attack = 0.01f;
            instrument.Decay = 0.3f;
            instrument.Sustain = 0.75f;
            instrument.Release = 0.3f;
            instrument.Harmonics[0] = 1.0f;
            instrument.Harmonics[2] = 0.25f;
            instrument.Harmonics[4] = 0.10f;
            break;

        case 3:
            instrument.Type = WaveSquare;
            instrument.Attack = 0.005f;
            instrument.Decay = 0.1f;
            instrument.Sustain = 0.9f;
            instrument.Release = 0.15f;
            instrument.Harmonics[0] = 1.0f;
            instrument.Harmonics[1] = 0.5f;
            instrument.Harmonics[2] = 0.33f;
            instrument.Harmonics[3] = 0.25f;
            instrument.Harmonics[4] = 0.2f;
            break;

        case 4:
            instrument.Type = WaveSaw;
            instrument.Attack = 0.04f;
            instrument.Decay = 0.3f;
            instrument.Sustain = 0.8f;
            instrument.Release = 0.35f;
            instrument.Brightness = 1.2f;
            instrument.Harmonics[0] = 1.0f;
            instrument.Harmonics[1] = 0.5f;
            instrument.Harmonics[2] = 0.33f;
            instrument.Harmonics[3] = 0.25f;
            instrument.Harmonics[4] = 0.2f;
            instrument.Harmonics[5] = 0.16f;
            break;

        case 5:
            instrument.Type = WaveSaw;
            instrument.Attack = 0.03f;
            instrument.Decay = 0.2f;
            instrument.Sustain = 0.85f;
            instrument.Release = 0.25f;
            instrument.Brightness = 1.4f;
            instrument.Detune = 0.003f;
            instrument.Harmonics[0] = 1.0f;
            instrument.Harmonics[1] = 0.7f;
            instrument.Harmonics[2] = 0.45f;
            instrument.Harmonics[3] = 0.3f;
            instrument.Harmonics[4] = 0.2f;
            instrument.Harmonics[5] = 0.12f;
            break;

        case 6:
            instrument.Type = WaveSquare;
            instrument.Attack = 0.015f;
            instrument.Decay = 0.15f;
            instrument.Sustain = 0.8f;
            instrument.Release = 0.2f;
            instrument.Brightness = 1.3f;
            instrument.Harmonics[0] = 1.0f;
            instrument.Harmonics[1] = 0.8f;
            instrument.Harmonics[2] = 0.5f;
            instrument.Harmonics[3] = 0.3f;
            instrument.Noise = 0.02f;
            break;

        case 7:
            instrument.Type = WaveTriangle;
            instrument.Attack = 0.01f;
            instrument.Decay = 0.25f;
            instrument.Sustain = 0.65f;
            instrument.Release = 0.25f;
            instrument.Harmonics[0] = 1.0f;
            instrument.Harmonics[1] = 0.2f;
            instrument.Harmonics[2] = 0.1f;
            break;

        default:
            instrument.Type = WaveSine;
            instrument.Attack = 0.02f;
            instrument.Decay = 0.2f;
            instrument.Sustain = 0.7f;
            instrument.Release = 0.25f;
            instrument.Harmonics[0] = 1.0f;
            instrument.Harmonics[1] = 0.3f;
            instrument.Harmonics[2] = 0.15f;
            break;
    }

    float variation = 1.0f + ((program % 8) - 3.5f) * 0.035f;

    for (int i = 0; i < 16; ++i)
    {
        instrument.Harmonics[i] *= variation;
        variation *= 0.96f;
    }

    instrument.Detune += ((program % 8) - 3.5f) * 0.00035f;
}

float InstrumentGenerator::GenerateNoise(unsigned int& seed) const
{
    seed = seed * 1664525u + 1013904223u;
    return ((float)((seed >> 8) & 0xFFFF) / 32767.5f) - 1.0f;
}

float InstrumentGenerator::GenerateHarmonics(const Instrument& instrument, float phase, float frequency, float time, int note, int velocity, int sampleRate, int brightnessSetting) const
{
    float result = 0.0f;
    float total = 0.0f;

    const float brightness = Clamp(
        instrument.Brightness * ((float)brightnessSetting / 100.0f),
        0.0f, 2.5f);

    for (int i = 0; i < 16; ++i)
    {
        const float harmonic = (float)(i + 1);
        const float weight = instrument.Harmonics[i];

        if (weight <= 0.0f)
            continue;

        if (frequency * harmonic >= (float)sampleRate * 0.48f)
            continue;

        const float rolloff =
            1.0f / powf(harmonic, 0.5f + (2.0f - brightness) * 0.7f);

        float amplitude = weight * rolloff;

        if (instrument.Type == WavePlucked)
            amplitude *= expf(-time * harmonic * 0.8f);

        const float detune = instrument.Detune * harmonic;
        const float harmonicPhase = phase * harmonic * (1.0f + detune);

        result += sinf(harmonicPhase) * amplitude;
        total += amplitude;
    }

    return total > 0.0f ? result / total : 0.0f;
}

float InstrumentGenerator::GenerateWaveform(const Instrument& instrument, float phase, float frequency, float time, int note, int velocity, int sampleRate, int brightnessSetting) const
{
    float value = 0.0f;

    switch (instrument.Type)
    {
        case WaveSine:
            value = sinf(phase);
            break;

        case WaveTriangle:
            value = asinf(sinf(phase)) * (2.0f / Pi);
            break;

        case WaveSaw:
        {
            value = 0.0f;

            for (int i = 1; i <= 16; ++i)
            {
                if (frequency * (float)i >= (float)sampleRate * 0.48f)
                    break;

                value -= sinf(phase * (float)i) / (float)i;
            }

            value *= 0.6366f;
            break;
        }

        case WaveSquare:
            value = sinf(phase) >= 0.0f ? 1.0f : -1.0f;
            break;

        case WavePulse:
            value = fmodf(phase, TwoPi) < TwoPi * 0.25f ? 1.0f : -1.0f;
            break;

        case WaveNoise:
            value = 0.0f;
            break;

        case WavePlucked:
            value = GenerateHarmonics(instrument, phase, frequency, time, note, velocity, sampleRate, brightnessSetting);
            break;
    }

    const float harmonics = GenerateHarmonics(
        instrument, phase, frequency, time, note, velocity, sampleRate, brightnessSetting);

    if (instrument.Type == WavePlucked)
        return harmonics;

    return value * 0.35f + harmonics * 0.65f;
}

float InstrumentGenerator::GenerateEnvelope(const Instrument& instrument, float time, float duration, int attackMs, int decayMs, int releaseMs) const
{
    float attack = instrument.Attack;
    float decay = instrument.Decay;
    const float sustain = Clamp(instrument.Sustain, 0.0f, 1.0f);
    float release = instrument.Release;

    if (attackMs >= 0)
        attack = (float)attackMs / 1000.0f;

    if (decayMs >= 0)
        decay = (float)decayMs / 1000.0f;

    if (releaseMs >= 0)
        release = (float)releaseMs / 1000.0f;

    attack = Clamp(attack, 0.0f, duration);
    decay = Clamp(decay, 0.0f, duration);
    release = Clamp(release, 0.0f, duration);

    const float releaseStart = duration - release;

    if (release > 0.0f && time >= releaseStart)
    {
        const float releaseTime = time - releaseStart;
        return sustain * Clamp(1.0f - releaseTime / release, 0.0f, 1.0f);
    }

    if (attack > 0.0f && time < attack)
        return Clamp(time / attack, 0.0f, 1.0f);

    time -= attack;

    if (decay > 0.0f && time < decay)
        return 1.0f - ((1.0f - sustain) * (time / decay));

    return sustain;
}

}