#define _LARGEFILE64_SOURCE

#include "Vm86Bios.hpp"

#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/io.h>
#include <sys/syscall.h>
#include <asm/unistd.h>

namespace vgd
{
    namespace
    {
        const unsigned int LOW_MEMORY_SIZE = 0xA0000;
        const unsigned int VGA_BASE = 0xA0000;
        const unsigned int VGA_SIZE = 0x20000;
        const unsigned int BIOS_BASE = 0xC0000;
        const unsigned int BIOS_SIZE = 0x40000;
        const unsigned int CODE_SEG = 0x1000;
        const unsigned int STACK_SEG = 0x7000;
        const unsigned int EXIT_INT = 0xFF;
        const unsigned int MAX_DISPATCHES = 4096;
        const unsigned int MAX_STRING_IO = 65536;
        const unsigned long VM86_VIF_MASK = 0x00080000UL;
        const unsigned long VM86_AC_MASK = 0x00040000UL;
        const unsigned long VM86_TF_MASK = 0x00000100UL;
        const unsigned long VM86_IF_MASK = 0x00000200UL;
        const unsigned long VM86_DF_MASK = 0x00000400UL;

        unsigned int Read16(const unsigned char* p)
        {
            return (unsigned int)p[0] | ((unsigned int)p[1] << 8);
        }

        unsigned char InPortByte(unsigned short port)
        {
            unsigned char value;
            __asm__ __volatile__("inb %w1, %0" : "=a"(value) : "Nd"(port));
            return value;
        }

        unsigned short InPortWord(unsigned short port)
        {
            unsigned short value;
            __asm__ __volatile__("inw %w1, %0" : "=a"(value) : "Nd"(port));
            return value;
        }

        unsigned int InPortDword(unsigned short port)
        {
            unsigned int value;
            __asm__ __volatile__("inl %w1, %0" : "=a"(value) : "Nd"(port));
            return value;
        }

        void OutPortByte(unsigned short port, unsigned char value)
        {
            __asm__ __volatile__("outb %0, %w1" : : "a"(value), "Nd"(port));
        }

        void OutPortWord(unsigned short port, unsigned short value)
        {
            __asm__ __volatile__("outw %0, %w1" : : "a"(value), "Nd"(port));
        }

        void OutPortDword(unsigned short port, unsigned int value)
        {
            __asm__ __volatile__("outl %0, %w1" : : "a"(value), "Nd"(port));
        }

        bool IsPrefix(unsigned char b)
        {
            return b == 0xF0 || b == 0xF2 || b == 0xF3 ||
                   b == 0x26 || b == 0x2E || b == 0x36 ||
                   b == 0x3E || b == 0x64 || b == 0x65 ||
                   b == 0x66 || b == 0x67;
        }

        struct IoInstruction
        {
            unsigned char Opcode;
            unsigned char Operand32;
            unsigned char Address32;
            unsigned char Repeat;
            unsigned char SegmentOverride;
            unsigned short Port;
        };
    }

    Vm86Bios::Vm86Bios()
        : m_MemoryFd(-1), m_LowMemory(MAP_FAILED),
          m_VgaMemory(MAP_FAILED), m_BiosMemory(MAP_FAILED),
          m_IoPermissionEnabled(false), m_Initialized(false)
    {
    }

    Vm86Bios::~Vm86Bios()
    {
        Shutdown();
    }

    bool Vm86Bios::Initialize()
    {
        if (m_Initialized)
            return true;

        //if (sizeof(void*) != 4 || geteuid() != 0)
        //    return false;

        m_MemoryFd = open("/dev/mem", O_RDWR | O_SYNC);
        if (m_MemoryFd < 0)
            return false;
        if (iopl(3) < 0)
            return false;
        m_IoPermissionEnabled = true;
        if (!MapMemory())
            return false;

        unsigned char* code = LowMemory(0x10000);
        code[0] = 0xCD;
        code[1] = 0x10;
        code[2] = 0xCD;
        code[3] = EXIT_INT;
        m_Initialized = true;
        return true;
    }

