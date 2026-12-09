#ifndef VGD_MIDI_FROM_SPC_HPP
#define VGD_MIDI_FROM_SPC_HPP

#include <stdint.h>
#include <stddef.h>
#include "MidiSong.hpp"

namespace vgd
{
    class MidiFromSpc
    {
    public:
        struct Options
        {
            unsigned int TicksPerQuarter;
            unsigned int MaxDurationTicks;
            unsigned int MaxInstructionsPerChannel;
            bool LoopSong;
            bool ConvertPercussion;

            Options()
                : TicksPerQuarter(48),
                  MaxDurationTicks(0),
                  MaxInstructionsPerChannel(100000),
                  LoopSong(false),
                  ConvertPercussion(true)
            {
            }
        };

        MidiFromSpc();

        bool Convert(const uint8_t* ram, const uint8_t* loaded, size_t ramSize,
                     uint16_t songAddress, MidiSong& output);

        bool Convert(const uint8_t* ram, const uint8_t* loaded, size_t ramSize,
                     uint16_t songAddress, MidiSong& output, const Options& options);

    private:
        struct ChannelState
        {
            unsigned int NoteLength;
            uint8_t Velocity;
            uint8_t Volume;
            uint8_t Pan;
            uint8_t Instrument;
            int Transposition;
            unsigned int InstructionCount;
            uint8_t Gate;
        };

        struct PhraseLoopState
        {
            uint16_t Target;
            uint8_t Remaining;
        };

        const uint8_t* m_Ram;
        const uint8_t* m_Loaded;
        size_t m_RamSize;
        MidiSong* m_Output;
        Options m_Options;

        ChannelState m_Channels[8];
        PhraseLoopState m_PhraseLoops[32];

        unsigned int m_PhraseLoopCount;
        unsigned int m_SourceTick;
        unsigned int m_FinalTick;
        unsigned int m_GlobalVolume;
        unsigned int m_Tempo;
        int m_GlobalTransposition;
        bool m_Finished;
        uint8_t m_PercussionBaseId;

        bool Read8(uint16_t address, uint8_t& value) const;
        bool Read16(uint16_t address, uint16_t& value) const;

        bool ParseSong(uint16_t songAddress);
        bool DecodePhrase(uint16_t phraseAddress, unsigned int startTick,
                          unsigned int& endTick);
        bool DecodePattern(uint16_t patternAddress, unsigned int startTick,
                           unsigned int channelIndex, unsigned int& endTick,
                           unsigned int callDepth);

        bool HandleEffect(unsigned int channelIndex, uint8_t effect,
                        uint16_t& address, unsigned int& tick,
                        unsigned int callDepth);

        bool AddNoteOn(unsigned int channel, uint8_t note, uint8_t velocity,
                       unsigned int tick);
        bool AddNoteOff(unsigned int channel, uint8_t note, unsigned int tick);
        bool AddProgramChange(unsigned int channel, uint8_t program,
                              unsigned int tick);
        bool AddController(unsigned int channel, uint8_t controller,
                           uint8_t value, unsigned int tick);
        bool AddTempo(unsigned int sourceTick, unsigned int tempoValue);

        unsigned int ConvertTick(unsigned int sourceTick) const;
        unsigned int GetTempoMicroseconds(unsigned int tempoValue) const;
        unsigned int GetChannelVelocity(const ChannelState& channel) const;

        static int ClampMidiValue(int value);
        static unsigned int MaxUnsigned(unsigned int a, unsigned int b);
        static unsigned int GetEffectLength(uint8_t effect);
        static bool IsPercussionInstrument(uint8_t instrument);
        static uint8_t GetPercussionNote(uint8_t instrument);
        static uint8_t GetGmProgram(uint8_t instrument);
    };
}

#endif