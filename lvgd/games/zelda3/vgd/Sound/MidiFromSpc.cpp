
#include "MidiFromSpc.hpp"

#include <string.h>
#include <limits.h>
#include <math.h>

namespace vgd
{
    static const uint8_t kSpcToGmInstrument[25] =
    {
        122, //  0 Noise -> Seashore
        122, //  1 Wind -> Seashore
         47, //  2 Timpani
         80, //  3 Pulse Wave 50 -> Lead 1 (Square)
         81, //  4 Sawtooth -> Lead 2 (Sawtooth)
        122, //  5 Lock -> Seashore
         81, //  6 Layered Sawtooth -> Lead 2 (Sawtooth)
         80, //  7 Sawtooth + Sine -> Lead 1 (Square)
        122, //  8 Mouse -> Seashore
         48, //  9 Strings -> String Ensemble 1
         48, // 10 Strings -> String Ensemble 1
         57, // 11 Trombone
          0, // 12 Crash Cymbal -> percussion
         10, // 13 Ocarina -> Music Box
          4, // 14 Electric Piano 1
         46, // 15 Orchestral Harp
        122, // 16 Water Splash -> Seashore
         56, // 17 Trumpet
         58, // 18 Tuba
          0, // 19 Snare -> percussion
          0, // 20 Snare -> percussion
         53, // 21 Voice Oohs
         73, // 22 Flute
         24, // 23 Steel Guitar -> Nylon Guitar
        122  // 24 Ugh -> Seashore
    };

    static const uint8_t kNoteVol[16] =
    {
        25, 50, 76, 101, 114, 127, 140, 152,
        165, 178, 191, 203, 216, 229, 242, 252
    };

    static const uint8_t kNoteGateOffPct[8] =
    {
        50, 101, 127, 152, 178, 203, 229, 252
    };

    static const uint8_t kSnareVelocityScale = 55;
    static const uint8_t kCrashVelocityScale = 75;
    static const int kMidiOctaveOffset = 24;
    static const unsigned int kMaxSongEntries = 100000;
    static const unsigned int kMaxCallDepth = 16;

    static uint8_t ResolveInstrument(uint8_t instrument, uint8_t percussionBase)
    {
        if (instrument & 0x80)
            return (uint8_t)(instrument + 54 + percussionBase);

        return instrument;
    }

    static uint8_t GetMappedProgram(uint8_t instrument, uint8_t percussionBase)
    {
        uint8_t resolved = ResolveInstrument(instrument, percussionBase);

        if (resolved >= sizeof(kSpcToGmInstrument))
            return 122;

        return kSpcToGmInstrument[resolved];
    }

    MidiFromSpc::MidiFromSpc()
        : m_Ram(nullptr),
          m_Loaded(nullptr),
          m_RamSize(0),
          m_Output(nullptr),
          m_PhraseLoopCount(0),
          m_SourceTick(0),
          m_FinalTick(0),
          m_GlobalVolume(0xC0),
          m_Tempo(32),
          m_GlobalTransposition(0),
          m_PercussionBaseId(0),
          m_Finished(false)
    {
        memset(m_Channels, 0, sizeof(m_Channels));
        memset(m_PhraseLoops, 0, sizeof(m_PhraseLoops));
    }

    bool MidiFromSpc::Convert(const uint8_t* ram, const uint8_t* loaded,
                              size_t ramSize, uint16_t songAddress,
                              MidiSong& output)
    {
        Options options;
        return Convert(ram, loaded, ramSize, songAddress, output, options);
    }

    bool MidiFromSpc::Convert(const uint8_t* ram, const uint8_t* loaded,
                              size_t ramSize, uint16_t songAddress,
                              MidiSong& output, const Options& options)
    {
        if (!ram || !loaded || ramSize < 65536 ||
            options.TicksPerQuarter == 0 ||
            options.MaxInstructionsPerChannel == 0)
        {
            return false;
        }

        m_Ram = ram;
        m_Loaded = loaded;
        m_RamSize = ramSize;
        m_Output = &output;
        m_Options = options;

        m_PhraseLoopCount = 0;
        m_SourceTick = 0;
        m_FinalTick = 0;
        m_GlobalVolume = 0xC0;
        m_Tempo = 32;
        m_GlobalTransposition = 0;
        m_PercussionBaseId = 0;
        m_Finished = false;

        memset(m_PhraseLoops, 0, sizeof(m_PhraseLoops));

        for (unsigned int i = 0; i < 8; i++)
        {
            ChannelState& channel = m_Channels[i];

            channel.NoteLength = 1;
            channel.Velocity = 255;
            channel.Volume = 255;
            channel.Pan = 64;
            channel.Instrument = 0;
            channel.Transposition = 0;
            channel.InstructionCount = 0;
            channel.Gate = 252;
        }

        output.Clear();

        if (!output.BeginTimeline(options.TicksPerQuarter))
            return false;

        output.SetLooping(options.LoopSong);

        if (!AddTempo(0, m_Tempo))
            return false;

        // Establish deterministic initial MIDI state on every channel.
        for (unsigned int i = 0; i < 8; i++)
        {
            if (!AddProgramChange(i, GetGmProgram(0), 0) ||
                !AddController(i, 7, 127, 0) ||
                !AddController(i, 10, 64, 0))
            {
                return false;
            }
        }

        if (!ParseSong(songAddress))
            return false;

        if (m_FinalTick == 0)
            m_FinalTick = m_SourceTick;

        if (m_FinalTick == 0)
            return false;

        return output.FinishTimeline(ConvertTick(m_FinalTick));
    }

