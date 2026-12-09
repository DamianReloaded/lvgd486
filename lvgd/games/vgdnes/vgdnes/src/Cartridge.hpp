#pragma once

#include "Types.hpp"

namespace vgdnes
{

enum Mirroring
{
    MirroringHorizontal,
    MirroringVertical,
    MirroringFourScreen
};

class Cartridge
{
public:
    Cartridge();
    ~Cartridge();

    Result Load(const char* filePath);
    void Unload();

    bool IsLoaded() const;
    bool IsMapperSupported() const;

    bool CpuRead(Word address, Byte& data);
    bool CpuWrite(Word address, Byte data);

    bool PpuRead(Word address, Byte& data);
    bool PpuWrite(Word address, Byte data);

    Word GetMapperId() const;
    Mirroring GetMirroring() const;

    Byte* GetPrgRam();
    size_t GetPrgRamSize() const;

    const Byte* GetPrgRom() const;
    size_t GetPrgRomSize() const;

    Byte* GetChrData();
    size_t GetChrDataSize() const;
    bool HasChrRam() const;

    bool HasBattery() const;
    bool HasTrainer() const;
    const Byte* GetTrainer() const;

    GameType GetGameType() const;

private:
    Cartridge(const Cartridge&);
    Cartridge& operator=(const Cartridge&);

    Byte* m_pPrgRom;
    Byte* m_pPrgRam;
    Byte* m_pChrData;

    size_t m_PrgRomSize;
    size_t m_PrgRamSize;
    size_t m_ChrDataSize;

    Word m_MapperId;
    Mirroring m_Mirroring;

    bool m_IsLoaded;
    bool m_ChrIsRam;
    bool m_HasBattery;
    bool m_HasTrainer;

    Byte m_Trainer[512];

    GameType m_GameType;
};

}