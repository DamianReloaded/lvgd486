#pragma once

#include "Types.hpp"

namespace vgdnes
{

class Cartridge;

struct VideoSurface
{
    Byte* Pixels;
    int Width;
    int Height;
    int Pitch;
    int VerticalOffset;

    VideoSurface()
        : Pixels(NULL), Width(0), Height(0), Pitch(0), VerticalOffset(0)
    {
    }
};

class INesVideo
{
public:
    virtual ~INesVideo() {}

    virtual void SetCartridge(Cartridge* cartridge) = 0;
    virtual void SetVideoSurface(const VideoSurface& surface) = 0;

    virtual void Reset() = 0;
    virtual void BeginFrame() = 0;
    virtual void Render() = 0;

    virtual void Update() = 0;

    virtual Byte ReadRegister(Word address) = 0;
    virtual void WriteRegister(Word address, Byte value) = 0;
    virtual void Dma(const Byte* source) = 0;

    virtual Byte GetControl() const = 0;

    virtual void SetGameType(GameType type) = 0;
    virtual void SetSpriteZeroHit(bool hit) = 0;

    virtual void SetVBlank(bool enabled) = 0;

};

}