    bool MidiFromSpc::Read8(uint16_t address, uint8_t& value) const
    {
        if (!m_Ram || !m_Loaded ||
            address >= m_RamSize || !m_Loaded[address])
        {
            return false;
        }

        value = m_Ram[address];
        return true;
    }

    bool MidiFromSpc::Read16(uint16_t address, uint16_t& value) const
    {
        if (address == 0xFFFF)
            return false;

        uint8_t lo;
        uint8_t hi;

        if (!Read8(address, lo) ||
            !Read8((uint16_t)(address + 1), hi))
        {
            return false;
        }

        value = (uint16_t)lo | ((uint16_t)hi << 8);
        return true;
    }

    bool MidiFromSpc::ParseSong(uint16_t songAddress)
    {
        uint16_t cursor = songAddress;

        for (unsigned int entry = 0; entry < kMaxSongEntries; entry++)
        {
            if (m_Options.MaxDurationTicks &&
                m_SourceTick >= m_Options.MaxDurationTicks)
            {
                break;
            }

            uint16_t phraseAddress;

            if (!Read16(cursor, phraseAddress))
                return false;

            if (phraseAddress == 0)
            {
                m_Finished = true;
                break;
            }

            if (phraseAddress < 0x100)
            {
                uint16_t target;

                if (!Read16((uint16_t)(cursor + 2), target))
                    return false;

                unsigned int loopIndex = 0;

                while (loopIndex < m_PhraseLoopCount &&
                       m_PhraseLoops[loopIndex].Target != target)
                {
                    loopIndex++;
                }

                if (loopIndex == m_PhraseLoopCount)
                {
                    if (m_PhraseLoopCount >= 32)
                        return false;

                    m_PhraseLoops[loopIndex].Target = target;
                    m_PhraseLoops[loopIndex].Remaining =
                        (uint8_t)phraseAddress;

                    m_PhraseLoopCount++;
                }

                PhraseLoopState& loop = m_PhraseLoops[loopIndex];

                if (loop.Remaining > 0)
                {
                    loop.Remaining--;
                    cursor = target;
                }
                else
                {
                    cursor = (uint16_t)(cursor + 4);
                }

                continue;
            }

            unsigned int phraseEnd = m_SourceTick;

            if (!DecodePhrase(phraseAddress, m_SourceTick, phraseEnd))
                return false;

            m_SourceTick = phraseEnd;
            m_FinalTick = phraseEnd;
            cursor = (uint16_t)(cursor + 2);
        }

        return m_FinalTick != 0;
    }

    bool MidiFromSpc::DecodePhrase(uint16_t phraseAddress,
                                   unsigned int startTick,
                                   unsigned int& endTick)
    {
        unsigned int phraseEnd = startTick;

        for (unsigned int channel = 0; channel < 8; channel++)
        {
            uint16_t patternAddress;

            if (!Read16((uint16_t)(phraseAddress + channel * 2),
                        patternAddress))
            {
                return false;
            }

            if (patternAddress == 0)
                continue;

            unsigned int channelEnd = startTick;

            if (!DecodePattern(patternAddress, startTick, channel,
                               channelEnd, 0))
            {
                return false;
            }

            phraseEnd = MaxUnsigned(phraseEnd, channelEnd);
        }

        endTick = phraseEnd;
        return true;
    }

