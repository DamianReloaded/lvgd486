#pragma once
#include <stddef.h>
#include <stdint.h>

namespace vgdnes
{
    typedef bool (*IoReadHandler)(void* context, uint16_t address, uint8_t& value);
    typedef bool (*IoWriteHandler)(void* context, uint16_t address, uint8_t value);

    enum { PagePenalty = 2 };

    enum CpuMode
    {
        Implied, Accumulator, Immediate, ZeroPage, ZeroPageX, ZeroPageY,
        Relative, Absolute, AbsoluteX, AbsoluteY, Indirect, IndirectX, IndirectY
    };

    enum CpuOp
    {
        ADC, AND, ASL, BCC, BCS, BEQ, BIT, BMI, BNE, BPL, BRK, BVC, BVS,
        CLC, CLD, CLI, CLV, CMP, CPX, CPY, DEC, DEX, DEY, EOR, INC, INX,
        INY, JMP, JSR, LDA, LDX, LDY, LSR, NOP, ORA, PHA, PHP, PLA, PLP,
        ROL, ROR, RTI, RTS, SBC, SEC, SED, SEI, STA, STX, STY, TAX, TAY,
        TSX, TXA, TXS, TYA
    };

    enum CpuFlag
    {
        Carry = 0x01, Zero = 0x02, InterruptDisable = 0x04,
        Decimal = 0x08, Break = 0x10, Unused = 0x20,
        Overflow = 0x40, Negative = 0x80
    };

}
