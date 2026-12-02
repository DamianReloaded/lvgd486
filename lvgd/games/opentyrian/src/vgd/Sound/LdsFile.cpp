
#include "LdsFile.hpp"
#include "MidiSong.hpp"

#include <string.h>
#include <vector>

namespace vgd
{
    namespace
    {
        static const unsigned int ChannelCount = 9;
        static const unsigned int SoundBankSize = 46;
        static const unsigned int UpdateRate = 70;
        static const unsigned int MaxUpdates = UpdateRate * 60U * 60U;
        static const unsigned int MaxEvents = 1000000U;
        static const int TuneUnitsPerSemitone = 16;
        static const int PitchWheelRange = 12;

        struct Reader
        {
            const unsigned char* Data;
            unsigned int Size;
            unsigned int Pos;

            Reader(const unsigned char* data, unsigned int size)
                : Data(data), Size(size), Pos(0)
            {
            }

            bool ReadU8(unsigned int& value)
            {
                if (Pos >= Size)
                {
                    return false;
                }

                value = Data[Pos++];
                return true;
            }

            bool ReadU16(unsigned int& value)
            {
                if (Pos > Size || Size - Pos < 2)
                {
                    return false;
                }

                value = (unsigned int)Data[Pos] |
                    ((unsigned int)Data[Pos + 1] << 8);

                Pos += 2;
                return true;
            }

            bool Skip(unsigned int count)
            {
                if (Pos > Size || count > Size - Pos)
                {
                    return false;
                }

                Pos += count;
                return true;
            }
        };

        struct Instrument
        {
            unsigned char Raw[SoundBankSize];
            unsigned char MidiProgram;
            unsigned char MidiVelocity;
            int MidiTranspose;
            int FineTune;
            unsigned char KeyOff;
        };

        struct Position
        {
            unsigned int Pattern;
            unsigned char Transpose;
        };

        struct Channel
        {
            unsigned int PackPosition;
            unsigned int PackWait;

            unsigned int KeyCount;
            unsigned int DelayedCount;
            unsigned int DelayedSound;
            int DelayedPitch;

            int ActiveNote;
            int Program;
            int BaseVolume;
            int Volume;
            int NextVolume;
            int FineTune;
            int GlideTo;
            int PitchBend;

            bool HasProgram;
        };

        static int SignedByte(unsigned int value)
        {
            value &= 0xff;
            return (value & 0x80) ? (int)value - 256 : (int)value;
        }

        static int SignedPositionTranspose(unsigned int value)
        {
            value &= 0x7f;
            return (value & 0x40) ? (int)value - 128 : (int)value;
        }

        static int FloorDivide(int value, int divisor)
        {
            int result = value / divisor;

            if (value % divisor < 0)
            {
                --result;
            }

            return result;
        }

        static unsigned char ClampMidi(int value)
        {
            if (value < 0)
            {
                return 0;
            }

            if (value > 127)
            {
                return 127;
            }

            return (unsigned char)value;
        }

        static bool AddEvent(MidiSong& song, unsigned int tick,
            unsigned char status, unsigned char data1, unsigned char data2)
        {
            if (song.GetMidiEventCount() >= MaxEvents)
            {
                return false;
            }

            return song.AddTimelineEvent(tick, status, data1, data2);
        }

        static bool SetPitchBend(MidiSong& song, Channel& channel,
            unsigned int midiChannel, unsigned int tick, int tune)
        {
            if (channel.PitchBend == tune)
            {
                return true;
            }

            int bend = 8192 + (tune * 512) / PitchWheelRange;

            if (bend < 0)
            {
                bend = 0;
            }

            if (bend > 16383)
            {
                bend = 16383;
            }

            if (!AddEvent(song, tick,
                (unsigned char)(0xe0 | midiChannel),
                (unsigned char)(bend & 0x7f),
                (unsigned char)((bend >> 7) & 0x7f)))
            {
                return false;
            }

            channel.PitchBend = tune;
            return true;
        }

        static bool InitializePitchBend(MidiSong& song,
            unsigned int midiChannel, unsigned int tick)
        {
            const unsigned char controllers[][2] =
            {
                { 101, 0 },
                { 100, 0 },
                { 6, PitchWheelRange },
                { 38, 0 },
                { 101, 127 },
                { 100, 127 }
            };

            for (unsigned int i = 0; i < sizeof(controllers) / sizeof(controllers[0]); ++i)
            {
                if (!AddEvent(song, tick,
                    (unsigned char)(0xb0 | midiChannel),
                    controllers[i][0], controllers[i][1]))
                {
                    return false;
                }
            }

            return true;
        }