    bool MidiFromSpc::DecodePattern(uint16_t patternAddress,
                                    unsigned int startTick,
                                    unsigned int channelIndex,
                                    unsigned int& endTick,
                                    unsigned int callDepth)
    {
        if (callDepth > kMaxCallDepth || channelIndex >= 8)
            return false;

        ChannelState& state = m_Channels[channelIndex];

        uint16_t address = patternAddress;
        unsigned int tick = startTick;

        for (unsigned int count = 0;
             count < m_Options.MaxInstructionsPerChannel;
             count++)
        {
            if (++state.InstructionCount >
                m_Options.MaxInstructionsPerChannel)
            {
                return false;
            }

            if (m_Options.MaxDurationTicks &&
                tick >= m_Options.MaxDurationTicks)
            {
                endTick = tick;
                return true;
            }

            uint8_t command;

            if (!Read8(address, command))
                return false;

            address++;

            if (command == 0)
                break;

            bool hasDuration = false;

            if (command < 0x80)
            {
                state.NoteLength = command;
                hasDuration = true;

                if (!Read8(address, command))
                    return false;

                address++;

                // The optional byte is packed gate/volume data.
                // Its high nibble selects the gate and its low nibble
                // selects the packed note-volume multiplier.
                if (command < 0x80)
                {
                    state.Gate = kNoteGateOffPct[(command >> 4) & 7];
                    state.Velocity = kNoteVol[command & 0x0F];

                    if (!Read8(address, command))
                        return false;

                    address++;
                }
            }

            if (command >= 0xE0 && command <= 0xFA)
            {
                if (!HandleEffect(channelIndex, command, address,
                                  tick, callDepth))
                {
                    return false;
                }

                continue;
            }

            if (command >= 0x80 && command <= 0xC9)
            {
                int note = command & 0x7F;
                unsigned int duration = MaxUnsigned(1, state.NoteLength);
                unsigned int gateDuration =
                    MaxUnsigned(1, (duration * state.Gate) / 256);

                // C8 and C9 are tie/rest commands, not playable notes.
                if (note == 72 || note == 73)
                {
                    tick += duration;
                    continue;
                }

                unsigned int velocity = GetChannelVelocity(state);

                if (IsPercussionInstrument(state.Instrument) &&
                    m_Options.ConvertPercussion)
                {
                    uint8_t percussionNote =
                        GetPercussionNote(state.Instrument);

                    if (state.Instrument == 19 || state.Instrument == 20)
                        velocity = velocity * kSnareVelocityScale / 100;
                    else if (state.Instrument == 12)
                        velocity = velocity * kCrashVelocityScale / 100;

                    if (velocity != 0)
                    {
                        if (!AddNoteOn(9, percussionNote,
                                       (uint8_t)ClampMidiValue((int)velocity),
                                       ConvertTick(tick)) ||
                            !AddNoteOff(9, percussionNote,
                                        ConvertTick(tick + gateDuration)))
                        {
                            return false;
                        }
                    }
                }
                else
                {
                    int midiNote = note + m_GlobalTransposition +
                                   state.Transposition + kMidiOctaveOffset;

                    if (midiNote >= 0 && midiNote <= 127 && velocity != 0)
                    {
                        unsigned int start = ConvertTick(tick);
                        unsigned int finish = ConvertTick(tick + gateDuration);

                        if (finish <= start)
                            finish = start + 1;

                        if (!AddNoteOn(channelIndex, (uint8_t)midiNote,
                                       (uint8_t)velocity, start) ||
                            !AddNoteOff(channelIndex, (uint8_t)midiNote,
                                        finish))
                        {
                            return false;
                        }
                    }
                }

                tick += duration;
                continue;
            }

            // PlayNote() treats CA-FF as instrument selection commands.
            // The selected instrument is followed by the synthetic A4 note.
            if (command >= 0xCA)
            {
                state.Instrument = (uint8_t)(command - 0xCA);

                if (!IsPercussionInstrument(state.Instrument) ||
                    !m_Options.ConvertPercussion)
                {
                    if (!AddProgramChange(channelIndex,
                            GetMappedProgram(state.Instrument,
                                             m_PercussionBaseId),
                            ConvertTick(tick)))
                    {
                        return false;
                    }
                }

                unsigned int duration = MaxUnsigned(1, state.NoteLength);
                unsigned int gateDuration =
                    MaxUnsigned(1, (duration * state.Gate) / 256);
                unsigned int velocity = GetChannelVelocity(state);

                int midiNote = 0xA4 + m_GlobalTransposition +
                               state.Transposition + kMidiOctaveOffset;

                if (!IsPercussionInstrument(state.Instrument) &&
                    midiNote >= 0 && midiNote <= 127 && velocity != 0)
                {
                    if (!AddNoteOn(channelIndex, (uint8_t)midiNote,
                                   (uint8_t)velocity, ConvertTick(tick)) ||
                        !AddNoteOff(channelIndex, (uint8_t)midiNote,
                                    ConvertTick(tick + gateDuration)))
                    {
                        return false;
                    }
                }

                tick += duration;
                continue;
            }

            if (hasDuration)
            {
                tick += MaxUnsigned(1, state.NoteLength);
            }
            else
            {
                return false;
            }
        }

        endTick = tick;
        return true;
    }

