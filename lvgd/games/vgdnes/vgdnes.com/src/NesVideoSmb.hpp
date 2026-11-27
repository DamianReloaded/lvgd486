#pragma once
#include "INesVideo.hpp"

namespace vgdnes
{
class Cpu6502;

class NesVideoSmb : public INesVideo
{
public:
    NesVideoSmb(Cpu6502* cpu);
    ~NesVideoSmb();

    void SetCartridge(Cartridge* cartridge);
    void SetVideoSurface(const VideoSurface& surface);

    void Reset();
    void BeginFrame();
    void Render();

    void Update() override;

    Byte ReadRegister(Word address);
    void WriteRegister(Word address, Byte value);
    void Dma(const Byte* source);

    Byte GetControl() const;

    void SetGameType(GameType type);
    void SetSpriteZeroHit(bool hit);

    void SetVBlank(bool enabled);


    void UpdateNmiOutput();
private:
    
    enum
    {
        SourceWidth = 256,
        SourceHeight = 240,
        TileCount = 512,

        WorldPages = 32,
        WorldWidth = WorldPages * SourceWidth,
        WorldSize = WorldWidth * SourceHeight,

        StatusHeight = 32,
        StatusSize = SourceWidth * StatusHeight
    };

    Cpu6502* m_pCpu;
    Cartridge* m_pCartridge;
    VideoSurface m_Surface;

    Byte* m_pWorldPixels;
    Byte* m_pWorldOpaque;
    Byte m_Control;

    Byte m_StatusPixels[StatusSize];
    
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
    Byte m_BackgroundOpaque[SourceWidth * SourceHeight];

    Byte m_RenderPalette[32];

    GameSpecific m_GameSpecific;

    unsigned int m_WorldPageMap[2];
    bool m_WorldPageMapValid[2];
    unsigned int m_WorldPatternBase;
    bool m_WorldPatternBaseValid;

    
    Byte m_StatusOpaque[StatusSize];

    unsigned short m_WorldTileDirty[4][30 * 32];
    unsigned short m_WorldTileDirtyCount[4];

    unsigned short m_ChrRowDirty[TileCount * 8];
    unsigned short m_ChrRowDirtyCount;

    bool m_WorldTileDirtyFlags[4][30 * 32];
    bool m_ChrRowDirtyFlags[TileCount * 8];

    bool m_NmiOutput;

    bool IsBackgroundOpaque(unsigned int x, unsigned int y, unsigned int cameraX) const;

    void ProcessDirtyTiles();

    void PrepareBackground();
    void UpdateSpriteZeroHit();

    void BuildRenderPalette();
    void DecodeChr();
    void DecodeChrRow(unsigned int tile, unsigned int row);

    Byte ReadMemory(Word address);
    void WriteMemory(Word address, Byte value);

    unsigned int MapNametable(unsigned int table) const;
    unsigned int GetWorldPage(unsigned int physicalTable) const;

    Byte ReadPalette(unsigned int index) const;
    void WritePalette(unsigned int index, Byte value);

    void RenderWorldTile(unsigned int page, unsigned int physicalTable,
                         unsigned int tileX, unsigned int tileY);

    void RenderStatusTile(unsigned int physicalTable,
                          unsigned int tileX, unsigned int tileY);

    void UpdateNametableTile(unsigned int physicalTable,
                             unsigned int offset);

    void UpdateNametableAttribute(unsigned int physicalTable,
                                  unsigned int offset);

    void SynchronizeWorldPages();

    void RenderBackground();
    void RenderSprites();
    void DrawSprite(unsigned int index);
    void DrawPixel(int x, int y, Byte color);

    unsigned int GetCameraX() const;
    void GetCpuMemory(const Byte*& memory) const;
};

}