        static bool NoteOff(MidiSong& song, Channel& channel,
            unsigned int midiChannel, unsigned int tick)
        {
            if (channel.ActiveNote >= 0)
            {
                if (!AddEvent(song, tick,
                    (unsigned char)(0x80 | midiChannel),
                    (unsigned char)channel.ActiveNote, 0))
                {
                    return false;
                }

                channel.ActiveNote = -1;
            }

            return SetPitchBend(song, channel, midiChannel, tick, 0);
        }

        static bool SetVolume(MidiSong& song, Channel& channel,
            unsigned int midiChannel, unsigned int tick, int volume)
        {
            if (volume < 0)
            {
                volume = 0;
            }

            if (volume > 127)
            {
                volume = 127;
            }

            if (channel.Volume == volume)
            {
                return true;
            }

            channel.Volume = volume;

            return AddEvent(song, tick,
                (unsigned char)(0xb0 | midiChannel),
                7, ClampMidi(volume));
        }

        static bool UpdateChannelVolume(MidiSong& song, Channel& channel,
            unsigned int midiChannel, unsigned int tick, unsigned int mainVolume)
        {
            int volume = (channel.BaseVolume * (int)mainVolume) / 255;

            return SetVolume(song, channel, midiChannel, tick, volume);
        }

        static bool SameVoice(const Instrument& a, const Instrument& b)
        {
            for (unsigned int i = 0; i < SoundBankSize; ++i)
            {
                if (i == 1 || i == 6 || i == 14 || i == 41)
                {
                    continue;
                }

                if (a.Raw[i] != b.Raw[i])
                {
                    return false;
                }
            }

            return true;
        }

        static void ReduceDetune(std::vector<Instrument>& instruments)
        {
            std::vector<int> reduced(instruments.size());

            for (unsigned int i = 0; i < instruments.size(); ++i)
            {
                int total = 0;
                int members = 0;

                for (unsigned int j = 0; j < instruments.size(); ++j)
                {
                    if (SameVoice(instruments[i], instruments[j]))
                    {
                        total += instruments[j].FineTune;
                        ++members;
                    }
                }

                if (members == 0)
                {
                    reduced[i] = instruments[i].FineTune;
                    continue;
                }

                int mean = (total < 0 ?
                    total - (members / 2) :
                    total + (members / 2)) / members;

                reduced[i] = instruments[i].FineTune - mean;
            }

            for (unsigned int i = 0; i < instruments.size(); ++i)
            {
                instruments[i].FineTune = reduced[i];
            }
        }

        static int ApplyFineTune(const Instrument& instrument,
            const Channel& channel, int tune)
        {
            int fineTune = SignedByte(
                (unsigned int)(instrument.FineTune + channel.FineTune));

            return tune + fineTune;
        }

        static bool TriggerNote(MidiSong& song, Channel& channel,
            const std::vector<Instrument>& instruments,
            unsigned int sound, int tune,
            unsigned int midiChannel, unsigned int tick)
        {
            if (sound >= instruments.size())
            {
                return false;
            }

            const Instrument& instrument = instruments[sound];

            tune = ApplyFineTune(instrument, channel, tune);
            tune += instrument.MidiTranspose * TuneUnitsPerSemitone;

            if (!NoteOff(song, channel, midiChannel, tick))
            {
                return false;
            }

            int program = instrument.MidiProgram & 0x7f;

            if (!channel.HasProgram || channel.Program != program)
            {
                if (!AddEvent(song, tick,
                    (unsigned char)(0xc0 | midiChannel),
                    (unsigned char)program, 0))
                {
                    return false;
                }

                channel.Program = program;
                channel.HasProgram = true;
            }

            int velocity = instrument.MidiVelocity;

            if (velocity == 0)
            {
                velocity = 100;
            }

            if (channel.NextVolume >= 0)
            {
                velocity = (velocity * channel.NextVolume) / 64;
            }

            velocity = (velocity * channel.Volume) / 127;

            if (velocity < 1)
            {
                velocity = 1;
            }

            if (velocity > 127)
            {
                velocity = 127;
            }

            int midiNote = FloorDivide(tune + 8, TuneUnitsPerSemitone);
            int keyDetune = tune - (midiNote * TuneUnitsPerSemitone);

            if (!SetPitchBend(song, channel, midiChannel, tick, keyDetune))
            {
                return false;
            }

            unsigned char midiPitch = ClampMidi(midiNote);

            if (!AddEvent(song, tick,
                (unsigned char)(0x90 | midiChannel),
                midiPitch, (unsigned char)velocity))
            {
                return false;
            }

            channel.ActiveNote = midiPitch;
            channel.NextVolume = -1;
            channel.FineTune = 0;
            channel.GlideTo = 0;
            channel.KeyCount = instrument.KeyOff;

            return true;
        }

