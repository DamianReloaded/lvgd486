#include "Cpu6502.hpp"
#include "Bus.hpp"

namespace vgdnes
{

namespace
{

enum Operation
{
    OpADC, OpAND, OpASL, OpBCC, OpBCS, OpBEQ, OpBIT,
    OpBMI, OpBNE, OpBPL, OpBRK, OpBVC, OpBVS,
    OpCLC, OpCLD, OpCLI, OpCLV, OpCMP, OpCPX, OpCPY,
    OpDEC, OpDEX, OpDEY, OpEOR, OpINC, OpINX, OpINY,
    OpJMP, OpJSR, OpLDA, OpLDX, OpLDY, OpLSR, OpNOP,
    OpORA, OpPHA, OpPHP, OpPLA, OpPLP, OpROL, OpROR,
    OpRTI, OpRTS, OpSBC, OpSEC, OpSED, OpSEI,
    OpSTA, OpSTX, OpSTY, OpTAX, OpTAY, OpTSX,
    OpTXA, OpTXS, OpTYA
};

enum AddressMode
{
    ModeImplied, ModeAccumulator, ModeImmediate,
    ModeZeroPage, ModeZeroPageX, ModeZeroPageY,
    ModeRelative, ModeAbsolute, ModeAbsoluteX,
    ModeAbsoluteY, ModeIndirect, ModeIndirectX,
    ModeIndirectY
};

enum InstructionFlags
{
    InstructionNeedsRead = 1,
    InstructionPagePenalty = 2
};

struct Instruction
{
    Operation operation;
    AddressMode mode;
    Byte cycles;
    Byte flags;
};

static Instruction InstructionTable[256];
static Byte ZeroNegativeTable[256];
static bool TablesInitialized = false;

static void InitializeTables()
{
    int i;

    if (TablesInitialized)
        return;

    for (i = 0; i < 256; ++i)
    {
        InstructionTable[i].operation = OpNOP;
        InstructionTable[i].mode = ModeImplied;
        InstructionTable[i].cycles = 2;
        InstructionTable[i].flags = 0;

        ZeroNegativeTable[i] = (Byte)(
            (i == 0 ? Cpu6502::FlagZero : 0) |
            (i & Cpu6502::FlagNegative));
    }

#define SET(opcode, operationValue, addressModeValue, cycleCount) \
    InstructionTable[opcode].operation = operationValue; \
    InstructionTable[opcode].mode = addressModeValue; \
    InstructionTable[opcode].cycles = cycleCount;

#define SETR(opcode, operationValue, addressModeValue, cycleCount) \
    SET(opcode, operationValue, addressModeValue, cycleCount)

#define SETRP(opcode, operationValue, addressModeValue, cycleCount) \
    SET(opcode, operationValue, addressModeValue, cycleCount) \
    InstructionTable[opcode].flags |= InstructionPagePenalty;

#define SETP(code, op, mode, cycles) \
    SET(code, op, mode, cycles) \
    InstructionTable[code].flags |= InstructionPagePenalty;

    // ADC
    SETR(0x69,OpADC,ModeImmediate,2)
    SETR(0x65,OpADC,ModeZeroPage,3)
    SETR(0x75,OpADC,ModeZeroPageX,4)
    SETR(0x6D,OpADC,ModeAbsolute,4)
    SETRP(0x7D,OpADC,ModeAbsoluteX,4)
    SETRP(0x79,OpADC,ModeAbsoluteY,4)
    SETR(0x61,OpADC,ModeIndirectX,6)
    SETRP(0x71,OpADC,ModeIndirectY,5)

    // AND
    SETR(0x29,OpAND,ModeImmediate,2)
    SETR(0x25,OpAND,ModeZeroPage,3)
    SETR(0x35,OpAND,ModeZeroPageX,4)
    SETR(0x2D,OpAND,ModeAbsolute,4)
    SETRP(0x3D,OpAND,ModeAbsoluteX,4)
    SETRP(0x39,OpAND,ModeAbsoluteY,4)
    SETR(0x21,OpAND,ModeIndirectX,6)
    SETRP(0x31,OpAND,ModeIndirectY,5)

    // ASL
    SET(0x0A,OpASL,ModeAccumulator,2)
    SETR(0x06,OpASL,ModeZeroPage,5)
    SETR(0x16,OpASL,ModeZeroPageX,6)
    SETR(0x0E,OpASL,ModeAbsolute,6)
    SETR(0x1E,OpASL,ModeAbsoluteX,7)

    // Branches
    SET(0x90,OpBCC,ModeRelative,2)
    SET(0xB0,OpBCS,ModeRelative,2)
    SET(0xF0,OpBEQ,ModeRelative,2)
    SET(0x30,OpBMI,ModeRelative,2)
    SET(0xD0,OpBNE,ModeRelative,2)
    SET(0x10,OpBPL,ModeRelative,2)
    SET(0x50,OpBVC,ModeRelative,2)
    SET(0x70,OpBVS,ModeRelative,2)

    // BIT
    SETR(0x24,OpBIT,ModeZeroPage,3)
    SETR(0x2C,OpBIT,ModeAbsolute,4)

    // BRK and flags
    SET(0x00,OpBRK,ModeImplied,7)
    SET(0x18,OpCLC,ModeImplied,2)
    SET(0xD8,OpCLD,ModeImplied,2)
    SET(0x58,OpCLI,ModeImplied,2)
    SET(0xB8,OpCLV,ModeImplied,2)

    // CMP
    SETR(0xC9,OpCMP,ModeImmediate,2)
    SETR(0xC5,OpCMP,ModeZeroPage,3)
    SETR(0xD5,OpCMP,ModeZeroPageX,4)
    SETR(0xCD,OpCMP,ModeAbsolute,4)
    SETRP(0xDD,OpCMP,ModeAbsoluteX,4)
    SETRP(0xD9,OpCMP,ModeAbsoluteY,4)
    SETR(0xC1,OpCMP,ModeIndirectX,6)
    SETRP(0xD1,OpCMP,ModeIndirectY,5)

    // CPX and CPY
    SETR(0xE0,OpCPX,ModeImmediate,2)
    SETR(0xE4,OpCPX,ModeZeroPage,3)
    SETR(0xEC,OpCPX,ModeAbsolute,4)
    SETR(0xC0,OpCPY,ModeImmediate,2)
    SETR(0xC4,OpCPY,ModeZeroPage,3)
    SETR(0xCC,OpCPY,ModeAbsolute,4)

    // DEC, DEX, DEY
    SETR(0xC6,OpDEC,ModeZeroPage,5)
    SETR(0xD6,OpDEC,ModeZeroPageX,6)
    SETR(0xCE,OpDEC,ModeAbsolute,6)
    SETR(0xDE,OpDEC,ModeAbsoluteX,7)
    SET(0xCA,OpDEX,ModeImplied,2)
    SET(0x88,OpDEY,ModeImplied,2)

    // EOR
    SETR(0x49,OpEOR,ModeImmediate,2)
    SETR(0x45,OpEOR,ModeZeroPage,3)
    SETR(0x55,OpEOR,ModeZeroPageX,4)
    SETR(0x4D,OpEOR,ModeAbsolute,4)
    SETRP(0x5D,OpEOR,ModeAbsoluteX,4)
    SETRP(0x59,OpEOR,ModeAbsoluteY,4)
    SETR(0x41,OpEOR,ModeIndirectX,6)
    SETRP(0x51,OpEOR,ModeIndirectY,5)

    // INC, INX, INY
    SETR(0xE6,OpINC,ModeZeroPage,5)
    SETR(0xF6,OpINC,ModeZeroPageX,6)
    SETR(0xEE,OpINC,ModeAbsolute,6)
    SETR(0xFE,OpINC,ModeAbsoluteX,7)
    SET(0xE8,OpINX,ModeImplied,2)
    SET(0xC8,OpINY,ModeImplied,2)

    // JMP and JSR
    SET(0x4C,OpJMP,ModeAbsolute,3)
    SET(0x6C,OpJMP,ModeIndirect,5)
    SET(0x20,OpJSR,ModeAbsolute,6)

    // LDA
    SETR(0xA9,OpLDA,ModeImmediate,2)
    SETR(0xA5,OpLDA,ModeZeroPage,3)
    SETR(0xB5,OpLDA,ModeZeroPageX,4)
    SETR(0xAD,OpLDA,ModeAbsolute,4)
    SETRP(0xBD,OpLDA,ModeAbsoluteX,4)
    SETRP(0xB9,OpLDA,ModeAbsoluteY,4)
    SETR(0xA1,OpLDA,ModeIndirectX,6)
    SETRP(0xB1,OpLDA,ModeIndirectY,5)

    // LDX
    SETR(0xA2,OpLDX,ModeImmediate,2)
    SETR(0xA6,OpLDX,ModeZeroPage,3)
    SETR(0xB6,OpLDX,ModeZeroPageY,4)
    SETR(0xAE,OpLDX,ModeAbsolute,4)
    SETRP(0xBE,OpLDX,ModeAbsoluteY,4)

    // LDY
    SETR(0xA0,OpLDY,ModeImmediate,2)
    SETR(0xA4,OpLDY,ModeZeroPage,3)
    SETR(0xB4,OpLDY,ModeZeroPageX,4)
    SETR(0xAC,OpLDY,ModeAbsolute,4)
    SETRP(0xBC,OpLDY,ModeAbsoluteX,4)

    // LSR
    SET(0x4A,OpLSR,ModeAccumulator,2)
    SETR(0x46,OpLSR,ModeZeroPage,5)
    SETR(0x56,OpLSR,ModeZeroPageX,6)
    SETR(0x4E,OpLSR,ModeAbsolute,6)
    SETR(0x5E,OpLSR,ModeAbsoluteX,7)

    // ORA
    SETR(0x09,OpORA,ModeImmediate,2)
    SETR(0x05,OpORA,ModeZeroPage,3)
    SETR(0x15,OpORA,ModeZeroPageX,4)
    SETR(0x0D,OpORA,ModeAbsolute,4)
    SETRP(0x1D,OpORA,ModeAbsoluteX,4)
    SETRP(0x19,OpORA,ModeAbsoluteY,4)
    SETR(0x01,OpORA,ModeIndirectX,6)
    SETRP(0x11,OpORA,ModeIndirectY,5)

    // Stack
    SET(0x48,OpPHA,ModeImplied,3)
    SET(0x08,OpPHP,ModeImplied,3)
    SET(0x68,OpPLA,ModeImplied,4)
    SET(0x28,OpPLP,ModeImplied,4)

    // ROL
    SET(0x2A,OpROL,ModeAccumulator,2)
    SETR(0x26,OpROL,ModeZeroPage,5)
    SETR(0x36,OpROL,ModeZeroPageX,6)
    SETR(0x2E,OpROL,ModeAbsolute,6)
    SETR(0x3E,OpROL,ModeAbsoluteX,7)

    // ROR
    SET(0x6A,OpROR,ModeAccumulator,2)
    SETR(0x66,OpROR,ModeZeroPage,5)
    SETR(0x76,OpROR,ModeZeroPageX,6)
    SETR(0x6E,OpROR,ModeAbsolute,6)
    SETR(0x7E,OpROR,ModeAbsoluteX,7)

    // RTI and RTS
    SET(0x40,OpRTI,ModeImplied,6)
    SET(0x60,OpRTS,ModeImplied,6)

    // SBC
    SETR(0xE9,OpSBC,ModeImmediate,2)
    SETR(0xE5,OpSBC,ModeZeroPage,3)
    SETR(0xF5,OpSBC,ModeZeroPageX,4)
    SETR(0xED,OpSBC,ModeAbsolute,4)
    SETRP(0xFD,OpSBC,ModeAbsoluteX,4)
    SETRP(0xF9,OpSBC,ModeAbsoluteY,4)
    SETR(0xE1,OpSBC,ModeIndirectX,6)
    SETRP(0xF1,OpSBC,ModeIndirectY,5)
    SETR(0xEB,OpSBC,ModeImmediate,2)

    // Flags
    SET(0x38,OpSEC,ModeImplied,2)
    SET(0xF8,OpSED,ModeImplied,2)
    SET(0x78,OpSEI,ModeImplied,2)

    // STA
    SET(0x85,OpSTA,ModeZeroPage,3)
    SET(0x95,OpSTA,ModeZeroPageX,4)
    SET(0x8D,OpSTA,ModeAbsolute,4)
    SET(0x9D,OpSTA,ModeAbsoluteX,5)
    SET(0x99,OpSTA,ModeAbsoluteY,5)
    SET(0x81,OpSTA,ModeIndirectX,6)
    SET(0x91,OpSTA,ModeIndirectY,6)

    // STX and STY
    SET(0x86,OpSTX,ModeZeroPage,3)
    SET(0x96,OpSTX,ModeZeroPageY,4)
    SET(0x8E,OpSTX,ModeAbsolute,4)
    SET(0x84,OpSTY,ModeZeroPage,3)
    SET(0x94,OpSTY,ModeZeroPageX,4)
    SET(0x8C,OpSTY,ModeAbsolute,4)

    // Transfers
    SET(0xAA,OpTAX,ModeImplied,2)
    SET(0xA8,OpTAY,ModeImplied,2)
    SET(0xBA,OpTSX,ModeImplied,2)
    SET(0x8A,OpTXA,ModeImplied,2)
    SET(0x9A,OpTXS,ModeImplied,2)
    SET(0x98,OpTYA,ModeImplied,2)

    // Unofficial NOPs
    SET(0x1A,OpNOP,ModeImplied,2)
    SET(0x3A,OpNOP,ModeImplied,2)
    SET(0x5A,OpNOP,ModeImplied,2)
    SET(0x7A,OpNOP,ModeImplied,2)
    SET(0xDA,OpNOP,ModeImplied,2)
    SET(0xFA,OpNOP,ModeImplied,2)

    SET(0x80,OpNOP,ModeImmediate,2)
    SET(0x82,OpNOP,ModeImmediate,2)
    SET(0x89,OpNOP,ModeImmediate,2)
    SET(0xC2,OpNOP,ModeImmediate,2)
    SET(0xE2,OpNOP,ModeImmediate,2)

    SET(0x04,OpNOP,ModeZeroPage,3)
    SET(0x44,OpNOP,ModeZeroPage,3)
    SET(0x64,OpNOP,ModeZeroPage,3)

    SET(0x14,OpNOP,ModeZeroPageX,4)
    SET(0x34,OpNOP,ModeZeroPageX,4)
    SET(0x54,OpNOP,ModeZeroPageX,4)
    SET(0x74,OpNOP,ModeZeroPageX,4)
    SET(0xD4,OpNOP,ModeZeroPageX,4)
    SET(0xF4,OpNOP,ModeZeroPageX,4)

    SET(0x0C,OpNOP,ModeAbsolute,4)

    SETP(0x1C,OpNOP,ModeAbsoluteX,4)
    SETP(0x3C,OpNOP,ModeAbsoluteX,4)
    SETP(0x5C,OpNOP,ModeAbsoluteX,4)
    SETP(0x7C,OpNOP,ModeAbsoluteX,4)
    SETP(0xDC,OpNOP,ModeAbsoluteX,4)
    SETP(0xFC,OpNOP,ModeAbsoluteX,4)

#undef SET
#undef SETP
#undef SETR
#undef SETRP

    // Mark every real operand-reading instruction.
    // NOPs intentionally do not read their operands.
    // Match the original CPU's operand-read behavior exactly.
    for (i = 0; i < 256; ++i)
    {
        Instruction& instruction = InstructionTable[i];
        Operation operation = instruction.operation;
        AddressMode mode = instruction.mode;

        bool isStore =
            operation == OpSTA ||
            operation == OpSTX ||
            operation == OpSTY;

        bool needsRead =
            !isStore &&
            operation != OpNOP &&
            (mode == ModeImmediate ||
             mode == ModeZeroPage ||
             mode == ModeZeroPageX ||
             mode == ModeZeroPageY ||
             mode == ModeAbsolute ||
             mode == ModeAbsoluteX ||
             mode == ModeAbsoluteY ||
             mode == ModeIndirectX ||
             mode == ModeIndirectY);

        if (needsRead)
            instruction.flags |= InstructionNeedsRead;
    }

    TablesInitialized = true;
}

}

Cpu6502::Cpu6502()
    : m_Accumulator(0), m_X(0), m_Y(0), m_StackPointer(0),
      m_ProgramCounter(0), m_Status(0), m_Opcode(0),
      m_CyclesRemaining(0), m_Fetched(0), m_AddressAbsolute(0),
      m_AddressRelative(0), m_pBus(NULL)
{
    InitializeTables();
}

void Cpu6502::ConnectBus(Bus* bus)
{
    m_pBus = bus;
}

void Cpu6502::Reset()
{
    m_Accumulator = 0;
    m_X = 0;
    m_Y = 0;
    m_StackPointer = 0xFD;
    m_Status = FlagUnused | FlagInterruptDisable;

    m_Opcode = 0;
    m_Fetched = 0;
    m_AddressAbsolute = 0;
    m_AddressRelative = 0;
    m_ProgramCounter = 0;

    if (m_pBus != NULL)
    {
        Byte low = Read(0xFFFC);
        Byte high = Read(0xFFFD);
        m_ProgramCounter = (Word)((high << 8) | low);
    }

    m_CyclesRemaining = 8;
}

void Cpu6502::Clock()
{
    if (m_CyclesRemaining != 0)
    {
        --m_CyclesRemaining;
        return;
    }

    m_Status = (Byte)((m_Status & ~FlagBreak) | FlagUnused);

    m_Opcode = Read(m_ProgramCounter++);
    const Instruction& instruction = InstructionTable[m_Opcode];

    bool pageCrossed = false;
    bool extraCycle = false;
    Word base;
    Byte pointer;
    Byte low;
    Byte high;

    // Address calculation.
    switch (instruction.mode)
    {
        case ModeImmediate:
            m_AddressAbsolute = m_ProgramCounter++;
            break;

        case ModeZeroPage:
            m_AddressAbsolute = Read(m_ProgramCounter++);
            break;

        case ModeZeroPageX:
            m_AddressAbsolute = (Byte)(Read(m_ProgramCounter++) + m_X);
            break;

        case ModeZeroPageY:
            m_AddressAbsolute = (Byte)(Read(m_ProgramCounter++) + m_Y);
            break;

        case ModeRelative:
            low = Read(m_ProgramCounter++);
            m_AddressRelative = (Word)(low < 0x80 ? low : (0xFF00 | low));
            break;

        case ModeAbsolute:
            low = Read(m_ProgramCounter++);
            high = Read(m_ProgramCounter++);
            m_AddressAbsolute = (Word)((high << 8) | low);
            break;

        case ModeAbsoluteX:
            low = Read(m_ProgramCounter++);
            high = Read(m_ProgramCounter++);
            base = (Word)((high << 8) | low);
            m_AddressAbsolute = (Word)(base + m_X);
            pageCrossed = (base & 0xFF00) != (m_AddressAbsolute & 0xFF00);
            break;

        case ModeAbsoluteY:
            low = Read(m_ProgramCounter++);
            high = Read(m_ProgramCounter++);
            base = (Word)((high << 8) | low);
            m_AddressAbsolute = (Word)(base + m_Y);
            pageCrossed = (base & 0xFF00) != (m_AddressAbsolute & 0xFF00);
            break;

        case ModeIndirect:
            low = Read(m_ProgramCounter++);
            high = Read(m_ProgramCounter++);
            pointer = (Byte)low;
            base = (Word)((high << 8) | pointer);
            low = Read(base);
            high = Read((Word)((base & 0xFF00) | ((base + 1) & 0x00FF)));
            m_AddressAbsolute = (Word)((high << 8) | low);
            break;

        case ModeIndirectX:
            pointer = (Byte)(Read(m_ProgramCounter++) + m_X);
            low = Read(pointer);
            high = Read((Byte)(pointer + 1));
            m_AddressAbsolute = (Word)((high << 8) | low);
            break;

        case ModeIndirectY:
            pointer = Read(m_ProgramCounter++);
            low = Read(pointer);
            high = Read((Byte)(pointer + 1));
            base = (Word)((high << 8) | low);
            m_AddressAbsolute = (Word)(base + m_Y);
            pageCrossed = (base & 0xFF00) != (m_AddressAbsolute & 0xFF00);
            break;

        default:
            break;
    }

    if (instruction.flags & InstructionNeedsRead)
        m_Fetched = Read(m_AddressAbsolute);

    switch (instruction.operation)
    {
        case OpADC:
        {
            Word result = (Word)m_Accumulator + m_Fetched +
                ((m_Status & FlagCarry) != 0);

            Byte value = (Byte)result;

            m_Status = (Byte)((m_Status & ~(FlagCarry | FlagZero | FlagOverflow | FlagNegative)) |
                (result > 0xFF ? FlagCarry : 0) |
                ZeroNegativeTable[value] |
                ((~(m_Accumulator ^ m_Fetched) & (m_Accumulator ^ value) & 0x80) ? FlagOverflow : 0));

            m_Accumulator = value;
            extraCycle = true;
            break;
        }

        case OpAND:
            m_Accumulator &= m_Fetched;
            m_Status = (Byte)((m_Status & ~(FlagZero | FlagNegative)) | ZeroNegativeTable[m_Accumulator]);
            extraCycle = true;
            break;

        case OpASL:
        {
            Byte value = instruction.mode == ModeAccumulator ? m_Accumulator : m_Fetched;
            m_Status = (Byte)((m_Status & ~FlagCarry) | ((value & 0x80) ? FlagCarry : 0));
            value <<= 1;
            m_Status = (Byte)((m_Status & ~(FlagZero | FlagNegative)) | ZeroNegativeTable[value]);

            if (instruction.mode == ModeAccumulator)
                m_Accumulator = value;
            else
                Write(m_AddressAbsolute, value);
            break;
        }

        case OpBCC: if (!(m_Status & FlagCarry)) Branch(true); break;
        case OpBCS: if (m_Status & FlagCarry) Branch(true); break;
        case OpBEQ: if (m_Status & FlagZero) Branch(true); break;
        case OpBMI: if (m_Status & FlagNegative) Branch(true); break;
        case OpBNE: if (!(m_Status & FlagZero)) Branch(true); break;
        case OpBPL: if (!(m_Status & FlagNegative)) Branch(true); break;
        case OpBVC: if (!(m_Status & FlagOverflow)) Branch(true); break;
        case OpBVS: if (m_Status & FlagOverflow) Branch(true); break;

        case OpBIT:
            m_Status = (Byte)((m_Status & ~(FlagZero | FlagOverflow | FlagNegative)) |
                ((m_Accumulator & m_Fetched) == 0 ? FlagZero : 0) |
                (m_Fetched & (FlagOverflow | FlagNegative)));
            break;

        case OpBRK:
            ++m_ProgramCounter;
            Push((Byte)(m_ProgramCounter >> 8));
            Push((Byte)m_ProgramCounter);
            Push((Byte)(m_Status | FlagBreak | FlagUnused));
            m_Status |= FlagInterruptDisable;
            m_ProgramCounter = (Word)(Read(0xFFFE) | (Read(0xFFFF) << 8));
            break;

        case OpCLC: m_Status &= (Byte)~FlagCarry; break;
        case OpCLD: m_Status &= (Byte)~FlagDecimal; break;
        case OpCLI: m_Status &= (Byte)~FlagInterruptDisable; break;
        case OpCLV: m_Status &= (Byte)~FlagOverflow; break;

        case OpCMP:
        case OpCPX:
        case OpCPY:
        {
            Byte value = instruction.operation == OpCMP ? m_Accumulator :
                instruction.operation == OpCPX ? m_X : m_Y;

            Word result = (Word)value - m_Fetched;
            Byte resultByte = (Byte)result;

            m_Status = (Byte)((m_Status & ~(FlagCarry | FlagZero | FlagNegative)) |
                (value >= m_Fetched ? FlagCarry : 0) |
                ZeroNegativeTable[resultByte]);

            extraCycle = instruction.operation == OpCMP;
            break;
        }

        case OpDEC:
            --m_Fetched;
            Write(m_AddressAbsolute, m_Fetched);
            m_Status = (Byte)((m_Status & ~(FlagZero | FlagNegative)) | ZeroNegativeTable[m_Fetched]);
            break;

        case OpDEX:
            --m_X;
            m_Status = (Byte)((m_Status & ~(FlagZero | FlagNegative)) | ZeroNegativeTable[m_X]);
            break;

        case OpDEY:
            --m_Y;
            m_Status = (Byte)((m_Status & ~(FlagZero | FlagNegative)) | ZeroNegativeTable[m_Y]);
            break;

        case OpEOR:
            m_Accumulator ^= m_Fetched;
            m_Status = (Byte)((m_Status & ~(FlagZero | FlagNegative)) | ZeroNegativeTable[m_Accumulator]);
            extraCycle = true;
            break;

        case OpINC:
            ++m_Fetched;
            Write(m_AddressAbsolute, m_Fetched);
            m_Status = (Byte)((m_Status & ~(FlagZero | FlagNegative)) | ZeroNegativeTable[m_Fetched]);
            break;

        case OpINX:
            ++m_X;
            m_Status = (Byte)((m_Status & ~(FlagZero | FlagNegative)) | ZeroNegativeTable[m_X]);
            break;

        case OpINY:
            ++m_Y;
            m_Status = (Byte)((m_Status & ~(FlagZero | FlagNegative)) | ZeroNegativeTable[m_Y]);
            break;

        case OpJMP:
            m_ProgramCounter = m_AddressAbsolute;
            break;

        case OpJSR:
            --m_ProgramCounter;
            Push((Byte)(m_ProgramCounter >> 8));
            Push((Byte)m_ProgramCounter);
            m_ProgramCounter = m_AddressAbsolute;
            break;

        case OpLDA:
            m_Accumulator = m_Fetched;
            m_Status = (Byte)((m_Status & ~(FlagZero | FlagNegative)) | ZeroNegativeTable[m_Accumulator]);
            extraCycle = true;
            break;

        case OpLDX:
            m_X = m_Fetched;
            m_Status = (Byte)((m_Status & ~(FlagZero | FlagNegative)) | ZeroNegativeTable[m_X]);
            extraCycle = true;
            break;

        case OpLDY:
            m_Y = m_Fetched;
            m_Status = (Byte)((m_Status & ~(FlagZero | FlagNegative)) | ZeroNegativeTable[m_Y]);
            extraCycle = true;
            break;

        case OpLSR:
        {
            Byte value = instruction.mode == ModeAccumulator ? m_Accumulator : m_Fetched;
            m_Status = (Byte)((m_Status & ~FlagCarry) | (value & FlagCarry));
            value >>= 1;
            m_Status = (Byte)((m_Status & ~(FlagZero | FlagNegative)) | ZeroNegativeTable[value]);

            if (instruction.mode == ModeAccumulator)
                m_Accumulator = value;
            else
                Write(m_AddressAbsolute, value);
            break;
        }

        case OpNOP:
            extraCycle = (instruction.flags & InstructionPagePenalty) != 0;
            break;

        case OpORA:
            m_Accumulator |= m_Fetched;
            m_Status = (Byte)((m_Status & ~(FlagZero | FlagNegative)) | ZeroNegativeTable[m_Accumulator]);
            extraCycle = true;
            break;

        case OpPHA: Push(m_Accumulator); break;
        case OpPHP: Push((Byte)(m_Status | FlagBreak | FlagUnused)); break;

        case OpPLA:
            m_Accumulator = Pop();
            m_Status = (Byte)((m_Status & ~(FlagZero | FlagNegative)) | ZeroNegativeTable[m_Accumulator]);
            break;

        case OpPLP:
            m_Status = (Byte)((Pop() & ~FlagBreak) | FlagUnused);
            break;

        case OpROL:
        {
            Byte value = instruction.mode == ModeAccumulator ? m_Accumulator : m_Fetched;
            Byte carry = (m_Status & FlagCarry) ? 1 : 0;

            m_Status = (Byte)((m_Status & ~FlagCarry) | ((value & 0x80) ? FlagCarry : 0));
            value = (Byte)((value << 1) | carry);
            m_Status = (Byte)((m_Status & ~(FlagZero | FlagNegative)) | ZeroNegativeTable[value]);

            if (instruction.mode == ModeAccumulator)
                m_Accumulator = value;
            else
                Write(m_AddressAbsolute, value);
            break;
        }

        case OpROR:
        {
            Byte value = instruction.mode == ModeAccumulator ? m_Accumulator : m_Fetched;
            Byte carry = (m_Status & FlagCarry) ? 0x80 : 0;

            m_Status = (Byte)((m_Status & ~FlagCarry) | (value & FlagCarry));
            value = (Byte)((value >> 1) | carry);
            m_Status = (Byte)((m_Status & ~(FlagZero | FlagNegative)) | ZeroNegativeTable[value]);

            if (instruction.mode == ModeAccumulator)
                m_Accumulator = value;
            else
                Write(m_AddressAbsolute, value);
            break;
        }

        case OpRTI:
            m_Status = (Byte)((Pop() & ~FlagBreak) | FlagUnused);
            m_ProgramCounter = Pop();
            m_ProgramCounter |= (Word)(Pop() << 8);
            break;

        case OpRTS:
            m_ProgramCounter = Pop();
            m_ProgramCounter |= (Word)(Pop() << 8);
            ++m_ProgramCounter;
            break;

        case OpSBC:
        {
            Word value = (Word)(m_Fetched ^ 0xFF);
            Word result = (Word)m_Accumulator + value +
                ((m_Status & FlagCarry) != 0);

            Byte resultByte = (Byte)result;

            m_Status = (Byte)((m_Status & ~(FlagCarry | FlagZero | FlagOverflow | FlagNegative)) |
                ((result & 0xFF00) ? FlagCarry : 0) |
                ZeroNegativeTable[resultByte] |
                (((result ^ m_Accumulator) & (result ^ value) & 0x80) ? FlagOverflow : 0));

            m_Accumulator = resultByte;
            extraCycle = true;
            break;
        }

        case OpSEC: m_Status |= FlagCarry; break;
        case OpSED: m_Status |= FlagDecimal; break;
        case OpSEI: m_Status |= FlagInterruptDisable; break;

        case OpSTA: Write(m_AddressAbsolute, m_Accumulator); break;
        case OpSTX: Write(m_AddressAbsolute, m_X); break;
        case OpSTY: Write(m_AddressAbsolute, m_Y); break;

        case OpTAX:
            m_X = m_Accumulator;
            m_Status = (Byte)((m_Status & ~(FlagZero | FlagNegative)) | ZeroNegativeTable[m_X]);
            break;

        case OpTAY:
            m_Y = m_Accumulator;
            m_Status = (Byte)((m_Status & ~(FlagZero | FlagNegative)) | ZeroNegativeTable[m_Y]);
            break;

        case OpTSX:
            m_X = m_StackPointer;
            m_Status = (Byte)((m_Status & ~(FlagZero | FlagNegative)) | ZeroNegativeTable[m_X]);
            break;

        case OpTXA:
            m_Accumulator = m_X;
            m_Status = (Byte)((m_Status & ~(FlagZero | FlagNegative)) | ZeroNegativeTable[m_Accumulator]);
            break;

        case OpTXS: m_StackPointer = m_X; break;

        case OpTYA:
            m_Accumulator = m_Y;
            m_Status = (Byte)((m_Status & ~(FlagZero | FlagNegative)) | ZeroNegativeTable[m_Accumulator]);
            break;
    }

    if ((instruction.flags & InstructionPagePenalty) && pageCrossed && extraCycle)
        ++m_CyclesRemaining;

    m_CyclesRemaining = (Byte)(m_CyclesRemaining + instruction.cycles);
    m_Status = (Byte)((m_Status & ~FlagBreak) | FlagUnused);

    --m_CyclesRemaining;
}

void Cpu6502::IRQ()
{
    if (m_Status & FlagInterruptDisable)
        return;

    Push((Byte)(m_ProgramCounter >> 8));
    Push((Byte)m_ProgramCounter);
    Push((Byte)((m_Status & ~FlagBreak) | FlagUnused));

    m_Status |= FlagInterruptDisable;
    m_ProgramCounter = (Word)(Read(0xFFFE) | (Read(0xFFFF) << 8));
    m_CyclesRemaining = 7;
}

void Cpu6502::NMI()
{
    Push((Byte)(m_ProgramCounter >> 8));
    Push((Byte)m_ProgramCounter);
    Push((Byte)((m_Status & ~FlagBreak) | FlagUnused));

    m_Status |= FlagInterruptDisable;
    m_ProgramCounter = (Word)(Read(0xFFFA) | (Read(0xFFFB) << 8));
    m_CyclesRemaining = 7;
}

bool Cpu6502::IsComplete() const
{
    return m_CyclesRemaining == 0;
}

Byte Cpu6502::GetCyclesRemaining() const
{
    return m_CyclesRemaining;
}

Byte Cpu6502::A() const { return m_Accumulator; }
Byte Cpu6502::X() const { return m_X; }
Byte Cpu6502::Y() const { return m_Y; }
Byte Cpu6502::SP() const { return m_StackPointer; }
Word Cpu6502::PC() const { return m_ProgramCounter; }
Byte Cpu6502::Status() const { return m_Status; }

Byte Cpu6502::Read(Word address)
{
    return m_pBus != NULL ? m_pBus->CpuRead(address) : 0;
}

void Cpu6502::Write(Word address, Byte data)
{
    if (m_pBus != NULL)
        m_pBus->CpuWrite(address, data);
}

Byte Cpu6502::Fetch()
{
    return Read(m_ProgramCounter++);
}

Word Cpu6502::AddressImmediate()
{
    return m_ProgramCounter++;
}

Word Cpu6502::AddressZeroPage()
{
    return Read(m_ProgramCounter++);
}

Word Cpu6502::AddressZeroPageX()
{
    return (Byte)(Read(m_ProgramCounter++) + m_X);
}

Word Cpu6502::AddressZeroPageY()
{
    return (Byte)(Read(m_ProgramCounter++) + m_Y);
}

Word Cpu6502::AddressRelative()
{
    Byte offset = Read(m_ProgramCounter++);
    return (Word)(offset < 0x80 ? offset : (0xFF00 | offset));
}

Word Cpu6502::AddressAbsolute()
{
    Byte low = Read(m_ProgramCounter++);
    Byte high = Read(m_ProgramCounter++);
    return (Word)((high << 8) | low);
}

Word Cpu6502::AddressAbsoluteX()
{
    return (Word)(AddressAbsolute() + m_X);
}

Word Cpu6502::AddressAbsoluteY()
{
    return (Word)(AddressAbsolute() + m_Y);
}

Word Cpu6502::AddressIndirect()
{
    Word pointer = AddressAbsolute();
    Byte low = Read(pointer);
    Word highAddress = (Word)((pointer & 0xFF00) | ((pointer + 1) & 0x00FF));
    Byte high = Read(highAddress);
    return (Word)((high << 8) | low);
}

Word Cpu6502::AddressIndirectX()
{
    Byte pointer = (Byte)(Read(m_ProgramCounter++) + m_X);
    Byte low = Read(pointer);
    Byte high = Read((Byte)(pointer + 1));
    return (Word)((high << 8) | low);
}

Word Cpu6502::AddressIndirectY()
{
    Byte pointer = Read(m_ProgramCounter++);
    Byte low = Read(pointer);
    Byte high = Read((Byte)(pointer + 1));
    return (Word)(((high << 8) | low) + m_Y);
}

void Cpu6502::SetFlag(StatusFlag flag, bool value)
{
    if (value)
        m_Status |= flag;
    else
        m_Status &= (Byte)~flag;
}

bool Cpu6502::GetFlag(StatusFlag flag) const
{
    return (m_Status & flag) != 0;
}

void Cpu6502::SetZeroNegative(Byte value)
{
    m_Status = (Byte)((m_Status & ~(FlagZero | FlagNegative)) | ZeroNegativeTable[value]);
}

void Cpu6502::Push(Byte value)
{
    Write((Word)(0x0100 | m_StackPointer), value);
    --m_StackPointer;
}

Byte Cpu6502::Pop()
{
    ++m_StackPointer;
    return Read((Word)(0x0100 | m_StackPointer));
}

void Cpu6502::Branch(bool condition)
{
    if (!condition)
        return;

    ++m_CyclesRemaining;

    Word target = (Word)(m_ProgramCounter + (short)m_AddressRelative);

    if ((m_ProgramCounter & 0xFF00) != (target & 0xFF00))
        ++m_CyclesRemaining;

    m_ProgramCounter = target;
}

}
