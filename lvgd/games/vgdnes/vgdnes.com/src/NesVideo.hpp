
#pragma once

#include "INesVideo.hpp"

namespace vgdnes
{

class Cartridge;

class NesVideo : public INesVideo
{
public:
    NesVideo();

    void SetCartridge(Cartridge* cartridge) override;
    void SetVideoSurface(const VideoSurface& surface) override;

    void Reset() override;
    void BeginFrame() override;
    void Update() override;
    void Render() override;

    Byte ReadRegister(Word address) override;
    void WriteRegister(Word address, Byte value) override;
    void Dma(const Byte* source) override;

    Byte GetControl() const override;

    void SetGameType(GameType type) override;
    void SetSpriteZeroHit(bool hit) override;

    void SetVBlank(bool enabled);

private:
    enum
    {
        SourceWidth = 256,
        SourceHeight = 240,
        TileCount = 512
    };

    Cartridge* m_pCartridge;
    VideoSurface m_Surface;

    Byte m_Control;
    Byte m_Mask;
    Byte m_Status;
    Byte m_OamAddress;
    Byte m_Oam[256];

    Byte m_Nametable[4096];
    Byte m_Palette[32];

    Word m_VramAddress;
    Word m_TemporaryAddress;
    Byte m_FineX;
    bool m_WriteToggle;
    Byte m_ReadBuffer;
    Byte m_ScrollX;
    Byte m_ScrollY;

    Byte m_ChrPixels[TileCount][64];
    Byte m_ChrOpaque[TileCount][64];

    Byte m_BackgroundOpaque[SourceWidth * SourceHeight];
    Byte m_BackgroundPixels[SourceWidth * SourceHeight];
    Byte m_RenderPalette[32];

    GameSpecific m_GameSpecific;

    void BuildRenderPalette();

    void DecodeChr();
    void DecodeChrRow(unsigned int tile, unsigned int row);

    Byte ReadMemory(Word address);
    void WriteMemory(Word address, Byte value);

    unsigned int MapNametable(unsigned int table) const;

    Byte ReadPalette(unsigned int index) const;
    void WritePalette(unsigned int index, Byte value);

    void PrepareBackground();
    void RenderBackground();
    void UpdateSpriteZeroHit();

    void RenderSprites();
    void DrawSprite(unsigned int index);
};

}
