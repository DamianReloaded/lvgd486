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

static const int ScreenWidth = 256;
static const int ScreenHeight = 240;

static const int PaletteSize = 64;
static const int SpriteCount = 64;

static const int RamSize = 2048;
static const int OamSize = 256;

enum VideoRegion
{
    RegionNTSC,
    RegionPAL
};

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

struct FrameBuffer
{
    Byte* Pixels;
    int Width;
    int Height;
    int Pitch;
    int Offset;

    FrameBuffer()
        : Pixels(NULL),
          Width(0),
          Height(0),
          Pitch(0),
          Offset(0)
    {
    }
};

struct Color
{
    Byte R;
    Byte G;
    Byte B;

    Color()
        : R(0), G(0), B(0)
    {
    }

    Color(Byte r, Byte g, Byte b)
        : R(r), G(g), B(b)
    {
    }
};

}
