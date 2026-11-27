#pragma once

#include <stddef.h>
#include <stdint.h>

namespace vgdnes
{

typedef bool (*IoReadHandler)(void* context, uint16_t address, uint8_t& value);
typedef bool (*IoWriteHandler)(void* context, uint16_t address, uint8_t value);

struct Cpu6502NativeState
{
    uint8_t* memory;
    uint32_t pc;
    uint8_t a;
    uint8_t x;
    uint8_t y;
    uint8_t sp;
    uint8_t p;
    uint8_t cycles;
    void* ioContext;
    IoReadHandler ioReadHandler;
    IoWriteHandler ioWriteHandler;
    bool* irqPending;
    bool* nmiPending;
};

static_assert(sizeof(void*) == 4, "Native CPU requires a 32-bit target");
static_assert(offsetof(Cpu6502NativeState, memory) == 0, "Native state layout mismatch");
static_assert(offsetof(Cpu6502NativeState, pc) == 4, "Native state layout mismatch");
static_assert(offsetof(Cpu6502NativeState, a) == 8, "Native state layout mismatch");
static_assert(offsetof(Cpu6502NativeState, x) == 9, "Native state layout mismatch");
static_assert(offsetof(Cpu6502NativeState, y) == 10, "Native state layout mismatch");
static_assert(offsetof(Cpu6502NativeState, sp) == 11, "Native state layout mismatch");
static_assert(offsetof(Cpu6502NativeState, p) == 12, "Native state layout mismatch");
static_assert(offsetof(Cpu6502NativeState, cycles) == 13, "Native state layout mismatch");
static_assert(offsetof(Cpu6502NativeState, ioContext) == 16, "Native state layout mismatch");
static_assert(offsetof(Cpu6502NativeState, ioReadHandler) == 20, "Native state layout mismatch");
static_assert(offsetof(Cpu6502NativeState, ioWriteHandler) == 24, "Native state layout mismatch");
static_assert(offsetof(Cpu6502NativeState, irqPending) == 28, "Native state layout mismatch");
static_assert(offsetof(Cpu6502NativeState, nmiPending) == 32, "Native state layout mismatch");
static_assert(sizeof(Cpu6502NativeState) == 36, "Native state size mismatch");

extern "C" void Cpu6502NativeExecute(Cpu6502NativeState* state, uint32_t cycles);

class Cpu6502
{
public:
    enum Flag
    {
        Carry = 0x01,
        Zero = 0x02,
        InterruptDisable = 0x04,
        Decimal = 0x08,
        Break = 0x10,
        Unused = 0x20,
        Overflow = 0x40,
        Negative = 0x80
    };

    Cpu6502();

    void Reset();
    void Run(uint32_t cycles);
    void RunNative(uint32_t cycles);

    void Clock();

    void IRQ();
    void NMI();

    void Load(uint16_t address, const uint8_t* data, size_t size);
    void SetPC(uint16_t address);
    void SetVector(uint16_t address, uint16_t target);
    void ClearMemory(uint8_t value = 0);

    bool IsComplete() const;
    bool IsRunning() const;

    uint8_t GetCyclesRemaining() const;
    uint8_t A() const;
    uint8_t X() const;
    uint8_t Y() const;
    uint8_t SP() const;
    uint16_t PC() const;
    uint8_t Status() const;

    uint8_t Read(uint16_t address) const;
    void Write(uint16_t address, uint8_t value);

    uint8_t* Memory();
    const uint8_t* Memory() const;

    void SetIoHandlers(void* context, IoReadHandler readHandler, IoWriteHandler writeHandler);

private:
    uint8_t m_Memory[65536];

    uint8_t m_A;
    uint8_t m_X;
    uint8_t m_Y;
    uint8_t m_SP;
    uint8_t m_P;
    uint8_t m_Opcode;
    uint8_t m_Cycles;

    uint16_t m_PC;
    uint16_t m_Address;
    uint16_t m_Relative;
    uint16_t m_InstructionPC;

    bool m_IrqPending;
    bool m_NmiPending;

    void* m_IoContext;
    IoReadHandler m_IoReadHandler;
    IoWriteHandler m_IoWriteHandler;

    uint8_t ReadData(uint16_t address) const;
    void WriteData(uint16_t address, uint8_t value);
};

}