    void Vm86Bios::Shutdown()
    {
        m_Initialized = false;
        if (m_BiosMemory != MAP_FAILED) { munmap(m_BiosMemory, BIOS_SIZE); m_BiosMemory = MAP_FAILED; }
        if (m_VgaMemory != MAP_FAILED) { munmap(m_VgaMemory, VGA_SIZE); m_VgaMemory = MAP_FAILED; }
        if (m_LowMemory != MAP_FAILED) { munmap(m_LowMemory, LOW_MEMORY_SIZE); m_LowMemory = MAP_FAILED; }
        if (m_IoPermissionEnabled) { iopl(0); m_IoPermissionEnabled = false; }
        if (m_MemoryFd >= 0) { close(m_MemoryFd); m_MemoryFd = -1; }
    }

    bool Vm86Bios::MapMemory()
    {
        m_LowMemory = mmap64((void*)0, LOW_MEMORY_SIZE, PROT_READ | PROT_WRITE | PROT_EXEC,
                             MAP_SHARED | MAP_FIXED, m_MemoryFd, (off64_t)0);
        if (m_LowMemory == MAP_FAILED || m_LowMemory != (void*)0)
            return false;
        m_VgaMemory = mmap64((void*)VGA_BASE, VGA_SIZE, PROT_READ | PROT_WRITE,
                             MAP_SHARED | MAP_FIXED, m_MemoryFd, (off64_t)VGA_BASE);
        if (m_VgaMemory == MAP_FAILED)
            return false;
        m_BiosMemory = mmap64((void*)BIOS_BASE, BIOS_SIZE, PROT_READ | PROT_EXEC,
                              MAP_SHARED | MAP_FIXED, m_MemoryFd, (off64_t)BIOS_BASE);
        return m_BiosMemory != MAP_FAILED;
    }

    uint8_t* Vm86Bios::LowMemory(unsigned int address) const
    {
        if (m_LowMemory == MAP_FAILED || address >= LOW_MEMORY_SIZE)
            return 0;
        return (uint8_t*)m_LowMemory + address;
    }

    int Vm86Bios::GetMemoryFd() const { return m_MemoryFd; }
    bool Vm86Bios::IsInitialized() const { return m_Initialized; }

    bool Vm86Bios::ReadPhysical(unsigned int address, unsigned char* value) const
    {
        const unsigned char* p;
        if (address < LOW_MEMORY_SIZE)
            p = (const unsigned char*)m_LowMemory + address;
        else if (address >= VGA_BASE && address < VGA_BASE + VGA_SIZE)
            p = (const unsigned char*)m_VgaMemory + address - VGA_BASE;
        else if (address >= BIOS_BASE && address < BIOS_BASE + BIOS_SIZE)
            p = (const unsigned char*)m_BiosMemory + address - BIOS_BASE;
        else
            return false;
        *value = *p;
        return true;
    }

    bool Vm86Bios::WritePhysical(unsigned int address, unsigned char value)
    {
        unsigned char* p;
        if (address < LOW_MEMORY_SIZE)
            p = (unsigned char*)m_LowMemory + address;
        else if (address >= VGA_BASE && address < VGA_BASE + VGA_SIZE)
            p = (unsigned char*)m_VgaMemory + address - VGA_BASE;
        else
            return false;
        *p = value;
        return true;
    }

    bool Vm86Bios::ReadVm86Byte(unsigned int segment, unsigned int offset, unsigned char* value) const
    {
        unsigned int address = ((segment << 4) + (offset & 0xFFFF)) & 0xFFFFF;
        return ReadPhysical(address, value);
    }

    bool Vm86Bios::WriteVm86Word(unsigned int segment, unsigned int offset, unsigned int value)
    {
        unsigned int address = ((segment << 4) + (offset & 0xFFFF)) & 0xFFFFF;
        return WritePhysical(address, (unsigned char)value) &&
               WritePhysical((address + 1) & 0xFFFFF, (unsigned char)(value >> 8));
    }

