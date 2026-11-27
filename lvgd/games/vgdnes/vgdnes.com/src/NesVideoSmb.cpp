#include "NesVideoSmb.hpp"
#include "Cartridge.hpp"
#include "Cpu6502.hpp"
#include <string.h>

#include "../vgd/Util/Clock.hpp"
#include <stdio.h>
#include <stdint.h>

namespace vgdnes
{

NesVideoSmb::NesVideoSmb(Cpu6502* cpu)
    : m_pCpu(cpu),
      m_pCartridge(NULL),
      m_Surface(),
      m_pWorldPixels(NULL),
      m_pWorldOpaque(NULL),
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
      m_ScrollY(0),
      m_NmiOutput(false)
{
    m_pWorldPixels = new Byte[WorldSize];
    m_pWorldOpaque = new Byte[WorldSize];

    memset(m_Oam, 0, sizeof(m_Oam));
    memset(m_Nametable, 0, sizeof(m_Nametable));
    memset(m_Palette, 0, sizeof(m_Palette));
    memset(m_ChrPixels, 0, sizeof(m_ChrPixels));
    memset(m_BackgroundOpaque, 0, sizeof(m_BackgroundOpaque));
    memset(m_StatusPixels, 0, sizeof(m_StatusPixels));
    memset(m_StatusOpaque, 0, sizeof(m_StatusOpaque));
    memset(m_pWorldPixels, 0, WorldSize);
    memset(m_pWorldOpaque, 0, WorldSize);

    memset(m_WorldPageMap, 0, sizeof(m_WorldPageMap));
    memset(m_WorldPageMapValid, 0, sizeof(m_WorldPageMapValid));

    memset(m_WorldTileDirty, 0, sizeof(m_WorldTileDirty));
    memset(m_ChrRowDirty, 0, sizeof(m_ChrRowDirty));

    m_WorldPatternBase = 0;
    m_WorldPatternBaseValid = false;
}

NesVideoSmb::~NesVideoSmb()
{
    delete[] m_pWorldPixels;
    delete[] m_pWorldOpaque;
}

void NesVideoSmb::SetGameType(GameType type)
{
    m_GameSpecific.Type = type;
    m_GameSpecific.Reset();

    memset(m_WorldPageMapValid, 0, sizeof(m_WorldPageMapValid));
}

void NesVideoSmb::SetCartridge(Cartridge* cartridge)
{
    m_pCartridge = cartridge;

    DecodeChr();

    SetGameType(cartridge != NULL
        ? cartridge->GetGameType()
        : GameGeneric);
}

void NesVideoSmb::SetVideoSurface(const VideoSurface& surface)
{
    m_Surface = surface;
}

void NesVideoSmb::UpdateNmiOutput()
{
    bool output = (m_Status & 0x80) && (m_Control & 0x80);

    if(output && !m_NmiOutput && m_pCpu)
        m_pCpu->NMI();

    m_NmiOutput = output;
}

void NesVideoSmb::Reset()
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
    m_NmiOutput = false;

    memset(m_Oam, 0, sizeof(m_Oam));
    memset(m_Nametable, 0, sizeof(m_Nametable));
    memset(m_Palette, 0, sizeof(m_Palette));
    memset(m_BackgroundOpaque, 0, sizeof(m_BackgroundOpaque));
    memset(m_StatusPixels, 0, sizeof(m_StatusPixels));
    memset(m_StatusOpaque, 0, sizeof(m_StatusOpaque));

    if(m_pWorldPixels)
        memset(m_pWorldPixels, 0, WorldSize);

    if(m_pWorldOpaque)
        memset(m_pWorldOpaque, 0, WorldSize);

    memset(m_WorldPageMapValid, 0, sizeof(m_WorldPageMapValid));
    m_WorldPatternBaseValid = false;

    m_GameSpecific.Reset();

    memset(m_WorldTileDirty, 0, sizeof(m_WorldTileDirty));
    memset(m_ChrRowDirty, 0, sizeof(m_ChrRowDirty));

    DecodeChr();
}

void NesVideoSmb::BeginFrame()
{
    m_Status |= 0x80;
    UpdateNmiOutput();
}

Byte NesVideoSmb::GetControl() const
{
    return m_Control;
}

