#pragma once

#include "Types.hpp"

namespace vgdnes
{

class Bus;

class Cpu6502
{
public:
    Cpu6502();

    void ConnectBus(Bus* bus);

    void Reset();
    void Clock();

    void IRQ();
    void NMI();

    bool IsComplete() const;
    Byte GetCyclesRemaining() const;

    Byte A() const;
    Byte X() const;
    Byte Y() const;
    Byte SP() const;
    Word PC() const;
    Byte Status() const;

    enum StatusFlag
    {
        FlagCarry = 1 << 0,
        FlagZero = 1 << 1,
        FlagInterruptDisable = 1 << 2,
        FlagDecimal = 1 << 3,
        FlagBreak = 1 << 4,
        FlagUnused = 1 << 5,
        FlagOverflow = 1 << 6,
        FlagNegative = 1 << 7
    };
private:

    Byte Read(Word address);
    void Write(Word address, Byte data);

    Byte Fetch();

    Word AddressImmediate();
    Word AddressZeroPage();
    Word AddressZeroPageX();
    Word AddressZeroPageY();
    Word AddressRelative();
    Word AddressAbsolute();
    Word AddressAbsoluteX();
    Word AddressAbsoluteY();
    Word AddressIndirect();
    Word AddressIndirectX();
    Word AddressIndirectY();

    void SetFlag(StatusFlag flag, bool value);
    bool GetFlag(StatusFlag flag) const;
    void SetZeroNegative(Byte value);
    void Push(Byte value);
    Byte Pop();
    void Branch(bool condition);

    Byte m_Accumulator;
    Byte m_X;
    Byte m_Y;
    Byte m_StackPointer;
    Word m_ProgramCounter;
    Byte m_Status;

    Byte m_Opcode;
    Byte m_CyclesRemaining;
    Byte m_Fetched;

    Word m_AddressAbsolute;
    Word m_AddressRelative;

    Bus* m_pBus;
};

}