        static bool ProcessDelayedNotes(MidiSong& song,
            Channel* channels,
            const std::vector<Instrument>& instruments,
            unsigned int tick)
        {
            for (unsigned int ch = 0; ch < ChannelCount; ++ch)
            {
                Channel& channel = channels[ch];

                if (channel.DelayedCount == 0)
                {
                    continue;
                }

                --channel.DelayedCount;

                if (channel.DelayedCount == 0)
                {
                    if (!TriggerNote(song, channel, instruments,
                        channel.DelayedSound, channel.DelayedPitch, ch, tick))
                    {
                        return false;
                    }
                }
            }

            return true;
        }

        static bool ProcessKeyOffs(MidiSong& song, Channel* channels,
            unsigned int tick)
        {
            for (unsigned int ch = 0; ch < ChannelCount; ++ch)
            {
                Channel& channel = channels[ch];

                if (channel.KeyCount == 0)
                {
                    continue;
                }

                if (channel.KeyCount == 1)
                {
                    if (!NoteOff(song, channel, ch, tick))
                    {
                        return false;
                    }
                }

                --channel.KeyCount;
            }

            return true;
        }

        static bool DecodeNote(MidiSong& song, Channel& channel,
            const std::vector<Instrument>& instruments,
            const Position& position, unsigned int channelDelay,
            unsigned int command, unsigned int value,
            unsigned int midiChannel, unsigned int tick)
        {
            int transpose = SignedPositionTranspose(position.Transpose);
            unsigned int sound;
            int tune;

            if (position.Transpose & 0x80)
            {
                sound = (unsigned int)((int)value + transpose) & 0x3f;
                tune = (int)command << 4;
            }
            else
            {
                sound = value & 0x3f;
                tune = ((int)command + transpose) << 4;
            }

            if (channelDelay != 0)
            {
                channel.DelayedCount = channelDelay;
                channel.DelayedSound = sound;
                channel.DelayedPitch = tune;

                return true;
            }

            return TriggerNote(song, channel, instruments,
                sound, tune, midiChannel, tick);
        }
    }

    LdsFile::LdsFile()
        : ErrorText("no error")
    {
    }

    bool LdsFile::Fail(const char* message)
    {
        ErrorText = message;
        return false;
    }

    const char* LdsFile::GetError() const
    {
        return ErrorText;
    }