void NesVideoSmb::GetCpuMemory(const Byte*& memory) const
{
    memory = m_pCpu ? m_pCpu->Memory() : NULL;
}

Byte NesVideoSmb::ReadRegister(Word address)
{
    address = (Word)(0x2000 | ((address - 0x2000) & 7));

    switch(address)
    {
        case 0x2002:
        {
            Byte value = m_Status;
            m_Status &= (Byte)~0xC0;
            m_WriteToggle = false;
            UpdateNmiOutput();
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

            m_VramAddress = (Word)(m_VramAddress +
                ((m_Control & 0x04) ? 32 : 1));

            return value;
        }

        default:
            return 0;
    }
}

void NesVideoSmb::WriteRegister(Word address, Byte value)
{
    address = (Word)(0x2000 | ((address - 0x2000) & 7));

    switch(address)
    {
        case 0x2000:
            m_Control = value;

            UpdateNmiOutput();

            m_TemporaryAddress = (Word)(
                (m_TemporaryAddress & 0xF3FF) |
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
                m_FineX = (Byte)(value & 7);

                if(m_GameSpecific.Type == GameSuperMarioBros)
                {
                    GameSpecific::SuperMarioBrosState& smb =
                        m_GameSpecific.Smb;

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
                m_TemporaryAddress = (Word)(
                    (m_TemporaryAddress & 0x00FF) |
                    ((Word)(value & 0x3F) << 8));
            }
            else
            {
                m_TemporaryAddress = (Word)(
                    (m_TemporaryAddress & 0x7F00) | value);

                m_VramAddress = m_TemporaryAddress;
            }

            m_WriteToggle = !m_WriteToggle;
            break;

        case 0x2007:
            WriteMemory((Word)(m_VramAddress & 0x3FFF), value);

            m_VramAddress = (Word)(m_VramAddress +
                ((m_Control & 0x04) ? 32 : 1));

            break;

        default:
            break;
    }
}

void NesVideoSmb::Dma(const Byte* source)
{
    if(!source)
        return;

    for(unsigned int i = 0; i < 256; ++i)
        m_Oam[(Byte)(m_OamAddress + i)] = source[i];
}

unsigned int NesVideoSmb::MapNametable(unsigned int table) const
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

unsigned int NesVideoSmb::GetWorldPage(unsigned int physicalTable) const
{
    if(m_GameSpecific.Type != GameSuperMarioBros || !m_pCpu)
        return physicalTable & 1;

    const Byte* memory = m_pCpu->Memory();

    const unsigned int currentPage = memory[0x071A];
    const unsigned int currentTable = memory[0x0778] & 1;

    return currentPage +
        (((physicalTable & 1) != currentTable) ? 1 : 0);
}

Byte NesVideoSmb::ReadPalette(unsigned int index) const
{
    index &= 0x1F;

    if(index == 0x10 || index == 0x14 ||
       index == 0x18 || index == 0x1C)
    {
        index -= 0x10;
    }

    return (Byte)(m_Palette[index] & 0x3F);
}

void NesVideoSmb::WritePalette(unsigned int index, Byte value)
{
    index &= 0x1F;

    if(index == 0x10 || index == 0x14 ||
       index == 0x18 || index == 0x1C)
    {
        index -= 0x10;
    }

    m_Palette[index] = (Byte)(value & 0x3F);
}

Byte NesVideoSmb::ReadMemory(Word address)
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
        unsigned int relative =
            (unsigned int)(address - 0x2000) & 0x0FFF;

        unsigned int table = relative >> 10;
        unsigned int offset = relative & 0x03FF;
        unsigned int physicalTable = MapNametable(table);

        return m_Nametable[physicalTable * 0x400 + offset];
    }

    return ReadPalette((unsigned int)(address - 0x3F00));
}

