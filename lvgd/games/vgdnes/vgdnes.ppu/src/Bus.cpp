
#include "Bus.hpp"

#include "Cpu6502.hpp"
#include "Ppu.hpp"
#include "Apu.hpp"
#include "Cartridge.hpp"
#include "Controller.hpp"

#include <string.h>
#include "../vgd/Util/Clock.hpp"

namespace vgdnes
{

Bus::Bus()
    : m_pCpu(NULL),
      m_pPpu(NULL),
      m_pApu(NULL),
      m_pCartridge(NULL),
      m_pController1(NULL),
      m_pController2(NULL),
      m_SystemClock(0),
      m_DmaPage(0),
      m_DmaAddress(0),
      m_DmaData(0),
      m_DmaActive(false),
      m_DmaDummy(true)
{
    memset(m_Ram, 0, sizeof(m_Ram));
}

void Bus::Connect(Cpu6502* cpu, Ppu* ppu, Apu* apu,
                  Cartridge* cartridge,
                  Controller* controller1,
                  Controller* controller2)
{
    m_pCpu = cpu;
    m_pPpu = ppu;
    m_pApu = apu;
    m_pCartridge = cartridge;
    m_pController1 = controller1;
    m_pController2 = controller2;
}

void Bus::Reset()
{
    memset(m_Ram, 0, sizeof(m_Ram));

    m_SystemClock = 0;

    m_DmaPage = 0;
    m_DmaAddress = 0;
    m_DmaData = 0;

    m_DmaActive = false;
    m_DmaDummy = true;
}

void Bus::ResetProfile()
{
    m_Profile = Profile();
}

const Bus::Profile& Bus::GetProfile() const
{
    return m_Profile;
}

void Bus::Clock()
{
    // Profile once every 4096 bus clocks.
    const bool profileSample = (m_SystemClock & 4095) == 0;

    uint64_t startTime;
    uint64_t endTime;

    if (profileSample)
        ++m_Profile.SampleCount;

    // The PPU runs three times faster than the CPU.
    if (m_pPpu != NULL)
    {
        if (profileSample)
            startTime = vgd::Clock::GetTimeNanoseconds();

        m_pPpu->Clock();
        m_pPpu->Clock();
        m_pPpu->Clock();

        if (profileSample)
        {
            endTime = vgd::Clock::GetTimeNanoseconds();
            m_Profile.PpuMicroseconds +=
                (endTime - startTime) / 1000;
        }

        // Deliver a pending PPU NMI to the CPU.
        if (m_pCpu != NULL && m_pPpu->ConsumeNmi())
            m_pCpu->NMI();
    }

    // The APU is clocked at the CPU clock rate.
    if (m_pApu != NULL)
    {
        if (profileSample)
            startTime = vgd::Clock::GetTimeNanoseconds();

        m_pApu->Clock();

        if (profileSample)
        {
            endTime = vgd::Clock::GetTimeNanoseconds();
            m_Profile.ApuMicroseconds +=
                (endTime - startTime) / 1000;
        }
    }

    // DMA suspends normal CPU execution.
    if (m_DmaActive)
    {
        if (profileSample)
            startTime = vgd::Clock::GetTimeNanoseconds();

        ClockDma();

        if (profileSample)
        {
            endTime = vgd::Clock::GetTimeNanoseconds();
            m_Profile.DmaMicroseconds +=
                (endTime - startTime) / 1000;
        }
    }
    else if (m_pCpu != NULL)
    {
        if (profileSample)
            startTime = vgd::Clock::GetTimeNanoseconds();

        m_pCpu->Clock();

        if (profileSample)
        {
            endTime = vgd::Clock::GetTimeNanoseconds();
            m_Profile.CpuMicroseconds +=
                (endTime - startTime) / 1000;
        }
    }

    ++m_SystemClock;
}

void Bus::ClockDma()
{
    if (m_pPpu == NULL)
    {
        m_DmaActive = false;
        m_DmaDummy = true;
        return;
    }

    /*
     * DMA requires an alignment period.
     * Depending on CPU cycle parity, this takes one or two cycles.
     */
    if (m_DmaDummy)
    {
        if ((m_SystemClock & 1) != 0)
            m_DmaDummy = false;

        return;
    }

    /*
     * DMA alternates between CPU memory reads and PPU OAM writes.
     * The system clock parity determines the operation.
     */
    if ((m_SystemClock & 1) == 0)
    {
        Word address = (Word)(((Word)m_DmaPage << 8) |
                              m_DmaAddress);

        m_DmaData = CpuRead(address);
    }
    else
    {
        // Write the byte through OAMDATA.
        m_pPpu->WriteRegister(0x0004, m_DmaData);

        ++m_DmaAddress;

        // An 8-bit wrap indicates that all 256 bytes were transferred.
        if (m_DmaAddress == 0)
        {
            m_DmaActive = false;
            m_DmaDummy = true;
        }
    }
}

Byte Bus::CpuRead(Word address, bool readOnly)
{
    Byte data = 0;

    // Cartridge PRG ROM and PRG RAM.
    if (m_pCartridge != NULL &&
        m_pCartridge->CpuRead(address, data))
    {
        return data;
    }

    // Internal CPU RAM: $0000-$07FF, mirrored through $1FFF.
    if (address <= 0x1FFF)
        return m_Ram[address & 0x07FF];

    // PPU registers: $2000-$2007, mirrored through $3FFF.
    if (address <= 0x3FFF)
    {
        if (m_pPpu != NULL)
            return m_pPpu->ReadRegister(address & 0x0007);

        return 0;
    }

    // APU status register.
    if (address == 0x4015)
    {
        if (m_pApu != NULL)
            return m_pApu->ReadRegister(address);

        return 0;
    }

    // Controller ports.
    if (address == 0x4016 || address == 0x4017)
    {
        Controller* controller =
            address == 0x4016 ? m_pController1 : m_pController2;

        if (controller != NULL)
            return controller->Read();

        return 0;
    }

    // Unmapped I/O.
    (void)readOnly;
    return 0;
}

void Bus::CpuWrite(Word address, Byte data)
{
    // Cartridge writes, including mapper registers.
    if (m_pCartridge != NULL &&
        m_pCartridge->CpuWrite(address, data))
    {
        return;
    }

    // Internal CPU RAM.
    if (address <= 0x1FFF)
    {
        m_Ram[address & 0x07FF] = data;
        return;
    }

    // PPU registers.
    if (address <= 0x3FFF)
    {
        if (m_pPpu != NULL)
            m_pPpu->WriteRegister(address & 0x0007, data);

        return;
    }

    // APU channel registers.
    if (address >= 0x4000 && address <= 0x4013)
    {
        if (m_pApu != NULL)
            m_pApu->WriteRegister(address, data);

        return;
    }

    // OAM DMA.
    if (address == 0x4014)
    {
        m_DmaPage = data;
        m_DmaAddress = 0;
        m_DmaData = 0;

        m_DmaActive = true;
        m_DmaDummy = true;

        return;
    }

    // APU channel enable register.
    if (address == 0x4015)
    {
        if (m_pApu != NULL)
            m_pApu->WriteRegister(address, data);

        return;
    }

    // Controller strobe.
    if (address == 0x4016)
    {
        if (m_pController1 != NULL)
            m_pController1->Write(data);

        if (m_pController2 != NULL)
            m_pController2->Write(data);

        return;
    }

    // APU frame counter.
    if (address == 0x4017)
    {
        if (m_pApu != NULL)
            m_pApu->WriteRegister(address, data);

        return;
    }

    // Other unmapped addresses are ignored.
}

QWord Bus::GetSystemClock() const
{
    return m_SystemClock;
}

}
