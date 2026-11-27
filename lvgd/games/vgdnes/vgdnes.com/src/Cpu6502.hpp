#pragma once
#include <stddef.h>
#include <stdint.h>

namespace vgdnes
{

typedef bool (*IoReadHandler)(void* context, uint16_t address, uint8_t& value);
typedef bool (*IoWriteHandler)(void* context, uint16_t address, uint8_t value);

class Cpu6502
{
    enum Mode
    {
        Implied, Accumulator, Immediate, ZeroPage, ZeroPageX, ZeroPageY,
        Relative, Absolute, AbsoluteX, AbsoluteY, Indirect, IndirectX, IndirectY
    };

    enum Op
    {
        ADC, AND, ASL, BCC, BCS, BEQ, BIT, BMI, BNE, BPL, BRK, BVC, BVS,
        CLC, CLD, CLI, CLV, CMP, CPX, CPY, DEC, DEX, DEY, EOR, INC, INX,
        INY, JMP, JSR, LDA, LDX, LDY, LSR, NOP, ORA, PHA, PHP, PLA, PLP,
        ROL, ROR, RTI, RTS, SBC, SEC, SED, SEI, STA, STX, STY, TAX, TAY,
        TSX, TXA, TXS, TYA
    };

    enum { PagePenalty = 2 };

    typedef void (*Handler)(Cpu6502*);
    static Handler m_Dispatch[256];

    static bool m_TableReady;

    uint8_t m_Memory[65536];
    uint8_t m_A, m_X, m_Y, m_SP, m_P, m_Opcode, m_Cycles;
    uint16_t m_PC, m_Address, m_Relative;

    void* m_IoContext;
    IoReadHandler m_IoReadHandler;
    IoWriteHandler m_IoWriteHandler;
    
    uint16_t  m_InstructionPC;
 
    bool m_NmiPending;

    uint8_t ReadData(uint16_t address) const;
    void WriteData(uint16_t address, uint8_t value);

    static void InitializeTable();

    template<Op operation, Mode mode, uint8_t cycles, uint8_t flags>
    static void ExecuteSpecialized(Cpu6502* cpu);

    uint8_t Fetch();
    void Push(uint8_t value);
    uint8_t Pop();
    void SetZN(uint8_t value);
    void SetFlag(uint8_t flag, bool value);
    bool GetFlag(uint8_t flag) const;
    void Branch(bool condition);

public:
    typedef void (*CycleHandler)(void* context);

    uint16_t GetInstructionPC() const
    {
        return m_InstructionPC;
    }

    enum Flag
    {
        Carry = 0x01, Zero = 0x02, InterruptDisable = 0x04,
        Decimal = 0x08, Break = 0x10, Unused = 0x20,
        Overflow = 0x40, Negative = 0x80
    };

    Cpu6502();
    void Reset();
    void Clock();
    void Run(uint32_t cycles, void* context, CycleHandler cycleHandler);
    void IRQ();
    void NMI();
    void ExecuteNMI();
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
};

}