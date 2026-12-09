
#include "Cartridge.hpp"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

namespace vgdnes
{

Cartridge::Cartridge()
    : m_pPrgRom(NULL),
      m_pPrgRam(NULL),
      m_pChrData(NULL),
      m_PrgRomSize(0),
      m_PrgRamSize(0),
      m_ChrDataSize(0),
      m_MapperId(0),
      m_Mirroring(MirroringHorizontal),
      m_IsLoaded(false),
      m_ChrIsRam(false),
      m_HasBattery(false),
      m_HasTrainer(false),
      m_GameType(GameGeneric)
{
    memset(m_Trainer, 0, sizeof(m_Trainer));
}

Cartridge::~Cartridge()
{
    Unload();
}

static GameType DetectGameType(const char* filePath, size_t prgRomSize, size_t chrRomSize)
{
    if (prgRomSize != 32768 || (chrRomSize != 0 && chrRomSize != 8192))
        return GameGeneric;

    const char* name = filePath;

    for (const char* p = filePath; *p; ++p)
    {
        if (*p == '/' || *p == '\\')
            name = p + 1;
    }

    char normalized[256];
    size_t length = 0;

    while (*name && length < sizeof(normalized) - 1)
    {
        unsigned char c = (unsigned char)*name++;

        if (isalnum(c))
            normalized[length++] = (char)tolower(c);
    }

    normalized[length] = '\0';

    if (strstr(normalized, "supermariobros") != NULL ||
        strstr(normalized, "smb") != NULL)
        return GameSuperMarioBros;

    return GameGeneric;
}

Result Cartridge::Load(const char* filePath)
{
    if (filePath == NULL || filePath[0] == '\0')
        return ResultInvalidArgument;

    Unload();

    FILE* file = fopen(filePath, "rb");

    if (file == NULL)
        return ResultInvalidRom;

    Byte header[16];

    if (fread(header, 1, sizeof(header), file) != sizeof(header))
    {
        fclose(file);
        return ResultInvalidRom;
    }

    if (header[0] != 'N' || header[1] != 'E' ||
        header[2] != 'S' || header[3] != 0x1A)
    {
        fclose(file);
        return ResultInvalidRom;
    }

    /* Reject NES 2.0 headers for now. */
    if ((header[7] & 0x0C) == 0x08)
    {
        fclose(file);
        return ResultInvalidRom;
    }

    /*
     * Detect archaic iNES headers.
     * Reserved bytes alone are not sufficient to establish that a header
     * is archaic, so only use the legacy mapper interpretation when the
     * upper mapper nibble is inconsistent with the reserved-byte pattern.
     */
    bool reservedBytesZero = true;

    for (int i = 12; i < 16; ++i)
    {
        if (header[i] != 0)
        {
            reservedBytesZero = false;
            break;
        }
    }

    bool archaicHeader = !reservedBytesZero &&
                         (header[7] & 0x0F) != 0;

    size_t prgRomSize = (size_t)header[4] * 16384;
    size_t chrRomSize = (size_t)header[5] * 8192;
    size_t prgRamSize = header[8] ?
                        (size_t)header[8] * 8192 : 8192;

    /* NROM supports 16 KB or 32 KB PRG ROM. */
    if (prgRomSize != 16384 && prgRomSize != 32768)
    {
        fclose(file);
        return ResultInvalidRom;
    }

    /* NROM supports 8 KB CHR ROM or 8 KB CHR RAM. */
    if (chrRomSize != 0 && chrRomSize != 8192)
    {
        fclose(file);
        return ResultInvalidRom;
    }

    bool hasTrainer = (header[6] & 0x04) != 0;
    size_t trainerSize = hasTrainer ? 512 : 0;

    if (fseek(file, 0, SEEK_END) != 0)
    {
        fclose(file);
        return ResultInvalidRom;
    }

    long fileSize = ftell(file);

    if (fileSize < 0 ||
        (size_t)fileSize < 16 + trainerSize + prgRomSize + chrRomSize)
    {
        fclose(file);
        return ResultInvalidRom;
    }

    if (fseek(file, 16, SEEK_SET) != 0)
    {
        fclose(file);
        return ResultInvalidRom;
    }

    if (hasTrainer)
    {
        if (fread(m_Trainer, 1, sizeof(m_Trainer), file) != sizeof(m_Trainer))
        {
            fclose(file);
            Unload();
            return ResultInvalidRom;
        }
    }

    size_t chrDataSize = chrRomSize ? chrRomSize : 8192;

    m_pPrgRom = (Byte*)malloc(prgRomSize);
    m_pPrgRam = (Byte*)malloc(prgRamSize);
    m_pChrData = (Byte*)malloc(chrDataSize);

    if (m_pPrgRom == NULL || m_pPrgRam == NULL || m_pChrData == NULL)
    {
        fclose(file);
        Unload();
        return ResultOutOfMemory;
    }

    if (fread(m_pPrgRom, 1, prgRomSize, file) != prgRomSize)
    {
        fclose(file);
        Unload();
        return ResultInvalidRom;
    }

    if (chrRomSize != 0)
    {
        if (fread(m_pChrData, 1, chrRomSize, file) != chrRomSize)
        {
            fclose(file);
            Unload();
            return ResultInvalidRom;
        }
    }
    else
    {
        memset(m_pChrData, 0, chrDataSize);
    }

    fclose(file);

    memset(m_pPrgRam, 0, prgRamSize);

    /*
     * iNES trainers are loaded into PRG RAM at CPU address $7000.
     * PRG RAM offset $1000 corresponds to CPU address $7000.
     */
    if (hasTrainer && prgRamSize >= 0x1200)
        memcpy(m_pPrgRam + 0x1000, m_Trainer, sizeof(m_Trainer));

    m_PrgRomSize = prgRomSize;
    m_PrgRamSize = prgRamSize;
    m_ChrDataSize = chrDataSize;

    if (archaicHeader)
        m_MapperId = (Word)(header[6] >> 4);
    else
        m_MapperId = (Word)((header[6] >> 4) | (header[7] & 0xF0));

    if (header[6] & 0x08)
        m_Mirroring = MirroringFourScreen;
    else if (header[6] & 0x01)
        m_Mirroring = MirroringVertical;
    else
        m_Mirroring = MirroringHorizontal;

    m_HasBattery = (header[6] & 0x02) != 0;
    m_HasTrainer = hasTrainer;
    m_ChrIsRam = chrRomSize == 0;
    m_IsLoaded = true;

    m_GameType = DetectGameType(filePath, prgRomSize, chrRomSize);

    return ResultOK;
}

void Cartridge::Unload()
{
    free(m_pPrgRom);
    free(m_pPrgRam);
    free(m_pChrData);

    m_pPrgRom = NULL;
    m_pPrgRam = NULL;
    m_pChrData = NULL;

    m_PrgRomSize = 0;
    m_PrgRamSize = 0;
    m_ChrDataSize = 0;

    m_MapperId = 0;
    m_Mirroring = MirroringHorizontal;

    m_IsLoaded = false;
    m_ChrIsRam = false;
    m_HasBattery = false;
    m_HasTrainer = false;

    m_GameType = GameGeneric;

    memset(m_Trainer, 0, sizeof(m_Trainer));
}

GameType Cartridge::GetGameType() const
{
    return m_GameType;
}

bool Cartridge::IsLoaded() const
{
    return m_IsLoaded;
}

bool Cartridge::IsMapperSupported() const
{
    return m_IsLoaded && m_MapperId == 0;
}

bool Cartridge::CpuRead(Word address, Byte& data)
{
    if (!m_IsLoaded)
        return false;

    if (address >= 0x6000 && address <= 0x7FFF)
    {
        if (m_pPrgRam == NULL || m_PrgRamSize == 0)
            return false;

        data = m_pPrgRam[(address - 0x6000) % m_PrgRamSize];
        return true;
    }

    if (address >= 0x8000)
    {
        if (m_pPrgRom == NULL || m_PrgRomSize == 0)
            return false;

        size_t offset = (size_t)(address - 0x8000);

        if (m_PrgRomSize == 16384)
            offset &= 0x3FFF;
        else
            offset &= 0x7FFF;

        data = m_pPrgRom[offset];
        return true;
    }

    return false;
}

bool Cartridge::CpuWrite(Word address, Byte data)
{
    if (!m_IsLoaded)
        return false;

    if (address >= 0x6000 && address <= 0x7FFF)
    {
        if (m_pPrgRam == NULL || m_PrgRamSize == 0)
            return false;

        m_pPrgRam[(address - 0x6000) % m_PrgRamSize] = data;
        return true;
    }

    /*
     * NROM has no writable PRG ROM.
     * Consume writes to cartridge ROM space.
     */
    return address >= 0x8000;
}

bool Cartridge::PpuRead(Word address, Byte& data)
{
    if (!m_IsLoaded || address >= 0x2000 ||
        m_pChrData == NULL || m_ChrDataSize != 8192)
        return false;

    data = m_pChrData[address];
    return true;
}

bool Cartridge::PpuWrite(Word address, Byte data)
{
    if (!m_IsLoaded || address >= 0x2000 ||
        m_pChrData == NULL || m_ChrDataSize != 8192)
        return false;

    if (m_ChrIsRam)
        m_pChrData[address] = data;

    return true;
}

Word Cartridge::GetMapperId() const
{
    return m_MapperId;
}

Mirroring Cartridge::GetMirroring() const
{
    return m_Mirroring;
}

Byte* Cartridge::GetPrgRam()
{
    return m_pPrgRam;
}

size_t Cartridge::GetPrgRamSize() const
{
    return m_PrgRamSize;
}

const Byte* Cartridge::GetPrgRom() const
{
    return m_pPrgRom;
}

size_t Cartridge::GetPrgRomSize() const
{
    return m_PrgRomSize;
}

Byte* Cartridge::GetChrData()
{
    return m_pChrData;
}

size_t Cartridge::GetChrDataSize() const
{
    return m_ChrDataSize;
}

bool Cartridge::HasChrRam() const
{
    return m_ChrIsRam;
}

bool Cartridge::HasBattery() const
{
    return m_HasBattery;
}

bool Cartridge::HasTrainer() const
{
    return m_HasTrainer;
}

const Byte* Cartridge::GetTrainer() const
{
    return m_Trainer;
}

}
