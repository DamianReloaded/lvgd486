#pragma once

namespace vgd
{
    class MidiSong;

    class LdsFile
    {
    public:
        LdsFile();

        bool Load(const void* data, unsigned int size, MidiSong& song);
        const char* GetError() const;

    private:
        bool Fail(const char* message);

        const char* ErrorText;
    };
}