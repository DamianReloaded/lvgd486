#pragma once

#include "Types.hpp"
#include "Cartridge.hpp"

namespace vgdnes
{

class Ppu
{
public:
    Ppu();

    void Initialize(VideoRegion region);
    void Reset();
    void Shutdown();

    void ConnectCartridge(Cartridge* cartridge);
    void SetFrameBuffer(FrameBuffer* frameBuffer);

    void Clock();

    Byte ReadRegister(Word address);
    void WriteRegister(Word address, Byte data);

    bool IsFrameComplete() const;
    void ClearFrameComplete();

    Byte ReadMemory(Word address);
    void WriteMemory(Word address, Byte data);

    const Byte* GetOam() const;
    Byte* GetOam();

    bool IsInitialized() const;

    unsigned long GetRenderedPixelCount() const;
    void ResetRenderedPixelCount();

    const Byte* GetPalette() const;

    bool ConsumeNmi();

private:
    void IncrementVramAddress();
    void IncrementScrollX();
    void IncrementScrollY();
    void TransferAddressX();
    void TransferAddressY();
    void UpdateNmi();

    void RenderPixel(int x, int y);
    void DrawPixel(int x, int y, Byte color);

    Byte GetBackgroundPixel(int x, int y, Byte& palette);
    Byte GetSpritePixel(int x, int y, Byte& palette, bool& spriteZero, bool& behindBackground);

    void PrepareSprites(int y);
    bool IsRenderingEnabled() const;

    Cartridge* m_pCartridge;
    FrameBuffer* m_pFrameBuffer;
    Byte* m_pScanlineDestination;

    VideoRegion m_Region;

    Byte m_NameTable[4096];
    Byte m_Palette[32];
    Byte m_Oam[OamSize];

    Word m_VramAddress;
    Word m_TemporaryAddress;

    Byte m_FineX;
    Byte m_ReadBuffer;
    Byte m_OamAddress;
    Byte m_OpenBus;

    Byte m_Control;
    Byte m_Mask;
    Byte m_Status;

    bool m_WriteToggle;
    bool m_NmiPending;
    bool m_NmiOutput;
    bool m_FrameComplete;
    bool m_OddFrame;

    int m_Cycle;
    int m_Scanline;

    bool m_IsInitialized;

    Byte m_ScanlineSprites[8];
    int m_ScanlineSpriteCount;
    int m_PreparedScanline;

    // Predecoded sprite pixels for the current scanline.
    Byte m_ScanlineSpritePixels[ScreenWidth];
    Byte m_ScanlineSpritePalettes[ScreenWidth];
    Byte m_ScanlineSpriteFlags[ScreenWidth];

    // Background tile cache.
    Word m_BackgroundCacheAddress;
    Byte m_BackgroundCacheLow;
    Byte m_BackgroundCacheHigh;
    Byte m_BackgroundCachePalette;
    bool m_BackgroundCacheValid;

    unsigned long m_RenderedPixelCount;
};

}