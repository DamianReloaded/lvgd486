
#include "NesVideo.hpp"
#include "Cartridge.hpp"

#include <string.h>

namespace vgdnes
{

NesVideo::NesVideo()
    : m_pCartridge(NULL),
      m_Control(0),
      m_Mask(0),
      m_Status(0),
      m_OamAddress(0),
      m_VramAddress(0),
      m_TemporaryAddress(0),
      m_FineX(0),
      m_WriteToggle(false),
      m_ReadBuffer(0),
      m_ScrollX(0),
      m_ScrollY(0)
{
    memset(m_Oam, 0, sizeof(m_Oam));
    memset(m_Nametable, 0, sizeof(m_Nametable));
    memset(m_Palette, 0, sizeof(m_Palette));
    memset(m_ChrPixels, 0, sizeof(m_ChrPixels));
    memset(m_ChrOpaque, 0, sizeof(m_ChrOpaque));
    memset(m_BackgroundOpaque, 0, sizeof(m_BackgroundOpaque));
    memset(m_BackgroundPixels, 0, sizeof(m_BackgroundPixels));
    memset(m_RenderPalette, 0, sizeof(m_RenderPalette));
}

void NesVideo::SetGameType(GameType type)
{
    m_GameSpecific.Type = type;
    m_GameSpecific.Reset();
}

void NesVideo::SetCartridge(Cartridge* cartridge)
{
    m_pCartridge = cartridge;
    DecodeChr();
    SetGameType(cartridge != NULL ? cartridge->GetGameType() : GameGeneric);
}

void NesVideo::SetVideoSurface(const VideoSurface& surface)
{
    m_Surface = surface;
}

void NesVideo::Reset()
{
    m_Control = 0;
    m_Mask = 0;
    m_Status = 0;
    m_OamAddress = 0;
    m_VramAddress = 0;
    m_TemporaryAddress = 0;
    m_FineX = 0;
    m_WriteToggle = false;
    m_ReadBuffer = 0;
    m_ScrollX = 0;
    m_ScrollY = 0;

    memset(m_Oam, 0, sizeof(m_Oam));
    memset(m_Nametable, 0, sizeof(m_Nametable));
    memset(m_Palette, 0, sizeof(m_Palette));
    memset(m_ChrOpaque, 0, sizeof(m_ChrOpaque));
    memset(m_BackgroundOpaque, 0, sizeof(m_BackgroundOpaque));
    memset(m_BackgroundPixels, 0, sizeof(m_BackgroundPixels));
    memset(m_RenderPalette, 0, sizeof(m_RenderPalette));

    m_GameSpecific.Reset();

    DecodeChr();
}

void NesVideo::BeginFrame()
{
    m_Status |= 0x80;
}

Byte NesVideo::GetControl() const
{
    return m_Control;
}

Byte NesVideo::ReadRegister(Word address)
{
    address = (Word)(0x2000 | ((address - 0x2000) & 7));

    switch(address)
    {
        case 0x2002:
        {
            Byte value = m_Status;
            m_Status &= (Byte)~0xC0;
            m_WriteToggle = false;
            return value;
        }

        case 0x2004:
            return m_Oam[m_OamAddress];

        case 0x2007:
        {
            Byte value;
            Word currentAddress = (Word)(m_VramAddress & 0x3FFF);

            if(currentAddress >= 0x3F00)
            {
                value = ReadMemory(currentAddress);
                m_ReadBuffer = ReadMemory((Word)(currentAddress - 0x1000));
            }
            else
            {
                value = m_ReadBuffer;
                m_ReadBuffer = ReadMemory(currentAddress);
            }

            m_VramAddress = (Word)(m_VramAddress + ((m_Control & 0x04) ? 32 : 1));
            return value;
        }

        default:
            return 0;
    }
}

void NesVideo::WriteRegister(Word address, Byte value)
{
    address = (Word)(0x2000 | ((address - 0x2000) & 7));

    switch(address)
    {
        case 0x2000:
            m_Control = value;
            m_TemporaryAddress = (Word)((m_TemporaryAddress & 0xF3FF) |
                ((Word)(value & 0x03) << 10));
            break;

        case 0x2001:
            m_Mask = value;
            break;

        case 0x2003:
            m_OamAddress = value;
            break;

        case 0x2004:
            m_Oam[m_OamAddress++] = value;
            break;

        case 0x2005:
            if(!m_WriteToggle)
            {
                m_ScrollX = value;
                m_FineX = (Byte)(value & 0x07);

                if(m_GameSpecific.Type == GameSuperMarioBros)
                {
                    GameSpecific::SuperMarioBrosState& smb = m_GameSpecific.Smb;

                    if(value != 0 || !smb.HasScroll)
                    {
                        smb.ScrollX = value;
                        smb.Control = m_Control;
                        smb.HasScroll = true;
                    }
                }
            }
            else
            {
                m_ScrollY = value;

                if(m_GameSpecific.Type == GameSuperMarioBros &&
                   m_GameSpecific.Smb.HasScroll)
                {
                    m_GameSpecific.Smb.ScrollY = value;
                }
            }

            m_WriteToggle = !m_WriteToggle;
            break;

        case 0x2006:
            if(!m_WriteToggle)
            {
                m_TemporaryAddress = (Word)((m_TemporaryAddress & 0x00FF) |
                    ((Word)(value & 0x3F) << 8));
            }
            else
            {
                m_TemporaryAddress = (Word)((m_TemporaryAddress & 0x7F00) | value);
                m_VramAddress = m_TemporaryAddress;
            }

            m_WriteToggle = !m_WriteToggle;
            break;

        case 0x2007:
            WriteMemory((Word)(m_VramAddress & 0x3FFF), value);
            m_VramAddress = (Word)(m_VramAddress + ((m_Control & 0x04) ? 32 : 1));
            break;

        default:
            break;
    }
}

void NesVideo::Dma(const Byte* source)
{
    if(!source)
        return;

    for(unsigned int i = 0; i < 256; ++i)
        m_Oam[(Byte)(m_OamAddress + i)] = source[i];
}

unsigned int NesVideo::MapNametable(unsigned int table) const
{
    if(!m_pCartridge)
        return table & 1;

    switch(m_pCartridge->GetMirroring())
    {
        case MirroringVertical:
            return table & 1;

        case MirroringHorizontal:
            return (table >> 1) & 1;

        case MirroringFourScreen:
            return table & 3;

        default:
            return table & 1;
    }
}

Byte NesVideo::ReadPalette(unsigned int index) const
{
    index &= 0x1F;

    if(index == 0x10 || index == 0x14 || index == 0x18 || index == 0x1C)
        index -= 0x10;

    return (Byte)(m_Palette[index] & 0x3F);
}

void NesVideo::WritePalette(unsigned int index, Byte value)
{
    index &= 0x1F;

    if(index == 0x10 || index == 0x14 || index == 0x18 || index == 0x1C)
        index -= 0x10;

    m_Palette[index] = (Byte)(value & 0x3F);
}

Byte NesVideo::ReadMemory(Word address)
{
    address &= 0x3FFF;

    if(address < 0x2000)
    {
        Byte value = 0;

        if(m_pCartridge)
            m_pCartridge->PpuRead(address, value);

        return value;
    }

    if(address < 0x3F00)
    {
        unsigned int relative = (unsigned int)(address - 0x2000) & 0x0FFF;
        unsigned int table = relative >> 10;
        unsigned int offset = relative & 0x03FF;
        unsigned int physicalTable = MapNametable(table);

        return m_Nametable[physicalTable * 0x400 + offset];
    }

    return ReadPalette((unsigned int)(address - 0x3F00));
}

void NesVideo::WriteMemory(Word address, Byte value)
{
    address &= 0x3FFF;

    if(address < 0x2000)
    {
        if(m_pCartridge && m_pCartridge->PpuWrite(address, value))
        {
            unsigned int tile = address >> 4;
            unsigned int row = address & 7;

            if(tile < TileCount)
                DecodeChrRow(tile, row);
        }

        return;
    }

    if(address < 0x3F00)
    {
        unsigned int relative = (unsigned int)(address - 0x2000) & 0x0FFF;
        unsigned int table = relative >> 10;
        unsigned int offset = relative & 0x03FF;
        unsigned int physicalTable = MapNametable(table);

        m_Nametable[physicalTable * 0x400 + offset] = value;
        return;
    }

    WritePalette((unsigned int)(address - 0x3F00), value);
}

void NesVideo::DecodeChr()
{
    memset(m_ChrPixels, 0, sizeof(m_ChrPixels));
    memset(m_ChrOpaque, 0, sizeof(m_ChrOpaque));

    if(!m_pCartridge)
        return;

    for(unsigned int tile = 0; tile < TileCount; ++tile)
    {
        for(unsigned int row = 0; row < 8; ++row)
        {
            unsigned int address = tile * 16 + row;
            Byte low = 0;
            Byte high = 0;

            m_pCartridge->PpuRead((Word)address, low);
            m_pCartridge->PpuRead((Word)(address + 8), high);

            for(unsigned int column = 0; column < 8; ++column)
            {
                unsigned int bit = 7 - column;
                Byte pixel = (Byte)(((low >> bit) & 1) | (((high >> bit) & 1) << 1));

                m_ChrPixels[tile][row * 8 + column] = pixel;
                m_ChrOpaque[tile][row * 8 + column] = pixel != 0;
            }
        }
    }
}

void NesVideo::DecodeChrRow(unsigned int tile, unsigned int row)
{
    if(tile >= TileCount || row >= 8 || !m_pCartridge)
        return;

    Byte low = 0;
    Byte high = 0;
    unsigned int address = tile * 16 + row;

    m_pCartridge->PpuRead((Word)address, low);
    m_pCartridge->PpuRead((Word)(address + 8), high);

    for(unsigned int column = 0; column < 8; ++column)
    {
        unsigned int bit = 7 - column;
        Byte pixel = (Byte)(((low >> bit) & 1) | (((high >> bit) & 1) << 1));

        m_ChrPixels[tile][row * 8 + column] = pixel;
        m_ChrOpaque[tile][row * 8 + column] = pixel != 0;
    }
}

void NesVideo::BuildRenderPalette()
{
    const bool grayscale = (m_Mask & 0x01) != 0;

    for(unsigned int i = 0; i < 32; ++i)
    {
        Byte color = (Byte)(m_Palette[i] & 0x3F);

        if(grayscale)
            color &= 0x30;

        m_RenderPalette[i] = color;
    }
}

void NesVideo::PrepareBackground()
{
    const bool enabled = (m_Mask & 0x08) != 0;
    const bool leftEnabled = (m_Mask & 0x02) != 0;

    const bool smbMode =
        m_GameSpecific.Type == GameSuperMarioBros &&
        m_GameSpecific.Smb.HasScroll;

    const unsigned int patternBase = (m_Control & 0x10) ? 256 : 0;
    const unsigned int defaultBaseTable = m_Control & 3;

    unsigned int physicalTables[4];

    for(unsigned int i = 0; i < 4; ++i)
        physicalTables[i] = MapNametable(i);

    const Byte universalColor = m_RenderPalette[0];

    for(int y = 0; y < SourceHeight; ++y)
    {
        Byte* opaque = m_BackgroundOpaque + y * SourceWidth;
        Byte* pixels = m_BackgroundPixels + y * SourceWidth;

        const bool statusBar = smbMode && y < 32;

        const unsigned int scrollX = smbMode
            ? (statusBar ? 0 : m_GameSpecific.Smb.ScrollX)
            : m_ScrollX;

        const unsigned int scrollY = smbMode
            ? (statusBar ? 0 : m_GameSpecific.Smb.ScrollY)
            : m_ScrollY;

        const unsigned int baseTable = smbMode
            ? (statusBar ? 0 : (m_GameSpecific.Smb.Control & 3))
            : defaultBaseTable;

        const unsigned int worldY = (unsigned int)y + scrollY;
        const unsigned int tableY = (baseTable >> 1) + worldY / 240;
        const unsigned int localY = worldY % 240;
        const unsigned int tileY = localY >> 3;
        const unsigned int tileRow = localY & 7;

        const unsigned int tileRowOffset = tileY * 32;
        const unsigned int attributeRowOffset = 0x3C0 + (tileY >> 2) * 8;
        const unsigned int patternRowOffset = tileRow * 8;

        int x = 0;

        while(x < SourceWidth)
        {
            const unsigned int worldX = (unsigned int)x + scrollX;
            const unsigned int tableX = (baseTable & 1) + worldX / 256;
            const unsigned int localX = worldX & 255;
            const unsigned int tileX = localX >> 3;
            const unsigned int column = localX & 7;

            const unsigned int table =
                ((tableY & 1) << 1) | (tableX & 1);

            const unsigned int nametableOffset =
                physicalTables[table] * 0x400;

            const Byte tile =
                m_Nametable[nametableOffset + tileRowOffset + tileX];

            const Byte attribute =
                m_Nametable[nametableOffset + attributeRowOffset + (tileX >> 2)];

            const unsigned int shift =
                ((tileY & 2) << 1) | (tileX & 2);

            const unsigned int paletteOffset =
                ((attribute >> shift) & 3) << 2;

            const unsigned int patternTile = patternBase + tile;
            const unsigned int patternOffset = patternRowOffset + column;

            const Byte* chrPixels =
                m_ChrPixels[patternTile] + patternOffset;

            const Byte* chrOpaque =
                m_ChrOpaque[patternTile] + patternOffset;

            unsigned int count = 8 - column;

            if(count > (unsigned int)(SourceWidth - x))
                count = (unsigned int)(SourceWidth - x);

            const unsigned int pixelX = (unsigned int)x;
            const unsigned int visibleStart =
                leftEnabled || pixelX >= 8 ? 0 : 8 - pixelX;

            if(!enabled)
            {
                memset(opaque + x, 0, count);
                memset(pixels + x, universalColor, count);
            }
            else
            {
                if(visibleStart >= count)
                {
                    memset(opaque + x, 0, count);
                    memset(pixels + x, universalColor, count);
                }
                else
                {
                    if(visibleStart)
                    {
                        memset(opaque + x, 0, visibleStart);
                        memset(pixels + x, universalColor, visibleStart);
                    }

                    memcpy(opaque + x + visibleStart,
                           chrOpaque + visibleStart,
                           count - visibleStart);

                    for(unsigned int i = visibleStart; i < count; ++i)
                    {
                        const Byte pixel = chrPixels[i];

                        pixels[x + i] = pixel
                            ? m_RenderPalette[paletteOffset + pixel]
                            : universalColor;
                    }
                }
            }

            x += (int)count;
        }
    }
}

void NesVideo::UpdateSpriteZeroHit()
{
    if(!(m_Mask & 0x10))
        return;

    const int spriteY = (int)m_Oam[0] + 1;
    const Byte tile = m_Oam[1];
    const Byte attributes = m_Oam[2];
    const int spriteX = m_Oam[3];

    const bool flipHorizontal = (attributes & 0x40) != 0;
    const bool flipVertical = (attributes & 0x80) != 0;

    const unsigned int height = (m_Control & 0x20) ? 16 : 8;

    for(unsigned int row = 0; row < height; ++row)
    {
        const int y = spriteY + (int)row;

        if(y < 0 || y >= SourceHeight)
            continue;

        const unsigned int sourceY =
            flipVertical ? height - 1 - row : row;

        unsigned int patternTile;
        unsigned int patternRow;

        if(height == 16)
        {
            patternTile =
                ((tile & 1) << 8) + (tile & 0xFE) + (sourceY >> 3);

            patternRow = sourceY & 7;
        }
        else
        {
            patternTile = ((m_Control & 0x08) ? 256 : 0) + tile;
            patternRow = sourceY;
        }

        const Byte* pixels =
            m_ChrPixels[patternTile] + (patternRow << 3);

        const Byte* opaque =
            m_BackgroundOpaque + y * SourceWidth;

        for(int column = 0; column < 8; ++column)
        {
            const int x = spriteX + column;

            if(x < 0 || x >= 255 || x >= SourceWidth)
                continue;

            const unsigned int sourceX = flipHorizontal
                ? (unsigned int)(7 - column)
                : (unsigned int)column;

            if(pixels[sourceX] != 0 && opaque[x])
            {
                m_Status |= 0x40;
                return;
            }
        }
    }
}

void NesVideo::RenderBackground()
{
    if(!m_Surface.Pixels || m_Surface.Width <= 0 ||
       m_Surface.Height <= 0 || m_Surface.Pitch <= 0)
        return;

    const int destinationOffsetX = (m_Surface.Width - SourceWidth) / 2;

    int firstX = destinationOffsetX < 0 ? -destinationOffsetX : 0;
    int lastX = m_Surface.Width - destinationOffsetX;

    if(firstX < 0)
        firstX = 0;

    if(lastX > SourceWidth)
        lastX = SourceWidth;

    if(firstX >= lastX)
        return;

    for(int y = 0; y < SourceHeight; ++y)
    {
        const int destinationY = y - m_Surface.VerticalOffset;

        if((unsigned int)destinationY >= (unsigned int)m_Surface.Height)
            continue;

        const Byte* source = m_BackgroundPixels + y * SourceWidth;

        Byte* destination = m_Surface.Pixels +
            destinationY * m_Surface.Pitch +
            destinationOffsetX + firstX;

        memcpy(destination, source + firstX, (size_t)(lastX - firstX));
    }
}

void NesVideo::DrawSprite(unsigned int index)
{
    const unsigned int offset = index << 2;
    const int spriteY = (int)m_Oam[offset] + 1;
    const Byte tile = m_Oam[offset + 1];
    const Byte attributes = m_Oam[offset + 2];
    const int spriteX = m_Oam[offset + 3];

    const bool behindBackground = (attributes & 0x20) != 0;
    const bool flipHorizontal = (attributes & 0x40) != 0;
    const bool flipVertical = (attributes & 0x80) != 0;

    const unsigned int height = (m_Control & 0x20) ? 16 : 8;
    const Byte* palette = m_RenderPalette + 0x10 + ((attributes & 3) << 2);

    const int destinationOffsetX = (m_Surface.Width - SourceWidth) / 2;
    const int spriteDestinationX = destinationOffsetX + spriteX;

    int firstColumn = 0;
    int lastColumn = 8;

    if(spriteDestinationX < 0)
        firstColumn = -spriteDestinationX;

    if(spriteDestinationX + lastColumn > m_Surface.Width)
        lastColumn = m_Surface.Width - spriteDestinationX;

    if(spriteX + lastColumn > SourceWidth)
        lastColumn = SourceWidth - spriteX;

    if(firstColumn >= lastColumn)
        return;

    for(unsigned int row = 0; row < height; ++row)
    {
        const int y = spriteY + (int)row;
        const int destinationY = y - m_Surface.VerticalOffset;

        if((unsigned int)y >= SourceHeight ||
           (unsigned int)destinationY >= (unsigned int)m_Surface.Height)
            continue;

        const unsigned int sourceY =
            flipVertical ? height - 1 - row : row;

        unsigned int patternTile;
        unsigned int patternRow;

        if(height == 16)
        {
            patternTile =
                ((tile & 1) << 8) + (tile & 0xFE) + (sourceY >> 3);

            patternRow = sourceY & 7;
        }
        else
        {
            patternTile = ((m_Control & 0x08) ? 256 : 0) + tile;
            patternRow = sourceY;
        }

        const Byte* pixels =
            m_ChrPixels[patternTile] + (patternRow << 3);

        const Byte* opaque = m_BackgroundOpaque + y * SourceWidth;

        Byte* destination = m_Surface.Pixels +
            destinationY * m_Surface.Pitch +
            destinationOffsetX + spriteX + firstColumn;

        for(int column = firstColumn; column < lastColumn; ++column)
        {
            const unsigned int sourceX = flipHorizontal
                ? (unsigned int)(7 - column)
                : (unsigned int)column;

            const Byte pixel = pixels[sourceX];

            if(pixel == 0)
                continue;

            const int x = spriteX + column;

            if(behindBackground && opaque[x])
                continue;

            destination[column - firstColumn] = palette[pixel];
        }
    }
}

void NesVideo::RenderSprites()
{
    if(!(m_Mask & 0x10))
        return;

    for(int index = 63; index >= 0; --index)
        DrawSprite((unsigned int)index);
}

void NesVideo::Update()
{
    m_Status &= (Byte)~0x40;

    BuildRenderPalette();
    PrepareBackground();
    UpdateSpriteZeroHit();
}

void NesVideo::Render()
{
    if(!m_Surface.Pixels ||
       m_Surface.Width <= 0 ||
       m_Surface.Height <= 0 ||
       m_Surface.Pitch <= 0)
        return;

    RenderBackground();
    RenderSprites();
}

void NesVideo::SetSpriteZeroHit(bool hit)
{
    if(hit)
        m_Status |= 0x40;
    else
        m_Status &= (Byte)~0x40;
}

void NesVideo::SetVBlank(bool enabled)
{
    //if(enabled)
    //    m_Status |= 0x80;
    //else
    //    m_Status &= (Byte)~0x80;
}

}
