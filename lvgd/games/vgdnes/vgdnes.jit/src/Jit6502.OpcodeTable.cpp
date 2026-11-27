#include "Jit6502.hpp"
#include <string.h>
#include <stdlib.h>

namespace vgdnes
{

#define SET(opcodeValue, operationValue, modeValue, cycleCount) \
    do \
    { \
        m_OpcodeTable[opcodeValue].operation = operationValue; \
        m_OpcodeTable[opcodeValue].mode = modeValue; \
        m_OpcodeTable[opcodeValue].cycles = cycleCount; \
        m_OpcodeTable[opcodeValue].flags = 0; \
    } while(0)

#define READ(opcodeValue, operationValue, modeValue, cycleCount) \
    do \
    { \
        m_OpcodeTable[opcodeValue].operation = operationValue; \
        m_OpcodeTable[opcodeValue].mode = modeValue; \
        m_OpcodeTable[opcodeValue].cycles = cycleCount; \
        m_OpcodeTable[opcodeValue].flags = PagePenalty; \
    } while(0)

void Jit6502::InitializeOpcodeTable()
{
    for(unsigned int i = 0; i < 256; ++i)
    {
        m_OpcodeTable[i].operation = NOP;
        m_OpcodeTable[i].mode = Implied;
        m_OpcodeTable[i].cycles = 2;
        m_OpcodeTable[i].flags = 0;
    }

    // Logical operations.

    SET(0x01, ORA, IndirectX, 6);
    SET(0x05, ORA, ZeroPage, 3);
    SET(0x09, ORA, Immediate, 2);
    SET(0x0D, ORA, Absolute, 4);
    READ(0x11, ORA, IndirectY, 5);
    SET(0x15, ORA, ZeroPageX, 4);
    READ(0x19, ORA, AbsoluteY, 4);
    READ(0x1D, ORA, AbsoluteX, 4);

    SET(0x21, AND, IndirectX, 6);
    SET(0x25, AND, ZeroPage, 3);
    SET(0x29, AND, Immediate, 2);
    SET(0x2D, AND, Absolute, 4);
    READ(0x31, AND, IndirectY, 5);
    SET(0x35, AND, ZeroPageX, 4);
    READ(0x39, AND, AbsoluteY, 4);
    READ(0x3D, AND, AbsoluteX, 4);

    SET(0x41, EOR, IndirectX, 6);
    SET(0x45, EOR, ZeroPage, 3);
    SET(0x49, EOR, Immediate, 2);
    SET(0x4D, EOR, Absolute, 4);
    READ(0x51, EOR, IndirectY, 5);
    SET(0x55, EOR, ZeroPageX, 4);
    READ(0x59, EOR, AbsoluteY, 4);
    READ(0x5D, EOR, AbsoluteX, 4);

    // Arithmetic.

    SET(0x61, ADC, IndirectX, 6);
    SET(0x65, ADC, ZeroPage, 3);
    SET(0x69, ADC, Immediate, 2);
    SET(0x6D, ADC, Absolute, 4);
    READ(0x71, ADC, IndirectY, 5);
    SET(0x75, ADC, ZeroPageX, 4);
    READ(0x79, ADC, AbsoluteY, 4);
    READ(0x7D, ADC, AbsoluteX, 4);

    SET(0xE1, SBC, IndirectX, 6);
    SET(0xE5, SBC, ZeroPage, 3);
    SET(0xE9, SBC, Immediate, 2);
    SET(0xED, SBC, Absolute, 4);
    READ(0xF1, SBC, IndirectY, 5);
    SET(0xF5, SBC, ZeroPageX, 4);
    READ(0xF9, SBC, AbsoluteY, 4);
    READ(0xFD, SBC, AbsoluteX, 4);

    // Loads.

    SET(0xA1, LDA, IndirectX, 6);
    SET(0xA5, LDA, ZeroPage, 3);
    SET(0xA9, LDA, Immediate, 2);
    SET(0xAD, LDA, Absolute, 4);
    READ(0xB1, LDA, IndirectY, 5);
    SET(0xB5, LDA, ZeroPageX, 4);
    READ(0xB9, LDA, AbsoluteY, 4);
    READ(0xBD, LDA, AbsoluteX, 4);

    SET(0xA2, LDX, Immediate, 2);
    SET(0xA6, LDX, ZeroPage, 3);
    SET(0xAE, LDX, Absolute, 4);
    SET(0xB6, LDX, ZeroPageY, 4);
    READ(0xBE, LDX, AbsoluteY, 4);

    SET(0xA0, LDY, Immediate, 2);
    SET(0xA4, LDY, ZeroPage, 3);
    SET(0xAC, LDY, Absolute, 4);
    SET(0xB4, LDY, ZeroPageX, 4);
    READ(0xBC, LDY, AbsoluteX, 4);

    // Stores.

    SET(0x81, STA, IndirectX, 6);
    SET(0x85, STA, ZeroPage, 3);
    SET(0x8D, STA, Absolute, 4);
    SET(0x91, STA, IndirectY, 6);
    SET(0x95, STA, ZeroPageX, 4);
    SET(0x99, STA, AbsoluteY, 5);
    SET(0x9D, STA, AbsoluteX, 5);

    SET(0x86, STX, ZeroPage, 3);
    SET(0x8E, STX, Absolute, 4);
    SET(0x96, STX, ZeroPageY, 4);

    SET(0x84, STY, ZeroPage, 3);
    SET(0x8C, STY, Absolute, 4);
    SET(0x94, STY, ZeroPageX, 4);

    // Comparisons.

    SET(0xC1, CMP, IndirectX, 6);
    SET(0xC5, CMP, ZeroPage, 3);
    SET(0xC9, CMP, Immediate, 2);
    SET(0xCD, CMP, Absolute, 4);
    READ(0xD1, CMP, IndirectY, 5);
    SET(0xD5, CMP, ZeroPageX, 4);
    READ(0xD9, CMP, AbsoluteY, 4);
    READ(0xDD, CMP, AbsoluteX, 4);

    SET(0xE0, CPX, Immediate, 2);
    SET(0xE4, CPX, ZeroPage, 3);
    SET(0xEC, CPX, Absolute, 4);

    SET(0xC0, CPY, Immediate, 2);
    SET(0xC4, CPY, ZeroPage, 3);
    SET(0xCC, CPY, Absolute, 4);

    // Shifts and rotates.

    SET(0x0A, ASL, Accumulator, 2);
    SET(0x06, ASL, ZeroPage, 5);
    SET(0x16, ASL, ZeroPageX, 6);
    SET(0x0E, ASL, Absolute, 6);
    SET(0x1E, ASL, AbsoluteX, 7);

    SET(0x4A, LSR, Accumulator, 2);
    SET(0x46, LSR, ZeroPage, 5);
    SET(0x56, LSR, ZeroPageX, 6);
    SET(0x4E, LSR, Absolute, 6);
    SET(0x5E, LSR, AbsoluteX, 7);

    SET(0x2A, ROL, Accumulator, 2);
    SET(0x26, ROL, ZeroPage, 5);
    SET(0x36, ROL, ZeroPageX, 6);
    SET(0x2E, ROL, Absolute, 6);
    SET(0x3E, ROL, AbsoluteX, 7);

    SET(0x6A, ROR, Accumulator, 2);
    SET(0x66, ROR, ZeroPage, 5);
    SET(0x76, ROR, ZeroPageX, 6);
    SET(0x6E, ROR, Absolute, 6);
    SET(0x7E, ROR, AbsoluteX, 7);

    // Increment and decrement.

    SET(0xE6, INC, ZeroPage, 5);
    SET(0xF6, INC, ZeroPageX, 6);
    SET(0xEE, INC, Absolute, 6);
    SET(0xFE, INC, AbsoluteX, 7);

    SET(0xC6, DEC, ZeroPage, 5);
    SET(0xD6, DEC, ZeroPageX, 6);
    SET(0xCE, DEC, Absolute, 6);
    SET(0xDE, DEC, AbsoluteX, 7);

    SET(0xE8, INX, Implied, 2);
    SET(0xC8, INY, Implied, 2);
    SET(0xCA, DEX, Implied, 2);
    SET(0x88, DEY, Implied, 2);

    // Branches.

    SET(0x10, BPL, Relative, 2);
    SET(0x30, BMI, Relative, 2);
    SET(0x50, BVC, Relative, 2);
    SET(0x70, BVS, Relative, 2);
    SET(0x90, BCC, Relative, 2);
    SET(0xB0, BCS, Relative, 2);
    SET(0xD0, BNE, Relative, 2);
    SET(0xF0, BEQ, Relative, 2);

    // Jumps, calls and returns.

    SET(0x4C, JMP, Absolute, 3);
    SET(0x6C, JMP, Indirect, 5);
    SET(0x20, JSR, Absolute, 6);
    SET(0x60, RTS, Implied, 6);
    SET(0x40, RTI, Implied, 6);

    // Stack.

    SET(0x48, PHA, Implied, 3);
    SET(0x08, PHP, Implied, 3);
    SET(0x68, PLA, Implied, 4);
    SET(0x28, PLP, Implied, 4);

    // Bit test.

    SET(0x24, BIT, ZeroPage, 3);
    SET(0x2C, BIT, Absolute, 4);

    // Transfers.

    SET(0xAA, TAX, Implied, 2);
    SET(0xA8, TAY, Implied, 2);
    SET(0xBA, TSX, Implied, 2);
    SET(0x8A, TXA, Implied, 2);
    SET(0x9A, TXS, Implied, 2);
    SET(0x98, TYA, Implied, 2);

    // Flag instructions.

    SET(0x18, CLC, Implied, 2);
    SET(0x38, SEC, Implied, 2);
    SET(0x58, CLI, Implied, 2);
    SET(0x78, SEI, Implied, 2);
    SET(0xB8, CLV, Implied, 2);
    SET(0xD8, CLD, Implied, 2);
    SET(0xF8, SED, Implied, 2);

    // BRK and official NOP.

    SET(0x00, BRK, Implied, 7);
    SET(0xEA, NOP, Implied, 2);

    // Unofficial NOPs.

    SET(0x1A, NOP, Implied, 2);
    SET(0x3A, NOP, Implied, 2);
    SET(0x5A, NOP, Implied, 2);
    SET(0x7A, NOP, Implied, 2);
    SET(0xDA, NOP, Implied, 2);
    SET(0xFA, NOP, Implied, 2);

    SET(0x80, NOP, Immediate, 2);
    SET(0x82, NOP, Immediate, 2);
    SET(0x89, NOP, Immediate, 2);
    SET(0xC2, NOP, Immediate, 2);
    SET(0xE2, NOP, Immediate, 2);

    SET(0x04, NOP, ZeroPage, 3);
    SET(0x44, NOP, ZeroPage, 3);
    SET(0x64, NOP, ZeroPage, 3);

    SET(0x0C, NOP, Absolute, 4);

    SET(0x14, NOP, ZeroPageX, 4);
    SET(0x34, NOP, ZeroPageX, 4);
    SET(0x54, NOP, ZeroPageX, 4);
    SET(0x74, NOP, ZeroPageX, 4);
    SET(0xD4, NOP, ZeroPageX, 4);
    SET(0xF4, NOP, ZeroPageX, 4);

    READ(0x1C, NOP, AbsoluteX, 4);
    READ(0x3C, NOP, AbsoluteX, 4);
    READ(0x5C, NOP, AbsoluteX, 4);
    READ(0x7C, NOP, AbsoluteX, 4);
    READ(0xDC, NOP, AbsoluteX, 4);
    READ(0xFC, NOP, AbsoluteX, 4);
}

#undef SET
#undef READ

}