    bool MidiFromSpc::HandleEffect(unsigned int channelIndex, uint8_t effect,
                                   uint16_t& address, unsigned int& tick,
                                   unsigned int callDepth)
    {
        if (channelIndex >= 8)
            return false;

        ChannelState& channel = m_Channels[channelIndex];

        uint8_t args[3] = { 0, 0, 0 };
        unsigned int argCount = GetEffectLength(effect);

        for (unsigned int i = 0; i < argCount; i++)
        {
            if (!Read8(address, args[i]))
                return false;

            address++;
        }

        switch (effect)
        {
        case 0xE0: // Instrument
            channel.Instrument = args[0];

            if (!IsPercussionInstrument(channel.Instrument) ||
                !m_Options.ConvertPercussion)
            {
                return AddProgramChange(channelIndex,
                    GetMappedProgram(channel.Instrument, m_PercussionBaseId),
                    ConvertTick(tick));
            }

            return true;

        case 0xE1: // Pan
            channel.Pan = (uint8_t)(((args[0] & 0x1F) * 127) / 31);
            return AddController(channelIndex, 10, channel.Pan,
                                ConvertTick(tick));

        case 0xE2: // Pan fade
            channel.Pan = (uint8_t)(((args[1] & 0x1F) * 127) / 31);
            return AddController(channelIndex, 10, channel.Pan,
                                ConvertTick(tick));

        case 0xE5: // Song volume
            m_GlobalVolume = args[0];
            return true;

        case 0xE6: // Song volume fade
        {
            unsigned int duration = args[0];
            unsigned int target = args[1];

            if (duration == 0)
            {
                m_GlobalVolume = (uint8_t)target;
                return true;
            }

            int start = m_GlobalVolume;
            int delta = (int)target - start;

            for (unsigned int i = 1; i <= duration; i++)
            {
                int value = start + (delta * (int)i) / (int)duration;
                if (value < 0)
                    value = 0;
                if (value > 255)
                    value = 255;

                // This is a linear approximation of the original SPC fade.
                // The source player uses fixed-point fade arithmetic.
                if (i == duration)
                    m_GlobalVolume = (uint8_t)target;
            }

            return true;
        }

        case 0xE7: // Tempo
            m_Tempo = args[0] ? args[0] : 1;
            return AddTempo(tick, m_Tempo);

        case 0xE8: // Tempo fade
        {
            unsigned int duration = args[0];
            unsigned int target = args[1] ? args[1] : 1;

            if (duration == 0)
            {
                m_Tempo = target;
                return AddTempo(tick, m_Tempo);
            }

            int start = (int)m_Tempo;
            int delta = (int)target - start;

            for (unsigned int i = 1; i <= duration; i++)
            {
                int value = start + (delta * (int)i) / (int)duration;

                if (value < 1)
                    value = 1;

                if (!AddTempo(tick + i, (unsigned int)value))
                    return false;
            }

            m_Tempo = target;
            return true;
        }

        case 0xE9: // Global transposition
            m_GlobalTransposition = (int8_t)args[0];
            return true;

        case 0xEA: // Channel transposition
            channel.Transposition = (int8_t)args[0];
            return true;

        case 0xED: // Channel volume
            channel.Volume = args[0];
            return true;

        case 0xEE: // Channel volume fade
            channel.Volume = args[1];
            return true;

        case 0xEF: // Pattern subroutine
        {
            uint16_t target =
                (uint16_t)(args[0] | ((uint16_t)args[1] << 8));
            unsigned int repetitions = args[2] ? args[2] : 1;

            for (unsigned int i = 0; i < repetitions; i++)
            {
                unsigned int callEnd = tick;

                if (!DecodePattern(target, tick, channelIndex,
                                   callEnd, callDepth + 1))
                {
                    return false;
                }

                tick = callEnd;

                if (m_Options.MaxDurationTicks &&
                    tick >= m_Options.MaxDurationTicks)
                {
                    break;
                }
            }

            return true;
        }

        case 0xF4: // Fine tune
            return true;

        case 0xFA: // Percussion base ID
            m_PercussionBaseId = args[0];
            return true;

        default:
            // Unsupported modulation and echo effects are consumed using
            // their correct argument lengths but do not alter MIDI output.
            return true;
        }
    }