    bool Vm86Bios::DispatchInterrupt(struct vm86_regs* regs, unsigned int intNumber)
    {
        unsigned char* vector = LowMemory(intNumber * 4);
        if (!vector)
            return false;
        unsigned int offset = Read16(vector);
        unsigned int segment = Read16(vector + 2);
        unsigned int flags = (unsigned int)regs->eflags & 0xFFFF;
        if (regs->eflags & VM86_VIF_MASK) flags |= VM86_IF_MASK; else flags &= ~VM86_IF_MASK;
        flags = (flags & ~0x3000U) | 0x3000U;
        if (!segment && !offset)
            return false;

        unsigned int sp = ((unsigned int)regs->esp - 2) & 0xFFFF;
        if (!WriteVm86Word(regs->ss, sp, flags)) return false;
        regs->esp = (regs->esp & 0xFFFF0000UL) | sp;
        sp = (sp - 2) & 0xFFFF;
        if (!WriteVm86Word(regs->ss, sp, regs->cs)) return false;
        regs->esp = (regs->esp & 0xFFFF0000UL) | sp;
        sp = (sp - 2) & 0xFFFF;
        if (!WriteVm86Word(regs->ss, sp, (unsigned int)regs->eip & 0xFFFF)) return false;
        regs->esp = (regs->esp & 0xFFFF0000UL) | sp;
        regs->cs = (unsigned short)segment;
        regs->eip = (regs->eip & 0xFFFF0000UL) | (offset & 0xFFFF);
        regs->eflags &= ~(VM86_TF_MASK | VM86_IF_MASK | VM86_AC_MASK | VM86_VIF_MASK);
        return true;
    }

    bool Vm86Bios::EmulateIo(struct vm86_regs* regs)
    {
        IoInstruction ins;
        unsigned int ip = (unsigned int)regs->eip & 0xFFFF;
        unsigned int cursor = ip;
        unsigned int prefixCount = 0;
        unsigned char b;
        memset(&ins, 0, sizeof(ins));
        ins.SegmentOverride = 0xFF;

        while (prefixCount < 14)
        {
            if (!ReadVm86Byte(regs->cs, cursor, &b)) return false;
            if (!IsPrefix(b)) break;
            if (b == 0x66) ins.Operand32 = 1;
            else if (b == 0x67) ins.Address32 = 1;
            else if (b == 0xF2 || b == 0xF3) ins.Repeat = b;
            else if (b == 0x26) ins.SegmentOverride = 0;
            else if (b == 0x2E) ins.SegmentOverride = 1;
            else if (b == 0x36) ins.SegmentOverride = 2;
            else if (b == 0x3E) ins.SegmentOverride = 3;
            else if (b == 0x64) ins.SegmentOverride = 4;
            else if (b == 0x65) ins.SegmentOverride = 5;
            cursor = (cursor + 1) & 0xFFFF;
            ++prefixCount;
        }

        if (!ReadVm86Byte(regs->cs, cursor, &ins.Opcode)) return false;
        if (!((ins.Opcode >= 0xE4 && ins.Opcode <= 0xE7) ||
              (ins.Opcode >= 0xEC && ins.Opcode <= 0xEF) ||
              (ins.Opcode >= 0x6C && ins.Opcode <= 0x6F))) return false;
        cursor = (cursor + 1) & 0xFFFF;

        if (ins.Opcode >= 0xE4 && ins.Opcode <= 0xE7)
        {
            if (!ReadVm86Byte(regs->cs, cursor, &b)) return false;
            ins.Port = b;
            cursor = (cursor + 1) & 0xFFFF;
        }
        else
            ins.Port = (unsigned short)regs->edx;

        regs->eip = (regs->eip & 0xFFFF0000UL) | cursor;

        unsigned int width = (ins.Opcode == 0xE4 || ins.Opcode == 0xE6 ||
                              ins.Opcode == 0xEC || ins.Opcode == 0xEE ||
                              ins.Opcode == 0x6C || ins.Opcode == 0x6E) ? 1 :
                             (ins.Operand32 ? 4 : 2);
        bool input = ins.Opcode == 0xE4 || ins.Opcode == 0xE5 ||
                     ins.Opcode == 0xEC || ins.Opcode == 0xED ||
                     ins.Opcode == 0x6C || ins.Opcode == 0x6D;

        if (ins.Opcode < 0x6C || ins.Opcode > 0x6F)
        {
            if (input)
            {
                unsigned int value = width == 1 ? InPortByte(ins.Port) :
                                     width == 2 ? InPortWord(ins.Port) : InPortDword(ins.Port);
                if (width == 1) regs->eax = (regs->eax & 0xFFFFFF00UL) | value;
                else if (width == 2) regs->eax = (regs->eax & 0xFFFF0000UL) | value;
                else regs->eax = value;
            }
            else
            {
                unsigned int value = (unsigned int)regs->eax;
                if (width == 1) OutPortByte(ins.Port, (unsigned char)value);
                else if (width == 2) OutPortWord(ins.Port, (unsigned short)value);
                else OutPortDword(ins.Port, value);
            }
            return true;
        }

        bool address32 = ins.Address32 != 0;
        unsigned int count = ins.Repeat ?
            (address32 ? (unsigned int)regs->ecx : (unsigned int)regs->ecx & 0xFFFF) : 1;
        if (count > MAX_STRING_IO) return false;

        unsigned int index = input ? (unsigned int)regs->edi : (unsigned int)regs->esi;
        if (!address32) index &= 0xFFFF;
        unsigned int segment = input ? regs->es : regs->ds;
        if (!input && ins.SegmentOverride != 0xFF)
        {
            switch (ins.SegmentOverride)
            {
                case 0: segment = regs->es; break;
                case 1: segment = regs->cs; break;
                case 2: segment = regs->ss; break;
                case 3: segment = regs->ds; break;
                case 4: segment = regs->fs; break;
                case 5: segment = regs->gs; break;
            }
        }

        int delta = (regs->eflags & VM86_DF_MASK) ? -(int)width : (int)width;
        for (unsigned int i = 0; i < count; ++i)
        {
            unsigned int address = ((segment << 4) + index) & 0xFFFFF;
            unsigned int value = 0;
            if (input)
            {
                value = width == 1 ? InPortByte(ins.Port) :
                        width == 2 ? InPortWord(ins.Port) : InPortDword(ins.Port);
                for (unsigned int j = 0; j < width; ++j)
                    if (!WritePhysical((address + j) & 0xFFFFF, (unsigned char)(value >> (j * 8)))) return false;
            }
            else
            {
                for (unsigned int j = 0; j < width; ++j)
                {
                    unsigned char byteValue;
                    if (!ReadPhysical((address + j) & 0xFFFFF, &byteValue)) return false;
                    value |= (unsigned int)byteValue << (j * 8);
                }
                if (width == 1) OutPortByte(ins.Port, (unsigned char)value);
                else if (width == 2) OutPortWord(ins.Port, (unsigned short)value);
                else OutPortDword(ins.Port, value);
            }
            index = (unsigned int)(index + delta);
        }

        if (address32)
        {
            if (input) regs->edi = index; else regs->esi = index;
        }
        else
        {
            if (input) regs->edi = (regs->edi & 0xFFFF0000UL) | (index & 0xFFFF);
            else regs->esi = (regs->esi & 0xFFFF0000UL) | (index & 0xFFFF);
        }
        if (ins.Repeat)
        {
            if (address32) regs->ecx = 0;
            else regs->ecx &= 0xFFFF0000UL;
        }
        return true;
    }