void NesVideoSmb::ProcessDirtyTiles()
{
    for(unsigned int i = 0; i < m_ChrRowDirtyCount; ++i)
    {
        const unsigned int index = m_ChrRowDirty[i];
        DecodeChrRow(index >> 3, index & 7);
        m_ChrRowDirtyFlags[index] = false;
    }

    m_ChrRowDirtyCount = 0;

    SynchronizeWorldPages();

    for(unsigned int table = 0; table < 4; ++table)
    {
        const unsigned int page = GetWorldPage(table);

        for(unsigned int i = 0; i < m_WorldTileDirtyCount[table]; ++i)
        {
            const unsigned int index = m_WorldTileDirty[table][i];
            const unsigned int tileY = index >> 5;
            const unsigned int tileX = index & 31;

            RenderWorldTile(page, table, tileX, tileY);

            if(table == 0 && tileY < 4)
                RenderStatusTile(table, tileX, tileY);

            m_WorldTileDirtyFlags[table][index] = false;
        }

        m_WorldTileDirtyCount[table] = 0;
    }
}

void NesVideoSmb::WriteMemory(Word address, Byte value)
{
    address &= 0x3FFF;

    if(address < 0x2000)
    {
        if(m_pCartridge && m_pCartridge->PpuWrite(address, value))
        {
            const unsigned int tile = address >> 4;
            const unsigned int row = address & 7;
            const unsigned int index = tile * 8 + row;

            if(tile < TileCount && !m_ChrRowDirtyFlags[index])
            {
                m_ChrRowDirtyFlags[index] = true;
                m_ChrRowDirty[m_ChrRowDirtyCount++] = index;
            }
        }

        return;
    }

    if(address < 0x3F00)
    {
        unsigned int relative =
            (unsigned int)(address - 0x2000) & 0x0FFF;

        unsigned int table = relative >> 10;
        unsigned int offset = relative & 0x03FF;
        unsigned int physicalTable = MapNametable(table);

        m_Nametable[physicalTable * 0x400 + offset] = value;

        if(offset < 0x03C0)
            UpdateNametableTile(physicalTable, offset);
        else
            UpdateNametableAttribute(physicalTable, offset);

        return;
    }

    WritePalette((unsigned int)(address - 0x3F00), value);
}

void NesVideoSmb::DecodeChr()
{
    memset(m_ChrPixels, 0, sizeof(m_ChrPixels));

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

                m_ChrPixels[tile][row * 8 + column] =
                    (Byte)(((low >> bit) & 1) |
                    (((high >> bit) & 1) << 1));
            }
        }
    }
}

void NesVideoSmb::DecodeChrRow(unsigned int tile, unsigned int row)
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

        m_ChrPixels[tile][row * 8 + column] =
            (Byte)(((low >> bit) & 1) |
            (((high >> bit) & 1) << 1));
    }
}

void NesVideoSmb::UpdateNametableTile(unsigned int physicalTable, unsigned int offset)
{
    if(physicalTable >= 4 || offset >= 0x03C0)
        return;

    const unsigned int tileX = offset & 31;
    const unsigned int tileY = offset >> 5;
    const unsigned int index = tileY * 32 + tileX;

    if(tileY < 30 && !m_WorldTileDirtyFlags[physicalTable][index])
    {
        m_WorldTileDirtyFlags[physicalTable][index] = true;
        m_WorldTileDirty[physicalTable][m_WorldTileDirtyCount[physicalTable]++] = index;
    }
}