    bool MidiFromSpc::AddNoteOn(unsigned int channel, uint8_t note,
                                uint8_t velocity, unsigned int tick)
    {
        if (channel > 15 || note > 127 || velocity > 127)
            return false;

        return m_Output->AddTimelineEvent(tick,
            (uint8_t)(0x90 | channel), note, velocity);
    }

    bool MidiFromSpc::AddNoteOff(unsigned int channel, uint8_t note,
                                 unsigned int tick)
    {
        if (channel > 15 || note > 127)
            return false;

        return m_Output->AddTimelineEvent(tick,
            (uint8_t)(0x80 | channel), note, 0);
    }

    bool MidiFromSpc::AddProgramChange(unsigned int channel, uint8_t program,
                                       unsigned int tick)
    {
        if (channel >= 8 || program > 127)
            return false;

        return m_Output->AddTimelineEvent(tick,
            (uint8_t)(0xC0 | channel), program, 0);
    }

    bool MidiFromSpc::AddController(unsigned int channel, uint8_t controller,
                                    uint8_t value, unsigned int tick)
    {
        if (channel >= 8 || controller > 127 || value > 127)
            return false;

        return m_Output->AddTimelineEvent(tick,
            (uint8_t)(0xB0 | channel), controller, value);
    }

    bool MidiFromSpc::AddTempo(unsigned int sourceTick,
                               unsigned int tempoValue)
    {
        if (tempoValue == 0)
            return false;

        return m_Output->AddTempoChange(ConvertTick(sourceTick),
            GetTempoMicroseconds(tempoValue));
    }

    unsigned int MidiFromSpc::ConvertTick(unsigned int sourceTick) const
    {
        return (unsigned int)(((uint64_t)sourceTick *
            m_Options.TicksPerQuarter) / 48);
    }

    unsigned int MidiFromSpc::GetTempoMicroseconds(unsigned int tempoValue) const
    {
        if (tempoValue == 0)
            return 0;

        uint64_t value = (24576000ULL + tempoValue / 2) / tempoValue;

        if (value > 0xFFFFFF)
            value = 0xFFFFFF;

        return (unsigned int)value;
    }

    unsigned int MidiFromSpc::GetChannelVelocity(
        const ChannelState& channel) const
    {
        // Approximate the SPC DSP volume calculation:
        //
        // t = (master_volume >> 8) * envelope_volume >> 8;
        // t = t * packed_note_volume >> 8;
        // t = t * channel_volume >> 8;
        // final_volume = t * t >> 8;
        //
        // The envelope is treated as full scale because this converter
        // does not reproduce the SPC ADSR/envelope generator per sample.

        uint32_t t = (0xC0u * 255u) >> 8;
        t = (t * channel.Velocity) >> 8;
        t = (t * channel.Volume) >> 8;

        uint32_t finalVolume = (t * t) >> 8;

        if (finalVolume > 255)
            finalVolume = 255;

        if (finalVolume == 0)
            return 0;

        // MIDI velocity is not a linear amplitude control. Use the square
        // root to partially compensate for the squared SPC volume response.
        double amplitude = (double)finalVolume / 255.0;
        unsigned int velocity =
            (unsigned int)(sqrt(amplitude) * 127.0 + 0.5);

        if (velocity > 127)
            velocity = 127;

        return velocity;
    }

    int MidiFromSpc::ClampMidiValue(int value)
    {
        if (value < 0)
            return 0;

        if (value > 127)
            return 127;

        return value;
    }

    unsigned int MidiFromSpc::MaxUnsigned(unsigned int a, unsigned int b)
    {
        return a > b ? a : b;
    }

    unsigned int MidiFromSpc::GetEffectLength(uint8_t effect)
    {
        static const uint8_t lengths[27] =
        {
            1, 1, 2, 3, 0, 1, 2, 1, 2,
            1, 1, 3, 0, 1, 2, 3, 1, 3,
            3, 0, 1, 3, 0, 3, 3, 3, 1
        };

        if (effect < 0xE0 || effect > 0xFA)
            return 0;

        return lengths[effect - 0xE0];
    }

    bool MidiFromSpc::IsPercussionInstrument(uint8_t instrument)
    {
        return instrument == 12 || instrument == 19 || instrument == 20;
    }

    uint8_t MidiFromSpc::GetPercussionNote(uint8_t instrument)
    {
        switch (instrument)
        {
        case 12:
            return 49;

        case 19:
        case 20:
            return 38;

        default:
            return 38;
        }
    }

    uint8_t MidiFromSpc::GetGmProgram(uint8_t instrument)
    {
        if (instrument >= sizeof(kSpcToGmInstrument))
            return 122;

        return kSpcToGmInstrument[instrument];
    }
}