    bool Vm86Bios::Call(uint16_t ax, uint16_t bx, uint16_t cx, uint16_t dx,
                        uint16_t es, uint16_t di, struct vm86_regs* result)
    {
        if (!m_Initialized)
            return false;

        struct vm86plus_struct vm;
        memset(&vm, 0, sizeof(vm));
        vm.regs.eax = ax;
        vm.regs.ebx = bx;
        vm.regs.ecx = cx;
        vm.regs.edx = dx;
        vm.regs.edi = di;
        vm.regs.cs = CODE_SEG;
        vm.regs.eip = 0;
        vm.regs.ss = STACK_SEG;
        vm.regs.esp = 0xFFF0;
        vm.regs.ds = 0;
        vm.regs.es = es;
        vm.regs.fs = 0;
        vm.regs.gs = 0;
        vm.regs.eflags = 0x202;
        vm.cpu_type = CPU_486;
        vm.int_revectored.__map[7] = (1UL << 31);

        for (unsigned int i = 0; i < MAX_DISPATCHES; ++i)
        {
            long ret = syscall(__NR_vm86, VM86_ENTER, &vm);
            if (ret == -1)
                return false;
            unsigned int type = VM86_TYPE(ret);
            unsigned int argument = VM86_ARG(ret);
            if (type == VM86_INTx)
            {
                if (argument == EXIT_INT)
                {
                    if (result) *result = vm.regs;
                    return true;
                }
                if (!DispatchInterrupt(&vm.regs, argument)) return false;
                continue;
            }
            if (type == VM86_UNKNOWN)
            {
                if (EmulateIo(&vm.regs)) continue;
                return false;
            }
            return false;
        }
        return false;
    }
}