void NesVideoSmb::UpdateNametableAttribute(unsigned int physicalTable, unsigned int offset)
{
    if(physicalTable >= 4 || offset < 0x03C0 || offset >= 0x0400)
        return;

    const unsigned int attributeOffset = offset - 0x03C0;
    const unsigned int firstTileX = (attributeOffset & 7) * 4;
    const unsigned int firstTileY = (attributeOffset >> 3) * 4;

    for(unsigned int y = 0; y < 4; ++y)
    {
        for(unsigned int x = 0; x < 4; ++x)
        {
            const unsigned int index = (firstTileY + y) * 32 + firstTileX + x;

            if(!m_WorldTileDirtyFlags[physicalTable][index])
            {
                m_WorldTileDirtyFlags[physicalTable][index] = true;
                m_WorldTileDirty[physicalTable][m_WorldTileDirtyCount[physicalTable]++] = index;
            }
        }
    }
}
void NesVideoSmb::RenderWorldTile(unsigned int page, unsigned int physicalTable, unsigned int tileX, unsigned int tileY)
{
    if(!m_pWorldPixels || !m_pWorldOpaque || page >= WorldPages || physicalTable >= 4 || tileX >= 32 || tileY >= 30)
        return;

    const unsigned int nametableOffset = physicalTable * 0x400;
    const Byte tile = m_Nametable[nametableOffset + tileY * 32 + tileX];
    const unsigned int attributeOffset = nametableOffset + 0x3C0 + (tileY >> 2) * 8 + (tileX >> 2);
    const Byte attribute = m_Nametable[attributeOffset];
    const unsigned int shift = ((tileY & 2) << 1) | (tileX & 2);
    const unsigned int paletteOffset = ((attribute >> shift) & 3) << 2;
    const unsigned int patternBase = (m_Control & 0x10) ? 256 : 0;
    const Byte* pixels = m_ChrPixels[patternBase + tile];

    const unsigned int worldX = page * SourceWidth + tileX * 8;
    const unsigned int worldY = tileY * 8;

    for(unsigned int y = 0; y < 8; ++y)
    {
        const unsigned int destinationIndex = (worldY + y) * WorldWidth + worldX;
        Byte* destination = m_pWorldPixels + destinationIndex;
        Byte* opaque = m_pWorldOpaque + destinationIndex;
        const Byte* source = pixels + y * 8;

        for(unsigned int x = 0; x < 8; ++x)
        {
            const Byte pixel = source[x];
            destination[x] = pixel ? (Byte)(paletteOffset + pixel) : 0;
            opaque[x] = pixel != 0;
        }
    }
}

void NesVideoSmb::RenderStatusTile(unsigned int physicalTable, unsigned int tileX, unsigned int tileY)
{
    if(physicalTable != 0 || tileX >= 32 || tileY >= 4)
        return;

    const unsigned int nametableOffset = physicalTable * 0x400;
    const Byte tile = m_Nametable[nametableOffset + tileY * 32 + tileX];
    const unsigned int attributeOffset = nametableOffset + 0x3C0 + (tileY >> 2) * 8 + (tileX >> 2);
    const Byte attribute = m_Nametable[attributeOffset];
    const unsigned int shift = ((tileY & 2) << 1) | (tileX & 2);
    const unsigned int paletteOffset = ((attribute >> shift) & 3) << 2;
    const unsigned int patternBase = (m_Control & 0x10) ? 256 : 0;
    const Byte* pixels = m_ChrPixels[patternBase + tile];

    const unsigned int destinationX = tileX * 8;
    const unsigned int destinationY = tileY * 8;

    for(unsigned int y = 0; y < 8; ++y)
    {
        const unsigned int destinationIndex = (destinationY + y) * SourceWidth + destinationX;
        Byte* destination = m_StatusPixels + destinationIndex;
        Byte* opaque = m_StatusOpaque + destinationIndex;
        const Byte* source = pixels + y * 8;

        for(unsigned int x = 0; x < 8; ++x)
        {
            const Byte pixel = source[x];
            destination[x] = pixel ? (Byte)(paletteOffset + pixel) : 0;
            opaque[x] = pixel != 0;
        }
    }
}

void NesVideoSmb::SynchronizeWorldPages()
{
    const unsigned int patternBase =
        (m_Control & 0x10) ? 256 : 0;

    const bool patternChanged =
        !m_WorldPatternBaseValid ||
        m_WorldPatternBase != patternBase;

    for(unsigned int table = 0; table < 2; ++table)
    {
        const unsigned int page = GetWorldPage(table);

        const bool pageChanged =
            !m_WorldPageMapValid[table] ||
            m_WorldPageMap[table] != page;

        if(patternChanged || pageChanged)
        {
            for(unsigned int y = 0; y < 30; ++y)
            {
                for(unsigned int x = 0; x < 32; ++x)
                {
                    RenderWorldTile(page, table, x, y);

                    if(table == 0 && y < 4)
                        RenderStatusTile(table, x, y);
                }
            }
        }

        m_WorldPageMap[table] = page;
        m_WorldPageMapValid[table] = true;
    }

    m_WorldPatternBase = patternBase;
    m_WorldPatternBaseValid = true;
}

