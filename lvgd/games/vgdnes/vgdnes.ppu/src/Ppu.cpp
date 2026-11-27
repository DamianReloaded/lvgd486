
#include "Ppu.hpp"
#include <string.h>

namespace vgdnes
{

enum
{
    SpritePixelZero = 0x01,
    SpritePixelBehindBackground = 0x02
};

Ppu::Ppu()
    : m_pCartridge(NULL),
      m_pFrameBuffer(NULL),
      m_pScanlineDestination(NULL),
      m_Region(RegionNTSC),
      m_VramAddress(0),
      m_TemporaryAddress(0),
      m_FineX(0),
      m_ReadBuffer(0),
      m_OamAddress(0),
      m_OpenBus(0),
      m_Control(0),
      m_Mask(0),
      m_Status(0),
      m_WriteToggle(false),
      m_NmiPending(false),
      m_NmiOutput(false),
      m_FrameComplete(false),
      m_OddFrame(false),
      m_Cycle(0),
      m_Scanline(261),
      m_IsInitialized(false),
      m_ScanlineSpriteCount(0),
      m_PreparedScanline(-1),
      m_BackgroundCacheAddress(0),
      m_BackgroundCacheLow(0),
      m_BackgroundCacheHigh(0),
      m_BackgroundCachePalette(0),
      m_BackgroundCacheValid(false),
      m_RenderedPixelCount(0)
{
    memset(m_NameTable, 0, sizeof(m_NameTable));
    memset(m_Palette, 0, sizeof(m_Palette));
    memset(m_Oam, 0, sizeof(m_Oam));
    memset(m_ScanlineSprites, 0, sizeof(m_ScanlineSprites));
    memset(m_ScanlineSpritePixels, 0, sizeof(m_ScanlineSpritePixels));
    memset(m_ScanlineSpritePalettes, 0, sizeof(m_ScanlineSpritePalettes));
    memset(m_ScanlineSpriteFlags, 0, sizeof(m_ScanlineSpriteFlags));
}

void Ppu::Initialize(VideoRegion region)
{
    m_Region = region;
    m_IsInitialized = true;
    Reset();
}

void Ppu::Reset()
{
    memset(m_NameTable, 0, sizeof(m_NameTable));
    memset(m_Palette, 0, sizeof(m_Palette));
    memset(m_Oam, 0, sizeof(m_Oam));
    memset(m_ScanlineSprites, 0, sizeof(m_ScanlineSprites));
    memset(m_ScanlineSpritePixels, 0, sizeof(m_ScanlineSpritePixels));
    memset(m_ScanlineSpritePalettes, 0, sizeof(m_ScanlineSpritePalettes));
    memset(m_ScanlineSpriteFlags, 0, sizeof(m_ScanlineSpriteFlags));

    m_VramAddress = 0;
    m_TemporaryAddress = 0;

    m_FineX = 0;
    m_ReadBuffer = 0;
    m_OamAddress = 0;
    m_OpenBus = 0;

    m_Control = 0;
    m_Mask = 0;
    m_Status = 0;

    m_WriteToggle = false;
    m_NmiPending = false;
    m_NmiOutput = false;
    m_FrameComplete = false;
    m_OddFrame = false;

    m_Cycle = 0;
    m_Scanline = (m_Region == RegionPAL) ? 311 : 261;

    m_ScanlineSpriteCount = 0;
    m_PreparedScanline = -1;

    m_BackgroundCacheAddress = 0;
    m_BackgroundCacheLow = 0;
    m_BackgroundCacheHigh = 0;
    m_BackgroundCachePalette = 0;
    m_BackgroundCacheValid = false;

    m_pScanlineDestination = NULL;
    m_RenderedPixelCount = 0;
}

void Ppu::Shutdown()
{
    m_IsInitialized = false;
    m_pCartridge = NULL;
    m_pFrameBuffer = NULL;
    m_pScanlineDestination = NULL;
    m_BackgroundCacheValid = false;
}

void Ppu::ConnectCartridge(Cartridge* cartridge)
{
    m_pCartridge = cartridge;
    m_BackgroundCacheValid = false;
}

void Ppu::SetFrameBuffer(FrameBuffer* frameBuffer)
{
    m_pFrameBuffer = frameBuffer;
    m_pScanlineDestination = NULL;
}

bool Ppu::IsRenderingEnabled() const
{
    return (m_Mask & 0x18) != 0;
}

void Ppu::Clock()
{
    if (!m_IsInitialized)
    {
        return;
    }

    ++m_Cycle;

    const int preRenderScanline = (m_Region == RegionPAL) ? 311 : 261;
    const int scanlineCount = (m_Region == RegionPAL) ? 312 : 262;

    if (m_Scanline >= 0 && m_Scanline < ScreenHeight &&
        m_Cycle >= 1 && m_Cycle <= ScreenWidth)
    {
        RenderPixel(m_Cycle - 1, m_Scanline);

        if (IsRenderingEnabled() &&
            (((m_Cycle - 1 + m_FineX) & 7) == 7))
        {
            IncrementScrollX();
            m_BackgroundCacheValid = false;
        }
    }

    if (m_Scanline == 241 && m_Cycle == 1)
    {
        m_Status |= 0x80;
        UpdateNmi();
    }

    if (m_Scanline == preRenderScanline && m_Cycle == 1)
    {
        m_Status &= 0x1F;
        UpdateNmi();
    }

    if (IsRenderingEnabled() &&
        (m_Scanline < ScreenHeight || m_Scanline == preRenderScanline))
    {
        if (m_Cycle == 256)
        {
            IncrementScrollY();
            m_BackgroundCacheValid = false;
        }

        if (m_Cycle == 257)
        {
            TransferAddressX();
            m_BackgroundCacheValid = false;
        }

        if (m_Scanline == preRenderScanline &&
            m_Cycle >= 280 && m_Cycle <= 304)
        {
            TransferAddressY();
            m_BackgroundCacheValid = false;
        }
    }

    /*
     * NTSC skips the final pre-render dot on odd frames
     * when rendering is enabled.
     */
    if (m_Region != RegionPAL &&
        m_Scanline == preRenderScanline &&
        m_Cycle == 339 &&
        m_OddFrame &&
        IsRenderingEnabled())
    {
        m_Cycle = 0;
        m_Scanline = 0;
        m_FrameComplete = true;
        m_OddFrame = !m_OddFrame;
        m_PreparedScanline = -1;
        m_BackgroundCacheValid = false;
        return;
    }

    if (m_Cycle >= 341)
    {
        m_Cycle = 0;
        ++m_Scanline;

        if (m_Scanline >= scanlineCount)
        {
            m_Scanline = 0;
            m_FrameComplete = true;
            m_OddFrame = !m_OddFrame;
            m_PreparedScanline = -1;
            m_BackgroundCacheValid = false;
        }
    }
}

void Ppu::RenderPixel(int x, int y)
{
    if (m_pFrameBuffer == NULL || m_pFrameBuffer->Pixels == NULL)
    {
        return;
    }

    /*
     * Resolve the framebuffer row once, rather than repeating
     * the coordinate, pitch and clipping calculations per pixel.
     */
    if (x == 0)
    {
        m_pScanlineDestination = NULL;

        int destinationY = y - m_pFrameBuffer->Offset;
        int destinationX = (m_pFrameBuffer->Width - ScreenWidth) / 2;
        int pitch = m_pFrameBuffer->Pitch > 0
            ? m_pFrameBuffer->Pitch
            : m_pFrameBuffer->Width;

        if ((unsigned int)destinationY < (unsigned int)m_pFrameBuffer->Height &&
            destinationX >= 0 &&
            destinationX + ScreenWidth <= m_pFrameBuffer->Width)
        {
            m_pScanlineDestination =
                m_pFrameBuffer->Pixels + destinationY * pitch + destinationX;
        }
    }

    if (x == 0 && m_PreparedScanline != y)
    {
        PrepareSprites(y);
    }

    bool showBackground = (m_Mask & 0x08) != 0;
    bool showSprites = (m_Mask & 0x10) != 0;

    if (x < 8)
    {
        if ((m_Mask & 0x02) == 0)
        {
            showBackground = false;
        }

        if ((m_Mask & 0x04) == 0)
        {
            showSprites = false;
        }
    }

    Byte backgroundPalette = 0;
    Byte spritePalette = 0;

    Byte backgroundPixel = showBackground
        ? GetBackgroundPixel(x, y, backgroundPalette)
        : 0;

    bool spriteZero = false;
    bool behindBackground = false;

    Byte spritePixel = showSprites
        ? GetSpritePixel(x, y, spritePalette, spriteZero, behindBackground)
        : 0;

    /*
     * Sprite zero hit is independent of sprite priority.
     */
    if (spriteZero &&
        showBackground &&
        showSprites &&
        backgroundPixel != 0 &&
        spritePixel != 0 &&
        x < 255)
    {
        m_Status |= 0x40;
    }

    /*
     * These are already normalized palette indices.
     * Nontransparent pixels never use the mirrored universal
     * background entries, so ReadMemory() is unnecessary here.
     */
    Byte color;

    if (spritePixel != 0 && (!behindBackground || backgroundPixel == 0))
    {
        color = m_Palette[0x10 + (spritePalette << 2) + spritePixel];
    }
    else if (backgroundPixel != 0)
    {
        color = m_Palette[(backgroundPalette << 2) + backgroundPixel];
    }
    else
    {
        color = m_Palette[0];
    }

    if (m_Mask & 0x01)
    {
        color &= 0x30;
    }

    if (m_pScanlineDestination != NULL)
    {
        m_pScanlineDestination[x] = color;
        ++m_RenderedPixelCount;
    }
    else
    {
        /*
         * Preserve clipping behavior for framebuffers that cannot
         * accommodate a complete centered NES scanline.
         */
        DrawPixel(x, y, color);
    }
}

void Ppu::DrawPixel(int x, int y, Byte color)
{
    if (m_pFrameBuffer == NULL || m_pFrameBuffer->Pixels == NULL)
    {
        return;
    }

    if ((unsigned int)x >= ScreenWidth ||
        (unsigned int)y >= ScreenHeight)
    {
        return;
    }

    int destinationY = y - m_pFrameBuffer->Offset;

    if ((unsigned int)destinationY >= (unsigned int)m_pFrameBuffer->Height)
    {
        return;
    }

    int destinationX = x + (m_pFrameBuffer->Width - ScreenWidth) / 2;

    if ((unsigned int)destinationX >= (unsigned int)m_pFrameBuffer->Width)
    {
        return;
    }

    int pitch = m_pFrameBuffer->Pitch > 0
        ? m_pFrameBuffer->Pitch
        : m_pFrameBuffer->Width;

    m_pFrameBuffer->Pixels[destinationY * pitch + destinationX] = color;
    ++m_RenderedPixelCount;
}

Byte Ppu::GetBackgroundPixel(int x, int y, Byte& palette)
{
    palette = 0;

    if ((m_Mask & 0x08) == 0)
    {
        return 0;
    }

    Word cacheAddress = (Word)(m_VramAddress & 0x7FFF);
    cacheAddress |= (Word)((m_Control & 0x10) ? 0x8000 : 0);

    if (!m_BackgroundCacheValid ||
        m_BackgroundCacheAddress != cacheAddress)
    {
        Word v = m_VramAddress;

        int coarseX = v & 0x001F;
        int coarseY = (v >> 5) & 0x001F;
        int fineY = (v >> 12) & 7;

        Word nameTableAddress = (Word)(0x2000 | (v & 0x0FFF));
        Byte tile = ReadMemory(nameTableAddress);

        Word patternAddress = (Word)(
            ((m_Control & 0x10) ? 0x1000 : 0x0000) +
            tile * 16 +
            fineY
        );

        m_BackgroundCacheLow = ReadMemory(patternAddress);
        m_BackgroundCacheHigh = ReadMemory((Word)(patternAddress + 8));

        Word attributeAddress = (Word)(
            0x23C0 |
            (v & 0x0C00) |
            ((coarseY >> 2) << 3) |
            (coarseX >> 2)
        );

        Byte attribute = ReadMemory(attributeAddress);
        int shift = ((coarseY & 2) << 1) | (coarseX & 2);

        m_BackgroundCachePalette = (Byte)((attribute >> shift) & 3);
        m_BackgroundCacheAddress = cacheAddress;
        m_BackgroundCacheValid = true;
    }

    int bit = 7 - ((x + m_FineX) & 7);

    Byte pixel = (Byte)(
        ((m_BackgroundCacheLow >> bit) & 1) |
        (((m_BackgroundCacheHigh >> bit) & 1) << 1)
    );

    if (pixel == 0)
    {
        return 0;
    }

    palette = m_BackgroundCachePalette;
    return pixel;
}

Byte Ppu::GetSpritePixel(
    int x,
    int y,
    Byte& palette,
    bool& spriteZero,
    bool& behindBackground)
{
    palette = 0;
    spriteZero = false;
    behindBackground = false;

    if ((unsigned int)x >= ScreenWidth || m_ScanlineSpriteCount == 0)
    {
        return 0;
    }

    Byte pixel = m_ScanlineSpritePixels[x];

    if (pixel == 0)
    {
        return 0;
    }

    Byte flags = m_ScanlineSpriteFlags[x];

    palette = m_ScanlineSpritePalettes[x];
    spriteZero = (flags & SpritePixelZero) != 0;
    behindBackground = (flags & SpritePixelBehindBackground) != 0;

    return pixel;
}

void Ppu::PrepareSprites(int y)
{
    m_ScanlineSpriteCount = 0;
    m_PreparedScanline = y;

    memset(m_ScanlineSpritePixels, 0, sizeof(m_ScanlineSpritePixels));
    memset(m_ScanlineSpritePalettes, 0, sizeof(m_ScanlineSpritePalettes));
    memset(m_ScanlineSpriteFlags, 0, sizeof(m_ScanlineSpriteFlags));

    int spriteHeight = (m_Control & 0x20) ? 16 : 8;

    /*
     * Select the first eight sprites intersecting this scanline.
     * Sprite evaluation order is OAM order.
     */
    for (int i = 0; i < SpriteCount; ++i)
    {
        int spriteY = ((int)m_Oam[i * 4] + 1) & 0xFF;
        int row = y - spriteY;

        if (row >= 0 && row < spriteHeight)
        {
            if (m_ScanlineSpriteCount < 8)
            {
                m_ScanlineSprites[m_ScanlineSpriteCount++] = (Byte)i;
            }
            else
            {
                m_Status |= 0x20;
                break;
            }
        }
    }

    if (m_ScanlineSpriteCount == 0)
    {
        return;
    }

    /*
     * Decode each selected sprite once. Earlier OAM entries
     * take priority because an occupied pixel is never replaced.
     */
    for (int i = 0; i < m_ScanlineSpriteCount; ++i)
    {
        int spriteIndex = m_ScanlineSprites[i];
        int offset = spriteIndex * 4;

        int spriteY = ((int)m_Oam[offset] + 1) & 0xFF;
        int row = y - spriteY;

        Byte tile = m_Oam[offset + 1];
        Byte attributes = m_Oam[offset + 2];
        int spriteX = m_Oam[offset + 3];

        if (attributes & 0x80)
        {
            row = spriteHeight - 1 - row;
        }

        Word patternAddress;

        if (spriteHeight == 16)
        {
            Word table = (tile & 1) ? 0x1000 : 0x0000;
            tile &= 0xFE;

            if (row >= 8)
            {
                ++tile;
                row -= 8;
            }

            patternAddress = (Word)(table + tile * 16 + row);
        }
        else
        {
            Word table = (m_Control & 0x08) ? 0x1000 : 0x0000;
            patternAddress = (Word)(table + tile * 16 + row);
        }

        Byte planeLow = ReadMemory(patternAddress);
        Byte planeHigh = ReadMemory((Word)(patternAddress + 8));

        Byte spritePalette = attributes & 3;
        Byte spriteFlags = 0;

        if (spriteIndex == 0)
        {
            spriteFlags |= SpritePixelZero;
        }

        if (attributes & 0x20)
        {
            spriteFlags |= SpritePixelBehindBackground;
        }

        for (int column = 0; column < 8; ++column)
        {
            int destinationX = spriteX + column;

            if ((unsigned int)destinationX >= ScreenWidth)
            {
                continue;
            }

            if (m_ScanlineSpritePixels[destinationX] != 0)
            {
                continue;
            }

            int sourceColumn = (attributes & 0x40)
                ? 7 - column
                : column;

            int bit = 7 - sourceColumn;

            Byte pixel = (Byte)(
                ((planeLow >> bit) & 1) |
                (((planeHigh >> bit) & 1) << 1)
            );

            if (pixel == 0)
            {
                continue;
            }

            m_ScanlineSpritePixels[destinationX] = pixel;
            m_ScanlineSpritePalettes[destinationX] = spritePalette;
            m_ScanlineSpriteFlags[destinationX] = spriteFlags;
        }
    }
}

Byte Ppu::ReadRegister(Word address)
{
    Byte value = m_OpenBus;

    switch (address & 7)
    {
        case 2:
        {
            value = (Byte)((m_Status & 0xE0) | (m_OpenBus & 0x1F));

            if (m_Scanline == 241 &&
                (m_Cycle == 0 || m_Cycle == 1))
            {
                m_Status &= 0x7F;
                m_NmiPending = false;
            }
            else
            {
                m_Status &= 0x7F;
            }

            m_WriteToggle = false;
            UpdateNmi();
            break;
        }

        case 4:
            value = m_Oam[m_OamAddress];
            break;

        case 7:
        {
            Word addressValue = m_VramAddress & 0x3FFF;

            if (addressValue < 0x3F00)
            {
                value = m_ReadBuffer;
                m_ReadBuffer = ReadMemory(addressValue);
            }
            else
            {
                value = (Byte)(
                    (m_OpenBus & 0xC0) |
                    (ReadMemory(addressValue) & 0x3F)
                );

                m_ReadBuffer = ReadMemory(
                    (Word)((addressValue - 0x1000) & 0x3FFF)
                );
            }

            IncrementVramAddress();
            m_BackgroundCacheValid = false;
            break;
        }

        default:
            break;
    }

    m_OpenBus = value;
    return value;
}

void Ppu::WriteRegister(Word address, Byte data)
{
    m_OpenBus = data;

    switch (address & 7)
    {
        case 0:
            m_Control = data;

            m_TemporaryAddress = (Word)(
                (m_TemporaryAddress & 0xF3FF) |
                ((data & 3) << 10)
            );

            m_BackgroundCacheValid = false;
            UpdateNmi();
            break;

        case 1:
            m_Mask = data;
            break;

        case 3:
            m_OamAddress = data;
            break;

        case 4:
            m_Oam[m_OamAddress++] = data;
            m_PreparedScanline = -1;
            break;

        case 5:
            if (!m_WriteToggle)
            {
                m_FineX = data & 7;

                m_TemporaryAddress = (Word)(
                    (m_TemporaryAddress & 0xFFE0) |
                    (data >> 3)
                );

                m_BackgroundCacheValid = false;
            }
            else
            {
                m_TemporaryAddress = (Word)(
                    (m_TemporaryAddress & 0x8FFF) |
                    ((data & 7) << 12)
                );

                m_TemporaryAddress = (Word)(
                    (m_TemporaryAddress & 0xFC1F) |
                    ((data & 0xF8) << 2)
                );
            }

            m_WriteToggle = !m_WriteToggle;
            break;

        case 6:
            if (!m_WriteToggle)
            {
                m_TemporaryAddress = (Word)(
                    (m_TemporaryAddress & 0x00FF) |
                    ((data & 0x3F) << 8)
                );
            }
            else
            {
                m_TemporaryAddress = (Word)(
                    (m_TemporaryAddress & 0xFF00) |
                    data
                );

                m_VramAddress = m_TemporaryAddress;
                m_BackgroundCacheValid = false;
            }

            m_WriteToggle = !m_WriteToggle;
            break;

        case 7:
            WriteMemory(m_VramAddress, data);
            IncrementVramAddress();
            m_BackgroundCacheValid = false;
            break;
    }
}

void Ppu::IncrementVramAddress()
{
    m_VramAddress = (Word)(
        (m_VramAddress + ((m_Control & 0x04) ? 32 : 1)) & 0x7FFF
    );
}

void Ppu::IncrementScrollX()
{
    if ((m_VramAddress & 0x001F) == 31)
    {
        m_VramAddress &= (Word)~0x001F;
        m_VramAddress ^= 0x0400;
    }
    else
    {
        ++m_VramAddress;
    }
}

void Ppu::IncrementScrollY()
{
    if ((m_VramAddress & 0x7000) != 0x7000)
    {
        m_VramAddress += 0x1000;
    }
    else
    {
        m_VramAddress &= (Word)~0x7000;

        int coarseY = (m_VramAddress & 0x03E0) >> 5;

        if (coarseY == 29)
        {
            coarseY = 0;
            m_VramAddress ^= 0x0800;
        }
        else if (coarseY == 31)
        {
            coarseY = 0;
        }
        else
        {
            ++coarseY;
        }

        m_VramAddress = (Word)(
            (m_VramAddress & (Word)~0x03E0) |
            (coarseY << 5)
        );
    }
}

void Ppu::TransferAddressX()
{
    m_VramAddress = (Word)(
        (m_VramAddress & 0xFBE0) |
        (m_TemporaryAddress & 0x041F)
    );
}

void Ppu::TransferAddressY()
{
    m_VramAddress = (Word)(
        (m_VramAddress & 0x841F) |
        (m_TemporaryAddress & 0x7BE0)
    );
}

void Ppu::UpdateNmi()
{
    bool nmiOutput =
        ((m_Control & 0x80) != 0) &&
        ((m_Status & 0x80) != 0);

    if (nmiOutput && !m_NmiOutput)
    {
        m_NmiPending = true;
    }

    m_NmiOutput = nmiOutput;
}

Byte Ppu::ReadMemory(Word address)
{
    address &= 0x3FFF;

    if (address < 0x2000)
    {
        Byte value = 0;

        if (m_pCartridge != NULL)
        {
            m_pCartridge->PpuRead(address, value);
        }

        return value;
    }

    if (address < 0x3F00)
    {
        address &= 0x0FFF;

        if (m_pCartridge != NULL)
        {
            Mirroring mirroring = m_pCartridge->GetMirroring();

            if (mirroring == MirroringVertical)
            {
                address &= 0x07FF;
            }
            else if (mirroring == MirroringHorizontal)
            {
                address = (Word)(
                    (address & 0x03FF) |
                    ((address & 0x0800) >> 1)
                );
            }
        }

        return m_NameTable[address];
    }

    address &= 0x001F;

    if ((address & 0x13) == 0x10)
    {
        address &= 0x0F;
    }

    return m_Palette[address] & 0x3F;
}

void Ppu::WriteMemory(Word address, Byte data)
{
    address &= 0x3FFF;

    if (address < 0x2000)
    {
        if (m_pCartridge != NULL)
        {
            m_pCartridge->PpuWrite(address, data);
        }

        m_BackgroundCacheValid = false;
        return;
    }

    if (address < 0x3F00)
    {
        address &= 0x0FFF;

        if (m_pCartridge != NULL)
        {
            Mirroring mirroring = m_pCartridge->GetMirroring();

            if (mirroring == MirroringVertical)
            {
                address &= 0x07FF;
            }
            else if (mirroring == MirroringHorizontal)
            {
                address = (Word)(
                    (address & 0x03FF) |
                    ((address & 0x0800) >> 1)
                );
            }
        }

        m_NameTable[address] = data;
        m_BackgroundCacheValid = false;
        return;
    }

    address &= 0x001F;

    if ((address & 0x13) == 0x10)
    {
        address &= 0x0F;
    }

    m_Palette[address] = data & 0x3F;
}

bool Ppu::IsFrameComplete() const
{
    return m_FrameComplete;
}

void Ppu::ClearFrameComplete()
{
    m_FrameComplete = false;
}

const Byte* Ppu::GetOam() const
{
    return m_Oam;
}

Byte* Ppu::GetOam()
{
    return m_Oam;
}

bool Ppu::IsInitialized() const
{
    return m_IsInitialized;
}

unsigned long Ppu::GetRenderedPixelCount() const
{
    return m_RenderedPixelCount;
}

void Ppu::ResetRenderedPixelCount()
{
    m_RenderedPixelCount = 0;
}

const Byte* Ppu::GetPalette() const
{
    return m_Palette;
}

bool Ppu::ConsumeNmi()
{
    bool pending = m_NmiPending;
    m_NmiPending = false;
    return pending;
}

}
