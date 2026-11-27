#pragma once

#include "Types.hpp"

namespace vgdnes
{

class Cpu6502;
class Ppu;
class Apu;
class Cartridge;
class Controller;

class Bus
{
public:
    Bus();

    void Connect(Cpu6502* cpu, Ppu* ppu, Apu* apu,
                 Cartridge* cartridge,
                 Controller* controller1,
                 Controller* controller2);

    void Reset();
    void Clock();

    Byte CpuRead(Word address, bool readOnly = false);
    void CpuWrite(Word address, Byte data);

    QWord GetSystemClock() const;

struct Profile
{
    unsigned long long PpuMicroseconds;
    unsigned long long ApuMicroseconds;
    unsigned long long CpuMicroseconds;
    unsigned long long DmaMicroseconds;
    unsigned long long SampleCount;
    unsigned long long ClockCount;

    Profile()
        : PpuMicroseconds(0),
        ApuMicroseconds(0),
        CpuMicroseconds(0),
        DmaMicroseconds(0),
        SampleCount(0),
        ClockCount(0)
    {
    }
};

   void ResetProfile();
    const Profile& GetProfile() const;


private:
    void ClockDma();

    Byte m_Ram[RamSize];

    Cpu6502* m_pCpu;
    Ppu* m_pPpu;
    Apu* m_pApu;
    Cartridge* m_pCartridge;
    Controller* m_pController1;
    Controller* m_pController2;

    QWord m_SystemClock;

    // OAM DMA state.
    Byte m_DmaPage;
    Byte m_DmaAddress;
    Byte m_DmaData;

    bool m_DmaActive;
    bool m_DmaDummy;

    Profile m_Profile;
};

}