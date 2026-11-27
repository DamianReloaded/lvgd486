#include "Jit6502.hpp"
#include "Jit6502Compiler.hpp"
#include "JitConstants.hpp"

#include <string.h>
#include <stdlib.h>

namespace vgdnes
{

#define m_A m_Context.A
#define m_X m_Context.X
#define m_Y m_Context.Y
#define m_SP m_Context.SP
#define m_P m_Context.P
#define m_Opcode m_Context.Opcode
#define m_Cycles m_Context.CyclesRemaining
#define m_PC m_Context.PC
#define m_InstructionPC m_Context.InstructionPC
#define m_IoContext m_Context.IoContext
#define m_IoReadHandler m_Context.IoReadHandler
#define m_IoWriteHandler m_Context.IoWriteHandler

Jit6502::Jit6502()
{
    memset(m_Memory, 0, sizeof(m_Memory));
    memset(&m_Context, 0, sizeof(m_Context));

    m_Context.A = 0;
    m_Context.X = 0;
    m_Context.Y = 0;
    m_Context.SP = Jit6502Constants::StackInitialPointer;
    m_Context.P = JitFlag::FlagUnused | JitFlag::FlagInterruptDisable;

    m_Context.Memory = m_Memory;
    m_Context.IoContext = NULL;
    m_Context.IoReadHandler = NULL;
    m_Context.IoWriteHandler = NULL;

    m_InstructionCycles = 0;

    InitializeOpcodeTable();
}

Jit6502::~Jit6502() = default;

uint8_t Jit6502::Fetch()
{
    return m_Memory[m_PC++];
}

uint16_t Jit6502::ReadWord(uint16_t address) const
{
    return (uint16_t)(
        m_Memory[address] |
        ((uint16_t)m_Memory[(uint16_t)(address + 1)] << 8)
    );
}

uint16_t Jit6502::ReadWordZeroPage(uint8_t address) const
{
    return (uint16_t)(
        m_Memory[address] |
        ((uint16_t)m_Memory[(uint8_t)(address + 1)] << 8)
    );
}

Jit6502::EffectiveAddress Jit6502::DecodeAddress(const OpcodeInfo& info)
{
    EffectiveAddress result;
    result.address = 0;
    result.pageCrossed = false;

    uint8_t low;
    uint8_t high;
    uint8_t pointer;
    uint16_t base;

    switch(info.mode)
    {
        case Implied:
        case Accumulator:
            break;

        case Immediate:
            result.address = m_PC++;
            break;

        case ZeroPage:
            result.address = Fetch();
            break;

        case ZeroPageX:
            result.address = (uint8_t)(Fetch() + m_X);
            break;

        case ZeroPageY:
            result.address = (uint8_t)(Fetch() + m_Y);
            break;

        case Relative:
        {
            uint8_t offset = Fetch();

            result.address = (uint16_t)(
                offset < Jit6502Constants::SignBit
                    ? offset
                    : (Jit6502Constants::PageMask | offset)
            );

            break;
        }

        case Absolute:
            low = Fetch();
            high = Fetch();
            result.address = (uint16_t)(low | ((uint16_t)high << 8));
            break;

        case AbsoluteX:
            low = Fetch();
            high = Fetch();
            base = (uint16_t)(low | ((uint16_t)high << 8));
            result.address = (uint16_t)(base + m_X);
            result.pageCrossed =
                (base & Jit6502Constants::PageMask) !=
                (result.address & Jit6502Constants::PageMask);
            break;

        case AbsoluteY:
            low = Fetch();
            high = Fetch();
            base = (uint16_t)(low | ((uint16_t)high << 8));
            result.address = (uint16_t)(base + m_Y);
            result.pageCrossed =
                (base & Jit6502Constants::PageMask) !=
                (result.address & Jit6502Constants::PageMask);
            break;

        case Indirect:
            low = Fetch();
            high = Fetch();
            base = (uint16_t)(low | ((uint16_t)high << 8));

            // Preserve the 6502 JMP indirect page-boundary bug.
            low = m_Memory[base];
            high = m_Memory[
                (base & Jit6502Constants::PageMask) |
                ((base + 1) & Jit6502Constants::ZeroPageMask)
            ];

            result.address = (uint16_t)(low | ((uint16_t)high << 8));
            break;

        case IndirectX:
            pointer = (uint8_t)(Fetch() + m_X);
            result.address = ReadWordZeroPage(pointer);
            break;

        case IndirectY:
            pointer = Fetch();
            base = ReadWordZeroPage(pointer);
            result.address = (uint16_t)(base + m_Y);
            result.pageCrossed =
                (base & Jit6502Constants::PageMask) !=
                (result.address & Jit6502Constants::PageMask);
            break;
    }

    return result;
}

void Jit6502::SetZN(uint8_t value)
{
    m_P = (uint8_t)(
        (m_P & ~(JitFlag::FlagZero | JitFlag::FlagNegative)) |
        (value == 0 ? JitFlag::FlagZero : 0) |
        (value & JitFlag::FlagNegative)
    );
}

void Jit6502::SetFlag(JitFlag flag, bool value)
{
    if(value)
        m_P |= (uint8_t)flag;
    else
        m_P &= (uint8_t)~flag;
}

bool Jit6502::GetFlag(JitFlag flag) const
{
    return (m_P & flag) != 0;
}

void Jit6502::Push(uint8_t value)
{
    m_Memory[Jit6502Constants::StackBase + m_SP] = value;
    --m_SP;
}

uint8_t Jit6502::Pop()
{
    ++m_SP;
    return m_Memory[Jit6502Constants::StackBase + m_SP];
}

void Jit6502::Branch(bool condition, uint16_t relative)
{
    if(!condition)
        return;

    m_InstructionCycles += Jit6502Constants::BranchTakenCycles;

    uint16_t target = (uint16_t)(m_PC + (int16_t)relative);

    if((m_PC & Jit6502Constants::PageMask) !=
       (target & Jit6502Constants::PageMask))
    {
        m_InstructionCycles += Jit6502Constants::BranchPageCrossCycles;
    }

    m_PC = target;
}

void Jit6502::Execute(
    JitOperation operation,
    JitAddressMode mode,
    const EffectiveAddress& effectiveAddress)
{
    uint8_t value = 0;
    uint8_t carry = 0;
    uint16_t result = 0;
    uint8_t compareValue = 0;

    switch(operation)
    {
        case ADC:
            value = ReadData(effectiveAddress.address);
            result = (uint16_t)m_A + value +
                (GetFlag(JitFlag::FlagCarry) ? 1 : 0);

            SetFlag(JitFlag::FlagCarry, result > Jit6502Constants::ByteMask);
            SetFlag(JitFlag::FlagOverflow,
                (~(m_A ^ value) & (m_A ^ (uint8_t)result) &
                 Jit6502Constants::SignBit) != 0);

            m_A = (uint8_t)result;
            SetZN(m_A);
            break;

        case AND:
            m_A &= ReadData(effectiveAddress.address);
            SetZN(m_A);
            break;

        case ASL:
            value = mode == Accumulator
                ? m_A
                : ReadData(effectiveAddress.address);

            carry = (value & Jit6502Constants::SignBit) != 0;
            value = (uint8_t)(value << 1);
            SetFlag(JitFlag::FlagCarry, carry);

            if(mode == Accumulator)
                m_A = value;
            else
                WriteData(effectiveAddress.address, value);

            SetZN(value);
            break;

        case BCC:
            Branch(!GetFlag(JitFlag::FlagCarry), effectiveAddress.address);
            break;

        case BCS:
            Branch(GetFlag(JitFlag::FlagCarry), effectiveAddress.address);
            break;

        case BEQ:
            Branch(GetFlag(JitFlag::FlagZero), effectiveAddress.address);
            break;

        case BMI:
            Branch(GetFlag(JitFlag::FlagNegative), effectiveAddress.address);
            break;

        case BNE:
            Branch(!GetFlag(JitFlag::FlagZero), effectiveAddress.address);
            break;

        case BPL:
            Branch(!GetFlag(JitFlag::FlagNegative), effectiveAddress.address);
            break;

        case BVC:
            Branch(!GetFlag(JitFlag::FlagOverflow), effectiveAddress.address);
            break;

        case BVS:
            Branch(GetFlag(JitFlag::FlagOverflow), effectiveAddress.address);
            break;

        case BIT:
            value = ReadData(effectiveAddress.address);

            m_P = (uint8_t)(
                (m_P & ~(JitFlag::FlagZero |
                         JitFlag::FlagOverflow |
                         JitFlag::FlagNegative)) |
                ((m_A & value) == 0 ? JitFlag::FlagZero : 0) |
                (value & (JitFlag::FlagOverflow |
                          JitFlag::FlagNegative))
            );

            break;

        case BRK:
            ++m_PC;
            Push((uint8_t)(m_PC >> 8));
            Push((uint8_t)m_PC);
            Push((uint8_t)(m_P | JitFlag::FlagBreak | JitFlag::FlagUnused));
            SetFlag(JitFlag::FlagInterruptDisable, true);
            m_PC = ReadWord(Jit6502Constants::IrqVector);
            break;

        case CLC:
            SetFlag(JitFlag::FlagCarry, false);
            break;

        case CLD:
            SetFlag(JitFlag::FlagDecimal, false);
            break;

        case CLI:
            SetFlag(JitFlag::FlagInterruptDisable, false);
            break;

        case CLV:
            SetFlag(JitFlag::FlagOverflow, false);
            break;

        case CMP:
            compareValue = m_A;
            goto Compare;

        case CPX:
            compareValue = m_X;
            goto Compare;

        case CPY:
            compareValue = m_Y;

        Compare:
            value = ReadData(effectiveAddress.address);
            result = (uint16_t)compareValue - value;
            SetFlag(JitFlag::FlagCarry, compareValue >= value);
            SetZN((uint8_t)result);
            break;

        case DEC:
            value = (uint8_t)(ReadData(effectiveAddress.address) - 1);
            WriteData(effectiveAddress.address, value);
            SetZN(value);
            break;

        case DEX:
            --m_X;
            SetZN(m_X);
            break;

        case DEY:
            --m_Y;
            SetZN(m_Y);
            break;

        case EOR:
            m_A ^= ReadData(effectiveAddress.address);
            SetZN(m_A);
            break;

        case INC:
            value = (uint8_t)(ReadData(effectiveAddress.address) + 1);
            WriteData(effectiveAddress.address, value);
            SetZN(value);
            break;

        case INX:
            ++m_X;
            SetZN(m_X);
            break;

        case INY:
            ++m_Y;
            SetZN(m_Y);
            break;

        case JMP:
            m_PC = effectiveAddress.address;
            break;

        case JSR:
            --m_PC;
            Push((uint8_t)(m_PC >> 8));
            Push((uint8_t)m_PC);
            m_PC = effectiveAddress.address;
            break;

        case LDA:
            m_A = ReadData(effectiveAddress.address);
            SetZN(m_A);
            break;

        case LDX:
            m_X = ReadData(effectiveAddress.address);
            SetZN(m_X);
            break;

        case LDY:
            m_Y = ReadData(effectiveAddress.address);
            SetZN(m_Y);
            break;

        case LSR:
            value = mode == Accumulator
                ? m_A
                : ReadData(effectiveAddress.address);

            SetFlag(JitFlag::FlagCarry, (value & 1) != 0);
            value >>= 1;

            if(mode == Accumulator)
                m_A = value;
            else
                WriteData(effectiveAddress.address, value);

            SetZN(value);
            break;

        case NOP:
            break;

        case ORA:
            m_A |= ReadData(effectiveAddress.address);
            SetZN(m_A);
            break;

        case PHA:
            Push(m_A);
            break;

        case PHP:
            Push((uint8_t)(m_P | JitFlag::FlagBreak | JitFlag::FlagUnused));
            break;

        case PLA:
            m_A = Pop();
            SetZN(m_A);
            break;

        case PLP:
            m_P = (uint8_t)(
                (Pop() & ~JitFlag::FlagBreak) |
                JitFlag::FlagUnused
            );
            break;

        case ROL:
            value = mode == Accumulator
                ? m_A
                : ReadData(effectiveAddress.address);

            carry = GetFlag(JitFlag::FlagCarry) ? 1 : 0;
            SetFlag(JitFlag::FlagCarry,
                (value & Jit6502Constants::SignBit) != 0);

            value = (uint8_t)((value << 1) | carry);

            if(mode == Accumulator)
                m_A = value;
            else
                WriteData(effectiveAddress.address, value);

            SetZN(value);
            break;

        case ROR:
            value = mode == Accumulator
                ? m_A
                : ReadData(effectiveAddress.address);

            carry = GetFlag(JitFlag::FlagCarry)
                ? Jit6502Constants::SignBit
                : 0;

            SetFlag(JitFlag::FlagCarry, (value & 1) != 0);
            value = (uint8_t)((value >> 1) | carry);

            if(mode == Accumulator)
                m_A = value;
            else
                WriteData(effectiveAddress.address, value);

            SetZN(value);
            break;

        case RTI:
            m_P = (uint8_t)(
                (Pop() & ~JitFlag::FlagBreak) |
                JitFlag::FlagUnused
            );

            m_PC = Pop();
            m_PC |= (uint16_t)(Pop() << 8);
            break;

        case RTS:
            m_PC = Pop();
            m_PC |= (uint16_t)(Pop() << 8);
            ++m_PC;
            break;

        case SBC:
            value = (uint8_t)~ReadData(effectiveAddress.address);
            result = (uint16_t)m_A + value +
                (GetFlag(JitFlag::FlagCarry) ? 1 : 0);

            SetFlag(JitFlag::FlagCarry, result > Jit6502Constants::ByteMask);
            SetFlag(JitFlag::FlagOverflow,
                ((result ^ m_A) & (result ^ value) &
                 Jit6502Constants::SignBit) != 0);

            m_A = (uint8_t)result;
            SetZN(m_A);
            break;

        case SEC:
            SetFlag(JitFlag::FlagCarry, true);
            break;

        case SED:
            SetFlag(JitFlag::FlagDecimal, true);
            break;

        case SEI:
            SetFlag(JitFlag::FlagInterruptDisable, true);
            break;

        case STA:
            WriteData(effectiveAddress.address, m_A);
            break;

        case STX:
            WriteData(effectiveAddress.address, m_X);
            break;

        case STY:
            WriteData(effectiveAddress.address, m_Y);
            break;

        case TAX:
            m_X = m_A;
            SetZN(m_X);
            break;

        case TAY:
            m_Y = m_A;
            SetZN(m_Y);
            break;

        case TSX:
            m_X = m_SP;
            SetZN(m_X);
            break;

        case TXA:
            m_A = m_X;
            SetZN(m_A);
            break;

        case TXS:
            m_SP = m_X;
            break;

        case TYA:
            m_A = m_Y;
            SetZN(m_A);
            break;
    }
}

bool Jit6502::PrepareNativeCode()
{
    m_JitExecution.BeginCompilation();

    uint8_t* entryState = (uint8_t*)calloc(
        Jit6502Constants::AddressCount,
        sizeof(uint8_t)
    );

    uint16_t* queue = (uint16_t*)malloc(
        Jit6502Constants::AddressCount * sizeof(uint16_t)
    );

    if(!entryState || !queue)
    {
        free(entryState);
        free(queue);
        return false;
    }

    size_t queueRead = 0;
    size_t queueWrite = 0;
    bool compilationOk = true;

    auto enqueue = [&](uint16_t address) -> bool
    {
        if(address < Jit6502Constants::MinimumCompiledAddress ||
           entryState[address] != 0)
        {
            return true;
        }

        if(queueWrite >= Jit6502Constants::AddressCount)
            return false;

        entryState[address] = 1;
        queue[queueWrite++] = address;

        return true;
    };

    auto getInstructionSize = [&](const OpcodeInfo& info) -> uint8_t
    {
        switch(info.mode)
        {
            case Immediate:
            case ZeroPage:
            case ZeroPageX:
            case ZeroPageY:
            case Relative:
            case IndirectX:
            case IndirectY:
                return Jit6502Constants::ImmediateInstructionSize;

            case Absolute:
            case AbsoluteX:
            case AbsoluteY:
            case Indirect:
                return Jit6502Constants::AbsoluteInstructionSize;

            default:
                return info.operation == BRK
                    ? Jit6502Constants::ImmediateInstructionSize
                    : Jit6502Constants::ImpliedInstructionSize;
        }
    };

    auto isNativeSupported = [&](const OpcodeInfo& info) -> bool
    {
        switch(info.operation)
        {
            case LDA:
                switch(info.mode)
                {
                    case Immediate:
                    case ZeroPage:
                    case ZeroPageX:
                    case Absolute:
                    case AbsoluteX:
                    case AbsoluteY:
                    case IndirectX:
                    case IndirectY:
                        return true;

                    default:
                        return false;
                }

            case LDX:
                switch(info.mode)
                {
                    case Immediate:
                    case ZeroPage:
                    case ZeroPageY:
                    case Absolute:
                    case AbsoluteY:
                        return true;

                    default:
                        return false;
                }

            case LDY:
                switch(info.mode)
                {
                    case Immediate:
                    case ZeroPage:
                    case ZeroPageX:
                    case Absolute:
                    case AbsoluteX:
                        return true;

                    default:
                        return false;
                }

            case STA:
                switch(info.mode)
                {
                    case ZeroPage:
                    case ZeroPageX:
                    case Absolute:
                    case AbsoluteX:
                    case AbsoluteY:
                    case IndirectX:
                    case IndirectY:
                        return true;

                    default:
                        return false;
                }

            case STX:
                switch(info.mode)
                {
                    case ZeroPage:
                    case ZeroPageY:
                    case Absolute:
                        return true;

                    default:
                        return false;
                }

            case STY:
                switch(info.mode)
                {
                    case ZeroPage:
                    case ZeroPageX:
                    case Absolute:
                        return true;

                    default:
                        return false;
                }

            case ADC:
            case SBC:
            case AND:
            case ORA:
            case EOR:
            case CMP:
                switch(info.mode)
                {
                    case Immediate:
                    case ZeroPage:
                    case ZeroPageX:
                    case Absolute:
                    case AbsoluteX:
                    case AbsoluteY:
                    case IndirectX:
                    case IndirectY:
                        return true;

                    default:
                        return false;
                }

            case CPX:
            case CPY:
                switch(info.mode)
                {
                    case Immediate:
                    case ZeroPage:
                    case Absolute:
                        return true;

                    default:
                        return false;
                }

            case BIT:
                return info.mode == ZeroPage || info.mode == Absolute;

            case ASL:
            case LSR:
            case ROL:
            case ROR:
                switch(info.mode)
                {
                    case Accumulator:
                    case ZeroPage:
                    case ZeroPageX:
                    case Absolute:
                    case AbsoluteX:
                        return true;

                    default:
                        return false;
                }

            case INC:
            case DEC:
                switch(info.mode)
                {
                    case ZeroPage:
                    case ZeroPageX:
                    case Absolute:
                    case AbsoluteX:
                        return true;

                    default:
                        return false;
                }

            case JitOperation::CLC:
            case JitOperation::CLD:
            case JitOperation::CLI:
            case JitOperation::CLV:
            case JitOperation::DEX:
            case JitOperation::DEY:
            case JitOperation::INX:
            case JitOperation::INY:
            case JitOperation::NOP:
            case JitOperation::PHA:
            case JitOperation::PHP:
            case JitOperation::PLA:
            case JitOperation::PLP:
            case JitOperation::SEC:
            case JitOperation::SED:
            case JitOperation::SEI:
            case JitOperation::TAX:
            case JitOperation::TAY:
            case JitOperation::TSX:
            case JitOperation::TXA:
            case JitOperation::TXS:
            case JitOperation::TYA:
                return info.mode == JitAddressMode::Implied;

            default:
                return false;
        }
    };

    if(!enqueue(ReadWord(Jit6502Constants::ResetVector)) ||
       !enqueue(ReadWord(Jit6502Constants::NmiVector)) ||
       !enqueue(ReadWord(Jit6502Constants::IrqVector)))
    {
        compilationOk = false;
    }

    while(queueRead < queueWrite && compilationOk)
    {
        uint16_t start = queue[queueRead++];
        entryState[start] = 2;

        uint16_t pc = start;
        unsigned int walked = 0;

        Jit6502Compiler::Instruction instructions[
            Jit6502Constants::MaximumInstructionsPerBlock
        ];

        size_t count = 0;

        auto flush = [&]() -> bool
        {
            if(count == 0)
                return true;

            bool result = m_JitExecution.CompileBlock(instructions, count);
            count = 0;

            return result;
        };

        while(walked < Jit6502Constants::AddressCount && compilationOk)
        {
            if(walked != 0 && pc == start)
                break;

            if(pc != start && entryState[pc] != 0)
                break;

            uint8_t opcode = m_Memory[pc];
            const OpcodeInfo& info = m_OpcodeTable[opcode];

            uint8_t instructionSize = getInstructionSize(info);
            uint16_t next = (uint16_t)(pc + instructionSize);

            bool isBranch = false;

            switch(info.operation)
            {
                case BCC:
                case BCS:
                case BEQ:
                case BMI:
                case BNE:
                case BPL:
                case BVC:
                case BVS:
                    isBranch = true;
                    break;

                default:
                    break;
            }

            bool isControlFlow =
                isBranch ||
                info.operation == JMP ||
                info.operation == JSR ||
                info.operation == RTS ||
                info.operation == RTI ||
                info.operation == BRK;

            if(isControlFlow)
            {
                if(!flush())
                {
                    compilationOk = false;
                    break;
                }

                Jit6502Compiler::Instruction instruction;
                instruction.instructionPC = pc;
                instruction.operand = 0;
                instruction.opcode = opcode;
                instruction.operation = (uint8_t)info.operation;
                instruction.mode = (uint8_t)info.mode;
                instruction.cycles = info.cycles;
                instruction.flags = info.flags;

                if(isBranch)
                {
                    uint8_t displacement = m_Memory[(uint16_t)(pc + 1)];

                    int32_t relative = (displacement & 0x80)
                        ? (int32_t)displacement - 256
                        : (int32_t)displacement;

                    uint16_t target = (uint16_t)(next + relative);

                    instruction.operand = displacement;

                    if(!m_JitExecution.CompileBlock(&instruction, 1))
                    {
                        compilationOk = false;
                        break;
                    }

                    if(!enqueue(target) || !enqueue(next))
                        compilationOk = false;
                }
                else if(info.operation == JSR)
                {
                    uint16_t target = (uint16_t)(
                        m_Memory[(uint16_t)(pc + 1)] |
                        ((uint16_t)m_Memory[(uint16_t)(pc + 2)] << 8)
                    );

                    instruction.operand = target;

                    if(!m_JitExecution.CompileBlock(&instruction, 1))
                    {
                        compilationOk = false;
                        break;
                    }

                    if(!enqueue(target) || !enqueue(next))
                        compilationOk = false;
                }
                else if(info.operation == JMP)
                {
                    uint16_t target;

                    if(info.mode == Absolute)
                    {
                        target = (uint16_t)(
                            m_Memory[(uint16_t)(pc + 1)] |
                            ((uint16_t)m_Memory[(uint16_t)(pc + 2)] << 8)
                        );
                    }
                    else if(info.mode == Indirect)
                    {
                        uint16_t pointer = (uint16_t)(
                            m_Memory[(uint16_t)(pc + 1)] |
                            ((uint16_t)m_Memory[(uint16_t)(pc + 2)] << 8)
                        );

                        // Preserve the NMOS 6502 indirect JMP page-wrap behavior.
                        uint16_t highAddress = (uint16_t)(
                            (pointer & Jit6502Constants::PageMask) |
                            ((pointer + 1) & Jit6502Constants::ZeroPageMask)
                        );

                        target = (uint16_t)(
                            m_Memory[pointer] |
                            ((uint16_t)m_Memory[highAddress] << 8)
                        );
                    }
                    else
                    {
                        compilationOk = false;
                        break;
                    }

                    instruction.operand = info.mode == Absolute
                        ? target
                        : (uint16_t)(
                            m_Memory[(uint16_t)(pc + 1)] |
                            ((uint16_t)m_Memory[(uint16_t)(pc + 2)] << 8)
                        );

                    if(!m_JitExecution.CompileBlock(&instruction, 1))
                    {
                        compilationOk = false;
                        break;
                    }

                    if(!enqueue(target))
                        compilationOk = false;
                }
                else if(info.operation == RTS || info.operation == RTI)
                {
                    // The destination is determined at runtime from the stack.
                    if(!m_JitExecution.CompileBlock(&instruction, 1))
                    {
                        compilationOk = false;
                        break;
                    }
                }
                else if(info.operation == BRK)
                {
                    // BRK remains interpreter-only for now.
                    if(!enqueue(ReadWord(Jit6502Constants::IrqVector)) ||
                    !enqueue(next))
                    {
                        compilationOk = false;
                    }
                }

                break;
            }

            if(isNativeSupported(info))
            {
                if(count == Jit6502Constants::MaximumInstructionsPerBlock &&
                   !flush())
                {
                    compilationOk = false;
                    break;
                }

                Jit6502Compiler::Instruction& instruction = instructions[count];

                instruction.instructionPC = pc;
                instruction.opcode = opcode;
                instruction.operation = (uint8_t)info.operation;
                instruction.mode = (uint8_t)info.mode;
                instruction.cycles = info.cycles;
                instruction.flags = info.flags;

                if(instructionSize == Jit6502Constants::ImmediateInstructionSize)
                {
                    instruction.operand = m_Memory[(uint16_t)(pc + 1)];
                }
                else if(instructionSize == Jit6502Constants::AbsoluteInstructionSize)
                {
                    instruction.operand = (uint16_t)(
                        m_Memory[(uint16_t)(pc + 1)] |
                        ((uint16_t)m_Memory[(uint16_t)(pc + 2)] << 8)
                    );
                }
                else
                {
                    instruction.operand = 0;
                }

                ++count;
            }
            else
            {
                if(!flush())
                {
                    compilationOk = false;
                    break;
                }
            }

            pc = next;
            ++walked;
        }

        if(compilationOk && !flush())
            compilationOk = false;
    }

    free(entryState);
    free(queue);

    return compilationOk;
}

uint8_t Jit6502::ExecuteInstruction()
{
    m_InstructionPC = m_PC;
    m_Opcode = Fetch();

    const OpcodeInfo& info = m_OpcodeTable[m_Opcode];
    EffectiveAddress ea = DecodeAddress(info);

    m_InstructionCycles = info.cycles;

    Execute(info.operation, info.mode, ea);

    if((info.flags & PagePenalty) && ea.pageCrossed)
        ++m_InstructionCycles;

    return m_InstructionCycles;
}

uint32_t Jit6502::Run(uint32_t cycleBudget)
{
    uint32_t consumed = 0;

    m_Context.CycleBudget = cycleBudget;

    while(consumed < cycleBudget)
    {
        if(m_Cycles)
        {
            uint32_t remaining = cycleBudget - consumed;
            uint32_t idle = m_Cycles < remaining ? m_Cycles : remaining;

            m_Cycles = (uint8_t)(m_Cycles - idle);
            consumed += idle;
        }
        else
        {
            uint32_t nativeCycles = 0;
            uint32_t remaining = cycleBudget - consumed;

            if(m_JitExecution.Execute(m_Context, remaining, nativeCycles))
            {
                m_InstructionCycles = 0;
                consumed += nativeCycles;
            }
            else
            {
                consumed += ExecuteInstruction();
            }
        }
    }

    m_Context.CycleBudget = 0;

    return consumed;
}

void Jit6502::Reset()
{
    m_A = 0;
    m_X = 0;
    m_Y = 0;
    m_SP = Jit6502Constants::StackInitialPointer;
    m_P = JitFlag::FlagUnused | JitFlag::FlagInterruptDisable;
    m_Opcode = 0;
    m_PC = ReadWord(Jit6502Constants::ResetVector);
    m_InstructionCycles = 0;
    m_Cycles = Jit6502Constants::ResetCycles;
    m_InstructionPC = m_PC;
    m_Context.CycleBudget = 0;
}

void Jit6502::IRQ()
{
    if(GetFlag(JitFlag::FlagInterruptDisable))
        return;

    Push((uint8_t)(m_PC >> 8));
    Push((uint8_t)m_PC);
    Push((uint8_t)((m_P & ~JitFlag::FlagBreak) | JitFlag::FlagUnused));

    SetFlag(JitFlag::FlagInterruptDisable, true);
    m_PC = ReadWord(Jit6502Constants::IrqVector);
    m_InstructionCycles = 0;
    m_Cycles = Jit6502Constants::InterruptCycles;
}

void Jit6502::NMI()
{
    Push((uint8_t)(m_PC >> 8));
    Push((uint8_t)m_PC);
    Push((uint8_t)((m_P & ~JitFlag::FlagBreak) | JitFlag::FlagUnused));

    SetFlag(JitFlag::FlagInterruptDisable, true);
    m_PC = ReadWord(Jit6502Constants::NmiVector);
    m_InstructionCycles = 0;
    m_Cycles = Jit6502Constants::InterruptCycles;
}

void Jit6502::SetPC(uint16_t address)
{
    m_PC = address;
    m_Cycles = 0;
}

void Jit6502::SetVector(uint16_t address, uint16_t target)
{
    m_Memory[address] = (uint8_t)target;
    m_Memory[(uint16_t)(address + 1)] = (uint8_t)(target >> 8);
}

void Jit6502::Load(uint16_t address, const uint8_t* data, size_t size)
{
    if(size > Jit6502Constants::MemorySize - address)
        size = Jit6502Constants::MemorySize - address;

    memcpy(m_Memory + address, data, size);
}

void Jit6502::ClearMemory(uint8_t value)
{
    memset(m_Memory, value, sizeof(m_Memory));
}

uint8_t Jit6502::ReadData(uint16_t address) const
{
    if(address >= Jit6502Constants::IoAddressStart &&
       address <= Jit6502Constants::IoAddressEnd &&
       m_IoReadHandler)
    {
        uint8_t value;

        if(m_IoReadHandler(m_IoContext, address, value))
            return value;
    }

    return m_Memory[address];
}

void Jit6502::WriteData(uint16_t address, uint8_t value)
{
    if(((address >= Jit6502Constants::IoAddressStart &&
         address <= Jit6502Constants::IoAddressEnd) ||
        address >= Jit6502Constants::CartridgeRamAddress) &&
       m_IoWriteHandler)
    {
        if(m_IoWriteHandler(m_IoContext, address, value))
            return;
    }

    m_Memory[address] = value;
}

uint8_t Jit6502::Read(uint16_t address) const
{
    return ReadData(address);
}

void Jit6502::Write(uint16_t address, uint8_t value)
{
    WriteData(address, value);
}

uint8_t* Jit6502::Memory()
{
    return m_Memory;
}

const uint8_t* Jit6502::Memory() const
{
    return m_Memory;
}

void Jit6502::SetIoHandlers(
    void* context,
    JitIoReadHandler readHandler,
    JitIoWriteHandler writeHandler)
{
    m_IoContext = context;
    m_IoReadHandler = readHandler;
    m_IoWriteHandler = writeHandler;
}

uint8_t Jit6502::A() const
{
    return m_A;
}

uint8_t Jit6502::X() const
{
    return m_X;
}

uint8_t Jit6502::Y() const
{
    return m_Y;
}

uint8_t Jit6502::SP() const
{
    return m_SP;
}

uint16_t Jit6502::PC() const
{
    return m_PC;
}

uint8_t Jit6502::Status() const
{
    return m_P;
}

uint16_t Jit6502::GetInstructionPC() const
{
    return m_InstructionPC;
}

void Jit6502::BeginNativeCompilation()
{
    m_JitExecution.BeginCompilation();
}

bool Jit6502::CompileNativeBlock(
    const Jit6502Compiler::Instruction* instructions,
    size_t count)
{
    return m_JitExecution.CompileBlock(instructions, count);
}

bool Jit6502::IsNativeBlockCompiled(uint16_t address) const
{
    return m_JitExecution.IsCompiled(address);
}

size_t Jit6502::GetNativeBlockCount() const
{
    return m_JitExecution.GetCompiledBlockCount();
}

}

#undef m_A
#undef m_X
#undef m_Y
#undef m_SP
#undef m_P
#undef m_Opcode
#undef m_Cycles
#undef m_PC
#undef m_InstructionPC
#undef m_IoContext
#undef m_IoReadHandler
#undef m_IoWriteHandler

#undef SET
#undef READ