void NesVideoSmb::DrawPixel(int x, int y, Byte color)
{
    if(!m_Surface.Pixels || m_Surface.Width <= 0 ||
       m_Surface.Height <= 0 || m_Surface.Pitch <= 0)
    {
        return;
    }

    int destinationX = (m_Surface.Width - SourceWidth) / 2 + x;
    int destinationY = y - m_Surface.VerticalOffset;

    if((unsigned int)destinationX >= (unsigned int)m_Surface.Width ||
       (unsigned int)destinationY >= (unsigned int)m_Surface.Height)
    {
        return;
    }

    m_Surface.Pixels[
        destinationY * m_Surface.Pitch + destinationX] = color;
}

unsigned int NesVideoSmb::GetCameraX() const
{
    if(m_GameSpecific.Type == GameSuperMarioBros && m_pCpu)
    {
        const Byte* memory = m_pCpu->Memory();

        const unsigned int page = memory[0x071A];
        const unsigned int scroll = memory[0x071C];

        return page * SourceWidth + scroll;
    }

    return (unsigned int)m_ScrollX +
        ((unsigned int)(m_Control & 1) * SourceWidth);
}

void NesVideoSmb::RenderBackground()
{
    const bool smbMode = m_GameSpecific.Type == GameSuperMarioBros;
    const Byte universalColor = m_RenderPalette[0];
    const unsigned int cameraX = GetCameraX();

    const int destinationOffsetX = (m_Surface.Width - SourceWidth) / 2;

    for(int y = 0; y < SourceHeight; ++y)
    {
        const int destinationY = y - m_Surface.VerticalOffset;

        if((unsigned int)destinationY >= (unsigned int)m_Surface.Height)
            continue;

        int firstX = destinationOffsetX < 0 ? -destinationOffsetX : 0;
        int lastX = m_Surface.Width - destinationOffsetX;

        if(lastX > SourceWidth)
            lastX = SourceWidth;

        if(firstX >= lastX)
            continue;

        Byte* destination = m_Surface.Pixels +
            destinationY * m_Surface.Pitch +
            destinationOffsetX + firstX;

        const Byte* opaque = m_BackgroundOpaque + y * SourceWidth;

        for(int x = firstX; x < lastX; ++x)
        {
            if(opaque[x])
            {
                const unsigned int worldX = smbMode && y < StatusHeight
                    ? (unsigned int)x
                    : cameraX + (unsigned int)x;

                const Byte paletteIndex = smbMode && y < StatusHeight
                    ? m_StatusPixels[y * SourceWidth + worldX]
                    : m_pWorldPixels[y * WorldWidth + worldX];

                *destination++ = m_RenderPalette[paletteIndex];
            }
            else
            {
                *destination++ = universalColor;
            }
        }
    }
}

void NesVideoSmb::DrawSprite(unsigned int index)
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

    const Byte* palette =
        m_RenderPalette + 0x10 + ((attributes & 3) << 2);

    const int destinationOffsetX =
        (m_Surface.Width - SourceWidth) / 2;

    const int spriteDestinationX =
        destinationOffsetX + spriteX;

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
        {
            continue;
        }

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
            patternTile =
                ((m_Control & 0x08) ? 256 : 0) + tile;

            patternRow = sourceY;
        }

        const Byte* pixels =
            m_ChrPixels[patternTile] + (patternRow << 3);

        Byte* opaque =
            m_BackgroundOpaque + y * SourceWidth;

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

void NesVideoSmb::RenderSprites()
{
    if(!(m_Mask & 0x10))
        return;

    for(int index = 63; index >= 0; --index)
        DrawSprite((unsigned int)index);
}

void NesVideoSmb::BuildRenderPalette()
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

void NesVideoSmb::SetVBlank(bool enabled)
{
    if(enabled)
        m_Status |= 0x80;
    else
        m_Status &= (Byte)~0x80;

    UpdateNmiOutput();
}

void NesVideoSmb::Update()
{
    if(!m_pWorldPixels)
        return;

    vgd::Clock totalClock;
    totalClock.Reset();

    vgd::Clock stageClock;

    stageClock.Reset();
    ProcessDirtyTiles();
    
    stageClock.Reset();
    m_Status &= (Byte)~0x40;

    stageClock.Reset();
    BuildRenderPalette();

    stageClock.Reset();
    PrepareBackground();

    stageClock.Reset();
    UpdateSpriteZeroHit();
}