    bool LdsFile::Load(const void* data, unsigned int size, MidiSong& song)
    {
        ErrorText = "no error";

        if (!data)
        {
            return Fail("invalid LDS data pointer");
        }

        if (size < 16)
        {
            return Fail("LDS header is truncated");
        }

        Reader reader((const unsigned char*)data, size);

        unsigned int mode;
        unsigned int speed;
        unsigned int initialTempo;
        unsigned int patternLength;
        unsigned int registerBD;
        unsigned int instrumentCount;
        unsigned char channelDelay[ChannelCount];

        if (!reader.ReadU8(mode) ||
            !reader.ReadU16(speed) ||
            !reader.ReadU8(initialTempo) ||
            !reader.ReadU8(patternLength))
        {
            return Fail("truncated LDS header");
        }

        if (mode > 2)
        {
            return Fail("unsupported LDS playback mode");
        }

        if (patternLength == 0)
        {
            return Fail("invalid LDS pattern length");
        }

        for (unsigned int i = 0; i < ChannelCount; ++i)
        {
            unsigned int value;

            if (!reader.ReadU8(value))
            {
                return Fail("truncated LDS channel delays");
            }

            channelDelay[i] = (unsigned char)value;
        }

        if (!reader.ReadU8(registerBD) ||
            !reader.ReadU16(instrumentCount))
        {
            return Fail("truncated LDS instrument header");
        }

        if (instrumentCount == 0 || instrumentCount > 4096)
        {
            return Fail("invalid LDS instrument count");
        }

        if (reader.Pos > reader.Size ||
            instrumentCount > (reader.Size - reader.Pos) / SoundBankSize)
        {
            return Fail("truncated LDS instrument data");
        }

        std::vector<Instrument> instruments;

        try
        {
            instruments.resize(instrumentCount);
        }
        catch (...)
        {
            return Fail("could not allocate LDS instruments");
        }

        for (unsigned int i = 0; i < instrumentCount; ++i)
        {
            Instrument& instrument = instruments[i];

            for (unsigned int j = 0; j < SoundBankSize; ++j)
            {
                unsigned int value;

                if (!reader.ReadU8(value))
                {
                    return Fail("truncated LDS instrument data");
                }

                instrument.Raw[j] = (unsigned char)value;
            }

            instrument.FineTune = SignedByte(instrument.Raw[14]);
            instrument.KeyOff = instrument.Raw[11];
            instrument.MidiProgram = instrument.Raw[40];
            instrument.MidiVelocity = instrument.Raw[41];
            instrument.MidiTranspose = SignedByte(instrument.Raw[43]);
        }

        ReduceDetune(instruments);

        unsigned int positionCount;

        if (!reader.ReadU16(positionCount) ||
            positionCount == 0 ||
            positionCount > 256)
        {
            return Fail("invalid LDS position count");
        }

        if (reader.Pos > reader.Size ||
            positionCount > (reader.Size - reader.Pos) / 27)
        {
            return Fail("truncated LDS position data");
        }

        std::vector<Position> positions;

        try
        {
            positions.resize(positionCount * ChannelCount);
        }
        catch (...)
        {
            return Fail("could not allocate LDS positions");
        }

        for (unsigned int i = 0; i < positionCount * ChannelCount; ++i)
        {
            unsigned int pattern;
            unsigned int transpose;

            if (!reader.ReadU16(pattern) || !reader.ReadU8(transpose))
            {
                return Fail("truncated LDS position data");
            }

            positions[i].Pattern = pattern / 2;
            positions[i].Transpose = (unsigned char)transpose;
        }

        if (!reader.Skip(2))
        {
            return Fail("truncated LDS digital sound header");
        }

        if ((reader.Size - reader.Pos) & 1)
        {
            return Fail("LDS pattern data has an odd byte count");
        }

        unsigned int patternCount = (reader.Size - reader.Pos) / 2;

        if (patternCount == 0)
        {
            return Fail("LDS file contains no pattern data");
        }

        std::vector<unsigned int> patterns;

        try
        {
            patterns.resize(patternCount);
        }
        catch (...)
        {
            return Fail("could not allocate LDS patterns");
        }

        for (unsigned int i = 0; i < patternCount; ++i)
        {
            if (!reader.ReadU16(patterns[i]))
            {
                return Fail("truncated LDS pattern data");
            }
        }

        if (reader.Pos != reader.Size)
        {
            return Fail("invalid LDS pattern data size");
        }

        Channel channels[ChannelCount];
        memset(channels, 0, sizeof(channels));

        for (unsigned int i = 0; i < ChannelCount; ++i)
        {
            channels[i].ActiveNote = -1;
            channels[i].NextVolume = -1;
            channels[i].BaseVolume = 127;
            channels[i].Volume = 127;
        }

        song.Clear();

        if (!song.BeginTimeline(UpdateRate) ||
            !song.AddTempoChange(0, 1000000))
        {
            song.Clear();
            return Fail("could not initialize LDS timeline");
        }

        for (unsigned int ch = 0; ch < ChannelCount; ++ch)
        {
            if (!InitializePitchBend(song, ch, 0))
            {
                song.Clear();
                return Fail("could not initialize MIDI pitch bend");
            }
        }

        unsigned int currentTick = 0;
        unsigned int position = 0;
        unsigned int patternRow = 0;
        unsigned int tempoCounter = 3;
        unsigned int tempo = initialTempo;
        unsigned int mainVolume = 255;

        bool playing = true;
        bool looped = false;
        bool stopped = false;

        while (playing && !looped && currentTick < MaxUpdates)
        {
            if (!ProcessDelayedNotes(song, channels, instruments, currentTick))
            {
                stopped = true;
                break;
            }

            if (tempoCounter == 0)
            {
                bool positionBreak = false;
                unsigned int jumpPosition = 0;

                for (unsigned int ch = 0; ch < ChannelCount; ++ch)
                {
                    Channel& channel = channels[ch];

                    if (channel.PackWait > 0)
                    {
                        --channel.PackWait;
                        continue;
                    }

                    if (position >= positionCount)
                    {
                        playing = false;
                        break;
                    }

                    const Position& currentPosition =
                        positions[position * ChannelCount + ch];

                    unsigned int pattern = currentPosition.Pattern;

                    if (pattern >= patternCount ||
                        channel.PackPosition >= patternCount - pattern)
                    {
                        stopped = true;
                        break;
                    }

                    unsigned int word =
                        patterns[pattern + channel.PackPosition];

                    unsigned int command = word >> 8;
                    unsigned int value = word & 0xff;

                    if (word != 0)
                    {
                        if (command == 0x80)
                        {
                            channel.PackWait = value;
                        }
                        else if (command >= 0x80)
                        {
                            switch (command)
                            {
                                case 0xff:
                                {
                                    channel.BaseVolume =
                                        (channel.BaseVolume * (int)value) / 64;

                                    if (channel.BaseVolume > 127)
                                    {
                                        channel.BaseVolume = 127;
                                    }

                                    if (!UpdateChannelVolume(song, channel,
                                        ch, currentTick, mainVolume))
                                    {
                                        stopped = true;
                                    }

                                    break;
                                }

                                case 0xfe:
                                    tempo = value & 0x3f;
                                    break;

                                case 0xfd:
                                    channel.NextVolume = (int)value;
                                    break;

                                case 0xfc:
                                    playing = false;
                                    break;

                                case 0xfb:
                                    channel.KeyCount = 1;
                                    break;

                                case 0xfa:
                                    positionBreak = true;
                                    jumpPosition = position + 1;
                                    break;

                                case 0xf9:
                                    positionBreak = true;
                                    jumpPosition = value;

                                    if (jumpPosition < position)
                                    {
                                        looped = true;
                                    }
                                    break;

                                case 0xf8:
                                case 0xf7:
                                    break;

                                case 0xf6:
                                    channel.GlideTo = (int)value;
                                    break;

                                case 0xf5:
                                    channel.FineTune = SignedByte(value);
                                    break;

                                case 0xf4:
                                    mainVolume = value;

                                    for (unsigned int v = 0; v < ChannelCount; ++v)
                                    {
                                        if (!UpdateChannelVolume(song,
                                            channels[v], v, currentTick,
                                            mainVolume))
                                        {
                                            stopped = true;
                                            break;
                                        }
                                    }
                                    break;

                                case 0xf3:
                                case 0xf2:
                                case 0xf1:
                                case 0xf0:
                                    break;

                                default:
                                    if (command < 0xa0)
                                    {
                                        channel.GlideTo = command & 0x1f;
                                    }
                                    break;
                            }
                        }
                        else
                        {
                            if (!DecodeNote(song, channel, instruments,
                                currentPosition, channelDelay[ch],
                                command, value, ch, currentTick))
                            {
                                stopped = true;
                            }
                        }
                    }

                    ++channel.PackPosition;

                    if (stopped)
                    {
                        break;
                    }
                }

                if (stopped || !playing)
                {
                    break;
                }

                tempoCounter = tempo;
                ++patternRow;

                if (positionBreak || patternRow >= patternLength)
                {
                    patternRow = 0;

                    for (unsigned int ch = 0; ch < ChannelCount; ++ch)
                    {
                        channels[ch].PackPosition = 0;
                        channels[ch].PackWait = 0;
                    }

                    position = positionBreak ?
                        jumpPosition : position + 1;
                }
            }
            else
            {
                --tempoCounter;
            }

            if (!ProcessKeyOffs(song, channels, currentTick))
            {
                stopped = true;
                break;
            }

            ++currentTick;

            if (song.GetMidiEventCount() > MaxEvents)
            {
                stopped = true;
                break;
            }
        }

        if (currentTick >= MaxUpdates)
        {
            stopped = true;
        }

        for (unsigned int ch = 0; ch < ChannelCount; ++ch)
        {
            if (!NoteOff(song, channels[ch], ch, currentTick))
            {
                stopped = true;
            }
        }

        if (stopped)
        {
            song.Clear();
            return Fail("LDS playback exceeded limits or contained invalid pattern data");
        }

        if (song.GetMidiEventCount() == 0)
        {
            song.Clear();
            return Fail("LDS song contains no playable MIDI events");
        }

        song.SetLooping(looped);

        if (!song.FinishTimeline(currentTick))
        {
            song.Clear();
            return Fail("could not finalize LDS timeline");
        }

        return true;
    }
}
