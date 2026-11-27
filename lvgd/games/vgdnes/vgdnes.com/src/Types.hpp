#pragma once

#include <stdint.h>
#include <stddef.h>

namespace vgdnes
{

typedef uint8_t Byte;
typedef uint16_t Word;
typedef uint32_t DWord;
typedef uint64_t QWord;

static const int CpuFrequencyNTSC = 1789773;
static const int CpuFrequencyPAL = 1662607;

enum Result
{
    ResultOK,
    ResultInvalidArgument,
    ResultInvalidRom,
    ResultUnsupportedMapper,
    ResultOutOfMemory,
    ResultNotInitialized,
    ResultError
};

enum GameType
{
    GameGeneric,
    GameSuperMarioBros
};

enum VideoRegion
{
    RegionNTSC,
    RegionPAL
};

struct Configuration
{
    VideoRegion Region;
    bool EnableAudio;
    bool EnableRendering;

    Configuration()
        : Region(RegionNTSC),
          EnableAudio(true),
          EnableRendering(true)
    {
    }
};

struct GameSpecific
{
    struct SuperMarioBrosState
    {
        Byte ScrollX;
        Byte ScrollY;
        Byte Control;
        bool HasScroll;

        SuperMarioBrosState()
            : ScrollX(0), ScrollY(0), Control(0), HasScroll(false)
        {
        }
    };

    GameType Type;
    SuperMarioBrosState Smb;

    GameSpecific() : Type(GameGeneric) {}

    void Reset()
    {
        Smb = SuperMarioBrosState();
    }
};

}