void NesVideoSmb::UpdateSpriteZeroHit()
{
    if(!(m_Mask & 0x10))
        return;

    const unsigned int offset = 0;

    const int spriteY = (int)m_Oam[offset] + 1;
    const Byte tile = m_Oam[offset + 1];
    const Byte attributes = m_Oam[offset + 2];
    const int spriteX = m_Oam[offset + 3];

    const bool flipHorizontal = (attributes & 0x40) != 0;
    const bool flipVertical = (attributes & 0x80) != 0;

    const unsigned int height = (m_Control & 0x20) ? 16 : 8;

    for(unsigned int row = 0; row < height; ++row)
    {
        const int y = spriteY + (int)row;

        if((unsigned int)y >= SourceHeight)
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
            patternTile =
                ((m_Control & 0x08) ? 256 : 0) + tile;

            patternRow = sourceY;
        }

        const Byte* pixels =
            m_ChrPixels[patternTile] + (patternRow << 3);

        const Byte* opaque =
            m_BackgroundOpaque + y * SourceWidth;

        for(unsigned int column = 0; column < 8; ++column)
        {
            const unsigned int x = spriteX + column;

            if(x >= 255 || !opaque[x])
                continue;

            const unsigned int sourceX = flipHorizontal
                ? 7 - column
                : column;

            if(pixels[sourceX] != 0)
            {
                m_Status |= 0x40;
                return;
            }
        }
    }
}

void NesVideoSmb::Render()
{
    if(!m_Surface.Pixels ||
       m_Surface.Width <= 0 ||
       m_Surface.Height <= 0 ||
       m_Surface.Pitch <= 0 ||
       !m_pWorldPixels)
    {
        return;
    }

    RenderBackground();
    RenderSprites();
}

void NesVideoSmb::SetSpriteZeroHit(bool hit)
{
    if(hit)
        m_Status |= 0x40;
    else
        m_Status &= (Byte)~0x40;
}

void NesVideoSmb::PrepareBackground()
{
    if((m_Mask & 0x08) == 0)
    {
        memset(m_BackgroundOpaque, 0, sizeof(m_BackgroundOpaque));
        return;
    }

    const bool leftEnabled = (m_Mask & 0x02) != 0;
    const bool smbMode = m_GameSpecific.Type == GameSuperMarioBros;
    const unsigned int cameraX = GetCameraX();
    const unsigned int firstX = leftEnabled ? 0 : 8;
    const unsigned int worldPixels = cameraX < WorldWidth ? WorldWidth - cameraX : 0;
    const unsigned int worldEnd = worldPixels < SourceWidth ? worldPixels : SourceWidth;

    for(unsigned int y = 0; y < SourceHeight; ++y)
    {
        Byte* destination = m_BackgroundOpaque + y * SourceWidth;

        if(firstX != 0)
            memset(destination, 0, firstX);

        if(smbMode && y < StatusHeight)
        {
            memcpy(destination + firstX, m_StatusOpaque + y * SourceWidth + firstX, SourceWidth - firstX);
            continue;
        }

        if(firstX >= worldEnd)
        {
            memset(destination + firstX, 0, SourceWidth - firstX);
            continue;
        }

        const Byte* source = m_pWorldOpaque + y * WorldWidth + cameraX + firstX;

        memcpy(destination + firstX, source, worldEnd - firstX);

        if(worldEnd < SourceWidth)
            memset(destination + worldEnd, 0, SourceWidth - worldEnd);
    }
}

bool NesVideoSmb::IsBackgroundOpaque(unsigned int x, unsigned int y, unsigned int cameraX) const
{
    if(!(m_Mask & 0x08) || x >= SourceWidth || y >= SourceHeight)
        return false;

    if(!(m_Mask & 0x02) && x < 8)
        return false;

    if(m_GameSpecific.Type == GameSuperMarioBros && y < StatusHeight)
        return m_StatusOpaque[y * SourceWidth + x] != 0;

    const unsigned int worldX = cameraX + x;

    if(worldX >= WorldWidth)
        return false;

    return m_pWorldOpaque[y * WorldWidth + worldX] != 0;
}

}