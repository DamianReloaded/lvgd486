#include "Synthesizer.hpp"

#include <math.h>

namespace vgd
{

static const float Pi = 3.14159265358979323846f;
static const float TwoPi = 6.28318530717958647692f;

static float GenerateOperatorWaveform(InstrumentGenerator::Waveform type, float phase)
{
    switch (type)
    {
        case InstrumentGenerator::WaveTriangle:
            return asinf(sinf(phase)) * (2.0f / Pi);

        case InstrumentGenerator::WaveSaw:
        {
            float value = 0.0f;

            for (int i = 1; i <= 16; ++i)
                value -= sinf(phase * (float)i) / (float)i;

            return value * 0.6366f;
        }

        case InstrumentGenerator::WaveSquare:
            return sinf(phase) >= 0.0f ? 1.0f : -1.0f;

        case InstrumentGenerator::WavePulse:
            return fmodf(phase, TwoPi) < TwoPi * 0.25f ? 1.0f : -1.0f;

        case InstrumentGenerator::WavePlucked:
            return sinf(phase) * 0.7f +
                   sinf(phase * 2.0f) * 0.2f +
                   sinf(phase * 3.0f) * 0.1f;

        case InstrumentGenerator::WaveNoise:
        case InstrumentGenerator::WaveSine:
        default:
            return sinf(phase);
    }
}

Synthesizer::Settings::Settings()
{
    SampleRate = DefaultSampleRate;
    DurationMs = DefaultDuration;
    AttackMs = 20;
    DecayMs = 150;
    ReleaseMs = 250;
    MasterGain = 100;
    Brightness = 100;
    NoiseLevel = 100;
}

Synthesizer::Sample::Sample()
{
    SampleRate = DefaultSampleRate;
    LoopStart = 0;
    LoopEnd = 0;
}

void Synthesizer::Sample::Clear()
{
    Data.Clear();
    LoopStart = 0;
    LoopEnd = 0;
}

int Synthesizer::Sample::GetFrameCount() const
{
    return Data.Size();
}

Synthesizer::Synthesizer()
{
}

void Synthesizer::SetSettings(const Settings& settings)
{
    m_Settings = settings;

    if (m_Settings.SampleRate != 11025 &&
        m_Settings.SampleRate != 22050 &&
        m_Settings.SampleRate != 44100)
        m_Settings.SampleRate = DefaultSampleRate;

    if (m_Settings.DurationMs < 50)
        m_Settings.DurationMs = 50;

    if (m_Settings.MasterGain < 0)
        m_Settings.MasterGain = 0;
    else if (m_Settings.MasterGain > 100)
        m_Settings.MasterGain = 100;

    if (m_Settings.Brightness < 0)
        m_Settings.Brightness = 0;
    else if (m_Settings.Brightness > 200)
        m_Settings.Brightness = 200;

    if (m_Settings.NoiseLevel < 0)
        m_Settings.NoiseLevel = 0;
    else if (m_Settings.NoiseLevel > 200)
        m_Settings.NoiseLevel = 200;
}

const Synthesizer::Settings& Synthesizer::GetSettings() const
{
    return m_Settings;
}

bool Synthesizer::SetInstrument(int program, const Instrument& instrument)
{
    return m_InstrumentGenerator.SetInstrument(program, instrument);
}

const Synthesizer::Instrument* Synthesizer::GetInstrument(int program) const
{
    return m_InstrumentGenerator.GetInstrument(program);
}

float Synthesizer::NoteToFrequency(int note)
{
    return 440.0f * powf(2.0f, ((float)note - 69.0f) / 12.0f);
}

float Synthesizer::Clamp(float value, float minimum, float maximum)
{
    if (value < minimum)
        return minimum;

    if (value > maximum)
        return maximum;

    return value;
}

bool Synthesizer::Generate(int program, int note, int velocity, Sample& sample) const
{
    return GenerateInternal(program, note, velocity, sample, false);
}

bool Synthesizer::GenerateLoopSample(int program, int note, Sample& sample) const
{
    return GenerateInternal(program, note, 127, sample, true);
}

bool Synthesizer::GenerateInternal(int program, int note, int velocity, Sample& sample, bool loop) const
{
    sample.Clear();

    if (program < 0 || program >= InstrumentCount ||
        note < 0 || note > 127 ||
        velocity < 1 || velocity > 127)
        return false;

    const Instrument* instrumentPointer = m_InstrumentGenerator.GetInstrument(program);

    if (!instrumentPointer)
        return false;

    const Instrument& instrument = *instrumentPointer;
    const int sampleRate = m_Settings.SampleRate;
    const int frameCount = loop
        ? LoopFrameCount
        : (sampleRate * m_Settings.DurationMs) / 1000;

    if (frameCount <= 0 || !sample.Data.Resize(frameCount))
        return false;

    sample.SampleRate = sampleRate;
    sample.LoopStart = 0;
    sample.LoopEnd = loop ? frameCount : 0;

    const float frequency = NoteToFrequency(note);
    const float velocityGain = (float)velocity / 127.0f;
    const float masterGain = loop ? 1.0f : (float)m_Settings.MasterGain / 100.0f;
    const float duration = (float)m_Settings.DurationMs / 1000.0f;
    const float brightness =
        Clamp((float)m_Settings.Brightness / 100.0f, 0.0f, 2.0f);

    static const float ModulatorRatios[8] =
    {
        1.0f, 2.0f, 3.0f, 0.5f, 1.5f, 2.5f, 4.0f, 1.41421356f
    };

    const int family = program / 8;
    const int variation = program % 8;

    float modulatorRatio = ModulatorRatios[variation];

    switch (family)
    {
        case 0:
            modulatorRatio *= 2.0f;
            break;

        case 1:
            modulatorRatio *= 1.0f;
            break;

        case 2:
            modulatorRatio *= 3.0f;
            break;

        case 3:
            modulatorRatio *= 1.5f;
            break;

        case 4:
            modulatorRatio *= 1.0f;
            break;

        case 5:
            modulatorRatio *= 2.0f;
            break;

        case 6:
            modulatorRatio *= 0.5f;
            break;

        default:
            modulatorRatio *= 1.0f;
            break;
    }

    modulatorRatio = Clamp(modulatorRatio, 0.25f, 12.0f);

    float harmonicEnergy = 0.0f;

    for (int i = 1; i < 16; ++i)
    {
        if (instrument.Harmonics[i] > 0.0f)
            harmonicEnergy += instrument.Harmonics[i] / (float)(i + 1);
    }

    const float modulationDepth =
        Clamp(0.9f + harmonicEnergy * 2.0f, 0.5f, 4.0f) *
        Clamp(instrument.Brightness, 0.2f, 2.5f) *
        (0.55f + brightness * 0.45f);

    const float feedbackAmount =
        0.08f + (float)variation * 0.025f;

    const float vibratoDepth =
        0.0010f + (float)(variation % 4) * 0.00035f;

    const float vibratoRate =
        4.5f + (float)(variation % 5) * 0.35f;

    const float tremoloDepth =
        0.015f + (float)(variation % 4) * 0.008f;

    Instrument modulatorInstrument = instrument;

    if (instrument.Type == InstrumentGenerator::WavePlucked || family == 0 || family == 3)
    {
        modulatorInstrument.Attack *= 0.45f;
        modulatorInstrument.Decay *= 0.55f;
        modulatorInstrument.Sustain *= 0.25f;
        modulatorInstrument.Release *= 0.65f;
    }
    else if (family == 1 || family == 2 || family == 7)
    {
        modulatorInstrument.Attack *= 0.75f;
        modulatorInstrument.Decay *= 0.85f;
        modulatorInstrument.Sustain *= 0.65f;
    }
    else
    {
        modulatorInstrument.Attack *= 0.65f;
        modulatorInstrument.Decay *= 0.7f;
        modulatorInstrument.Sustain *= 0.45f;
    }

    modulatorInstrument.Sustain =
        Clamp(modulatorInstrument.Sustain, 0.0f, 1.0f);

    Waveform modulatorWaveform = InstrumentGenerator::WaveSine;

    if (family == 2 || family == 7)
        modulatorWaveform = InstrumentGenerator::WaveTriangle;
    else if (family == 3 || family == 6)
        modulatorWaveform = InstrumentGenerator::WaveSquare;
    else if (family == 4 || family == 5)
        modulatorWaveform = InstrumentGenerator::WaveSaw;

    unsigned int seed =
        0x12345678u ^ ((unsigned int)program << 16) ^ ((unsigned int)note << 8);

    float feedbackState = 0.0f;

    for (int i = 0; i < frameCount; ++i)
    {
        float time;
        float phase;
        float progress;

        if (loop)
        {
            progress = (float)i / (float)frameCount;
            time = 0.0f;
            phase = TwoPi * LoopCycles * progress;
        }
        else
        {
            time = (float)i / (float)sampleRate;
            progress = time / duration;
            phase = TwoPi * frequency * time;
        }

        float vibrato;

        if (loop)
            vibrato = sinf(TwoPi * 2.0f * progress) * vibratoDepth;
        else
            vibrato = sinf(TwoPi * vibratoRate * time) * vibratoDepth;

        const float carrierPhase = phase + vibrato;

        const float modulatorPhase =
            carrierPhase * modulatorRatio +
            feedbackState * feedbackAmount;

        float modulator = GenerateOperatorWaveform(
            modulatorWaveform, modulatorPhase);

        const float modulatorEnvelope = loop
            ? 1.0f
            : m_InstrumentGenerator.GenerateEnvelope(
                modulatorInstrument, time, duration, -1, -1, -1);

        feedbackState = feedbackState * 0.35f + modulator * 0.65f;

        const float velocityModulation =
            0.65f + velocityGain * 0.35f;

        float modulationIndex =
            modulationDepth * modulatorEnvelope * velocityModulation;

        if (instrument.Type == InstrumentGenerator::WavePlucked)
            modulationIndex *= expf(-time * 2.5f);

        const float modulatedCarrierPhase =
            carrierPhase + modulator * modulationIndex;

        float value = m_InstrumentGenerator.GenerateWaveform(
            instrument,
            modulatedCarrierPhase,
            frequency,
            time,
            note,
            velocity,
            sampleRate,
            m_Settings.Brightness);

        if (!loop)
        {
            const float noise =
                m_InstrumentGenerator.GenerateNoise(seed) * instrument.Noise *
                ((float)m_Settings.NoiseLevel / 100.0f);

            value += noise;

            const float carrierEnvelope = m_InstrumentGenerator.GenerateEnvelope(
                instrument, time, duration,
                m_Settings.AttackMs,
                m_Settings.DecayMs,
                m_Settings.ReleaseMs);

            const float tremoloPhase = TwoPi * 4.8f * time;

            const float carrierTremolo =
                1.0f - tremoloDepth * (0.5f + 0.5f * sinf(tremoloPhase));

            const float modulatorTremolo =
                1.0f - tremoloDepth * 1.5f *
                (0.5f + 0.5f * sinf(tremoloPhase + 0.7f));

            value *= carrierEnvelope * carrierTremolo;
            value *= velocityGain * masterGain;

            // Retained from the original implementation.
            // This affects the next iteration's modulation only if moved
            // before GenerateWaveform; it does not alter the current sample.
            modulationIndex *= modulatorTremolo;
        }
        else
        {
            const float loopTremolo =
                1.0f - tremoloDepth *
                (0.5f + 0.5f * sinf(TwoPi * 2.0f * progress));

            value *= loopTremolo;
        }

        value = Clamp(value, -1.0f, 1.0f);
        sample.Data[i] = (int16_t)(value * 30000.0f);
    }

    return true;
}

// -----------------------------------------------------------------------------
// Procedural General MIDI percussion
// -----------------------------------------------------------------------------

bool Synthesizer::GenerateDrum(int note, int velocity, Sample& sample) const
{
    sample.Clear();

    if (note < 0 || note > 127 || velocity < 1 || velocity > 127)
        return false;

    enum DrumType
    {
        DrumKick,
        DrumSnare,
        DrumTom,
        DrumHat,
        DrumCymbal,
        DrumClap,
        DrumRim,
        DrumCowbell,
        DrumClick,
        DrumFallback
    };

    DrumType type = DrumFallback;
    float duration = 0.35f;
    float baseFrequency = 180.0f;
    float noiseAmount = 0.0f;
    float toneAmount = 0.0f;
    float decay = 8.0f;

    switch (note)
    {
        case 35:
        case 36:
            type = DrumKick;
            duration = 0.65f;
            baseFrequency = note == 35 ? 72.0f : 92.0f;
            toneAmount = 1.0f;
            noiseAmount = 0.12f;
            decay = 7.0f;
            break;
    }

    if (note == 37 || note == 39 || note == 56 || note == 60 || note == 61 ||
        note == 62 || note == 63 || note == 64 || note == 65 || note == 66 ||
        note == 67 || note == 68 || note == 69 || note == 70 || note == 71 ||
        note == 72 || note == 73 || note == 74 || note == 75 || note == 76 ||
        note == 77 || note == 78 || note == 79 || note == 80 || note == 81)
    {
        type = note == 37 ? DrumRim : DrumFallback;
        duration = 0.18f;
        baseFrequency = 900.0f;
        noiseAmount = 0.55f;
        toneAmount = 0.35f;
        decay = 18.0f;
    }

    switch (note)
    {
        case 38:
        case 40:
            type = DrumSnare;
            duration = 0.48f;
            baseFrequency = note == 38 ? 185.0f : 205.0f;
            toneAmount = 0.55f;
            noiseAmount = 0.45f;
            decay = 10.0f;
            break;

        case 41:
        case 43:
        case 45:
        case 47:
        case 48:
        case 50:
            type = DrumTom;
            duration = 0.55f;
            baseFrequency = 95.0f + (float)(note - 41) * 13.0f;
            toneAmount = 0.95f;
            noiseAmount = 0.12f;
            decay = 6.5f;
            break;

        case 42:
        case 44:
            type = DrumHat;
            duration = 0.12f;
            baseFrequency = 6500.0f;
            toneAmount = 0.65f;
            noiseAmount = 0.25f;
            decay = 38.0f;
            break;

        case 46:
            type = DrumHat;
            duration = 0.15f;
            baseFrequency = 6200.0f;
            toneAmount = 0.75f;
            noiseAmount = 0.2f;
            decay = 5.5f;
            break;

        case 49:
        case 52:
        case 55:
        case 57:
        case 59:
            type = DrumCymbal;
            duration = 0.35f;
            baseFrequency = 3600.0f;
            toneAmount = 0.35f;
            noiseAmount = 0.20f;
            decay = 9.0f;
            break;

        case 51:
        case 53:
        case 54:
        case 58:
            type = DrumCymbal;
            duration = 0.28f;
            baseFrequency = 2600.0f;
            toneAmount = 0.30f;
            noiseAmount = 0.15f;
            decay = 11.0f;
            break;
    }

    if (note == 39)
    {
        type = DrumClap;
        duration = 0.32f;
        noiseAmount = 1.0f;
        toneAmount = 0.0f;
        decay = 13.0f;
    }

    if (note == 37)
    {
        type = DrumRim;
        duration = 0.16f;
        baseFrequency = 1550.0f;
        toneAmount = 0.85f;
        noiseAmount = 0.18f;
        decay = 28.0f;
    }

    if (note == 56)
    {
        type = DrumCowbell;
        duration = 0.42f;
        baseFrequency = 560.0f;
        toneAmount = 1.0f;
        noiseAmount = 0.0f;
        decay = 7.0f;
    }

    if (note == 75 || note == 76 || note == 77 || note == 78 ||
        note == 79 || note == 80 || note == 81)
    {
        type = DrumClick;
        duration = 0.12f;
        baseFrequency = 1300.0f + (float)(note - 75) * 180.0f;
        toneAmount = 0.75f;
        noiseAmount = 0.35f;
        decay = 24.0f;
    }

    const int sampleRate = m_Settings.SampleRate;
    const int frameCount = (int)((float)sampleRate * duration);

    if (frameCount <= 0 || !sample.Data.Resize(frameCount))
        return false;

    sample.SampleRate = sampleRate;
    sample.LoopStart = 0;
    sample.LoopEnd = 0;

    const float velocityGain = (float)velocity / 127.0f;
    const float masterGain = (float)m_Settings.MasterGain / 100.0f;
    const float noiseGain = (float)m_Settings.NoiseLevel / 100.0f;
    const float brightness = (float)m_Settings.Brightness / 100.0f;

    unsigned int seed =
        0xA341316Cu ^ ((unsigned int)note * 0x9E3779B9u) ^
        ((unsigned int)velocity << 16);

    float noiseLow = 0.0f;
    float previousNoise = 0.0f;
    float phase1 = 0.0f;
    float phase2 = 0.0f;
    float phase3 = 0.0f;

    const float metallicFrequencies[6] =
    {
        baseFrequency,
        baseFrequency * 1.342f,
        baseFrequency * 1.731f,
        baseFrequency * 2.113f,
        baseFrequency * 2.487f,
        baseFrequency * 3.019f
    };

    for (int i = 0; i < frameCount; ++i)
    {
        const float time = (float)i / (float)sampleRate;
        const float noise = m_InstrumentGenerator.GenerateNoise(seed);

        const float noiseCutoff =
            type == DrumHat || type == DrumCymbal ? 0.12f : 0.035f;

        noiseLow += (noise - noiseLow) * noiseCutoff;
        const float highNoise = noise - noiseLow;

        float envelope = expf(-time * decay);
        float tone = 0.0f;
        float transient = 0.0f;

        switch (type)
        {
            case DrumKick:
            {
                const float pitch = baseFrequency *
                    (0.42f + 0.58f * expf(-time * 22.0f));

                phase1 += TwoPi * pitch / (float)sampleRate;
                phase2 += TwoPi * (pitch * 1.98f) / (float)sampleRate;

                tone = sinf(phase1) * 0.9f +
                       sinf(phase2) * 0.1f;

                transient = highNoise * expf(-time * 100.0f) * 0.25f;
                envelope = expf(-time * decay);
                break;
            }

            case DrumSnare:
            {
                const float pitch = baseFrequency *
                    (0.82f + 0.18f * expf(-time * 35.0f));

                phase1 += TwoPi * pitch / (float)sampleRate;
                phase2 += TwoPi * (pitch * 1.61f) / (float)sampleRate;

                tone = sinf(phase1) * 0.72f +
                       sinf(phase2) * 0.28f;

                transient = highNoise * expf(-time * 12.0f);
                envelope = expf(-time * decay);
                break;
            }

            case DrumTom:
            {
                const float pitch = baseFrequency *
                    (0.68f + 0.32f * expf(-time * 17.0f));

                phase1 += TwoPi * pitch / (float)sampleRate;
                phase2 += TwoPi * (pitch * 2.02f) / (float)sampleRate;

                tone = sinf(phase1) * 0.85f +
                       sinf(phase2) * 0.15f;

                transient = highNoise * expf(-time * 55.0f) * 0.2f;
                envelope = expf(-time * decay);
                break;
            }

            case DrumHat:
            case DrumCymbal:
            {
                float metallic = 0.0f;

                for (int p = 0; p < 6; ++p)
                {
                    const float frequency = metallicFrequencies[p];
                    const float weight = 1.0f / (float)(p + 1);

                    if (frequency > 0.46f * sampleRate)
                        continue;

                    metallic += sinf(TwoPi * frequency * time) * weight;
                }

                tone = metallic * 0.22f;
                transient = highNoise * 0.85f;
                envelope = expf(-time * decay);
                break;
            }

            case DrumClap:
            {
                const float burst1 = expf(-time * 65.0f);
                const float burst2 = time > 0.018f
                    ? expf(-(time - 0.018f) * 85.0f) : 0.0f;
                const float burst3 = time > 0.036f
                    ? expf(-(time - 0.036f) * 105.0f) : 0.0f;
                const float burst4 = time > 0.055f
                    ? expf(-(time - 0.055f) * 130.0f) : 0.0f;

                transient = highNoise *
                    (burst1 + burst2 * 0.75f +
                     burst3 * 0.55f + burst4 * 0.35f);

                envelope = expf(-time * 8.0f);
                break;
            }

            case DrumRim:
            case DrumCowbell:
            case DrumClick:
            case DrumFallback:
            {
                phase1 += TwoPi * baseFrequency / (float)sampleRate;
                phase2 += TwoPi * (baseFrequency * 1.47f) / (float)sampleRate;
                phase3 += TwoPi * (baseFrequency * 2.13f) / (float)sampleRate;

                tone = sinf(phase1) * 0.55f +
                       sinf(phase2) * 0.30f +
                       sinf(phase3) * 0.15f;

                transient = highNoise * 0.35f;
                envelope = expf(-time * decay);
                break;
            }
        }

        float value = tone * toneAmount * envelope;
        value += transient * noiseAmount * noiseGain;

        if (type == DrumHat || type == DrumCymbal)
            value *= 0.55f + brightness * 0.45f;

        if (type == DrumKick)
            value += previousNoise * 0.0f;

        previousNoise = noise;

        value *= velocityGain * masterGain * 0.85f;
        value = Clamp(value, -1.0f, 1.0f);

        sample.Data[i] = (int16_t)(value * 30000.0f);
    }

    return true;
}

}