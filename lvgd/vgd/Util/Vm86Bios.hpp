#pragma once

#include <stdint.h>
#include <sys/vm86.h>

namespace vgd
{
    class Vm86Bios
    {
    public:
        Vm86Bios();
        ~Vm86Bios();

        Vm86Bios(const Vm86Bios&) = delete;
        Vm86Bios& operator=(const Vm86Bios&) = delete;

        bool Initialize();
        void Shutdown();
        bool Call(uint16_t ax, uint16_t bx, uint16_t cx, uint16_t dx,
                  uint16_t es, uint16_t di, struct vm86_regs* result = 0);

        uint8_t* LowMemory(unsigned int address) const;
        int GetMemoryFd() const;
        bool IsInitialized() const;

    private:
        int m_MemoryFd;
        void* m_LowMemory;
        void* m_VgaMemory;
        void* m_BiosMemory;
        bool m_IoPermissionEnabled;
        bool m_Initialized;

        bool MapMemory();
        bool ReadPhysical(unsigned int address, unsigned char* value) const;
        bool WritePhysical(unsigned int address, unsigned char value);
        bool ReadVm86Byte(unsigned int segment, unsigned int offset, unsigned char* value) const;
        bool WriteVm86Word(unsigned int segment, unsigned int offset, unsigned int value);
        bool DispatchInterrupt(struct vm86_regs* regs, unsigned int intNumber);
        bool EmulateIo(struct vm86_regs* regs);
    };
}
