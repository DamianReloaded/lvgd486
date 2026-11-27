#include "Jit6502Compiler.hpp"

#include <stdint.h>

namespace vgdnes
{

namespace
{
    
static uint32_t JitReadIo(Jit6502Context* context, uint32_t address)
{
    uint8_t value = 0;

    if(context->IoReadHandler != 0 &&
       address >= 0x2000 &&
       address <= 0x4017 &&
       context->IoReadHandler(context->IoContext, (uint16_t)address, value))
    {
        return value;
    }

    return context->Memory[address & 0xFFFF];
}

static void JitWriteIo(Jit6502Context* context, uint32_t address, uint32_t value)
{
    uint16_t effectiveAddress = (uint16_t)address;
    uint8_t byteValue = (uint8_t)value;

    if(context->IoWriteHandler != 0)
    {
        if((effectiveAddress >= 0x2000 && effectiveAddress <= 0x4017) ||
           effectiveAddress >= 0x6000)
        {
            if(context->IoWriteHandler(context->IoContext, effectiveAddress, byteValue))
                return;
        }
    }

    context->Memory[effectiveAddress] = byteValue;
}

static uint8_t OperandLength(uint8_t mode)
{
    switch(mode)
    {
        case JitAddressMode::Immediate:
        case JitAddressMode::ZeroPage:
        case JitAddressMode::ZeroPageX:
        case JitAddressMode::ZeroPageY:
        case JitAddressMode::Relative:
        case JitAddressMode::IndirectX:
        case JitAddressMode::IndirectY:
            return 1;

        case JitAddressMode::Absolute:
        case JitAddressMode::AbsoluteX:
        case JitAddressMode::AbsoluteY:
        case JitAddressMode::Indirect:
            return 2;

        default:
            return 0;
    }
}

}

Jit6502Compiler::Jit6502Compiler()
{
}

bool Jit6502Compiler::EmitRawMemoryRead(Jit& jit, JitRegister address, JitRegister destination) const
{
    if(!jit.MovRegMemBaseDisp(EDX, ESI, ContextOffsetMemory))
        return false;

    if(!jit.AddRegReg(EDX, address))
        return false;

    return jit.MovzxReg8MemBaseDisp(destination, EDX, 0);
}

bool Jit6502Compiler::EmitPagePenalty(Jit& jit, JitRegister baseAddress, JitRegister effectiveAddress) const
{
    Jit::Label noPenalty;

    if(!jit.MovRegReg(EAX, baseAddress))
        return false;

    if(!jit.AndRegImm(EAX, 0xFF00))
        return false;

    if(!jit.MovRegReg(ECX, effectiveAddress))
        return false;

    if(!jit.AndRegImm(ECX, 0xFF00))
        return false;

    if(!jit.CmpRegReg(EAX, ECX))
        return false;

    if(!jit.Jump(Equal, noPenalty))
        return false;

    if(!jit.IncReg(EBP))
        return false;

    jit.Bind(noPenalty);
    return true;
}

bool Jit6502Compiler::EmitEffectiveAddress(Jit& jit, const Instruction& instruction) const
{
    switch(instruction.mode)
    {
        case ZeroPage:
            return jit.MovRegImm(EDI, instruction.operand & 0xFF);

        case ZeroPageX:
            if(!jit.MovRegImm(EDI, instruction.operand & 0xFF))
                return false;

            if(!jit.MovzxReg8MemBaseDisp(ECX, ESI, ContextOffsetX))
                return false;

            if(!jit.AddRegReg(EDI, ECX))
                return false;

            return jit.AndRegImm(EDI, 0xFF);

        case ZeroPageY:
            if(!jit.MovRegImm(EDI, instruction.operand & 0xFF))
                return false;

            if(!jit.MovzxReg8MemBaseDisp(ECX, ESI, ContextOffsetY))
                return false;

            if(!jit.AddRegReg(EDI, ECX))
                return false;

            return jit.AndRegImm(EDI, 0xFF);

        case Absolute:
            return jit.MovRegImm(EDI, instruction.operand & 0xFFFF);

        case AbsoluteX:
        case AbsoluteY:
        {
            if(!jit.MovRegImm(EDI, instruction.operand & 0xFFFF))
                return false;

            if(!jit.MovRegReg(EBX, EDI))
                return false;

            if(instruction.mode == AbsoluteX)
            {
                if(!jit.MovzxReg8MemBaseDisp(ECX, ESI, ContextOffsetX))
                    return false;
            }
            else
            {
                if(!jit.MovzxReg8MemBaseDisp(ECX, ESI, ContextOffsetY))
                    return false;
            }

            if(!jit.AddRegReg(EDI, ECX))
                return false;

            if(!jit.AndRegImm(EDI, 0xFFFF))
                return false;

            if((instruction.flags & JitInstructionFlag::PagePenalty) != 0)
                return EmitPagePenalty(jit, EBX, EDI);

            return true;
        }

        case IndirectX:
        {
            if(!jit.MovRegImm(EDI, instruction.operand & 0xFF))
                return false;

            if(!jit.MovzxReg8MemBaseDisp(ECX, ESI, ContextOffsetX))
                return false;

            if(!jit.AddRegReg(EDI, ECX))
                return false;

            if(!jit.AndRegImm(EDI, 0xFF))
                return false;

            if(!EmitRawMemoryRead(jit, EDI, EAX))
                return false;

            if(!jit.IncReg(EDI))
                return false;

            if(!jit.AndRegImm(EDI, 0xFF))
                return false;

            if(!EmitRawMemoryRead(jit, EDI, ECX))
                return false;

            if(!jit.ShlRegImm(ECX, 8))
                return false;

            if(!jit.OrRegReg(EAX, ECX))
                return false;

            if(!jit.MovRegReg(EDI, EAX))
                return false;

            return jit.AndRegImm(EDI, 0xFFFF);
        }

        case IndirectY:
        {
            if(!jit.MovRegImm(EDI, instruction.operand & 0xFF))
                return false;

            if(!EmitRawMemoryRead(jit, EDI, EAX))
                return false;

            if(!jit.IncReg(EDI))
                return false;

            if(!jit.AndRegImm(EDI, 0xFF))
                return false;

            if(!EmitRawMemoryRead(jit, EDI, ECX))
                return false;

            if(!jit.ShlRegImm(ECX, 8))
                return false;

            if(!jit.OrRegReg(EAX, ECX))
                return false;

            if(!jit.MovRegReg(EBX, EAX))
                return false;

            if(!jit.MovRegReg(EDI, EAX))
                return false;

            if(!jit.MovzxReg8MemBaseDisp(ECX, ESI, ContextOffsetY))
                return false;

            if(!jit.AddRegReg(EDI, ECX))
                return false;

            if(!jit.AndRegImm(EDI, 0xFFFF))
                return false;

            if((instruction.flags & JitInstructionFlag::PagePenalty) != 0)
                return EmitPagePenalty(jit, EBX, EDI);

            return true;
        }

        default:
            return false;
    }
}

bool Jit6502Compiler::EmitMemoryRead(Jit& jit, const Instruction&) const
{
    Jit::Label directRead;
    Jit::Label finished;

    if(!jit.CmpRegImm(EDI, 0x2000))
        return false;

    if(!jit.Jump(Below, directRead))
        return false;

    if(!jit.CmpRegImm(EDI, 0x4017))
        return false;

    if(!jit.Jump(Above, directRead))
        return false;

    // I/O read: JitReadIo(context, address).
    if(!jit.PushReg(EDI))
        return false;

    if(!jit.PushReg(ESI))
        return false;

    if(!jit.MovRegImm(EAX, (uint32_t)(uintptr_t)&JitReadIo))
        return false;

    if(!jit.CallReg(EAX))
        return false;

    if(!jit.AddRegImm(ESP, 8))
        return false;

    if(!jit.Jump(finished))
        return false;

    jit.Bind(directRead);

    if(!jit.MovRegMemBaseDisp(EDX, ESI, ContextOffsetMemory))
        return false;

    if(!jit.AddRegReg(EDX, EDI))
        return false;

    if(!jit.MovzxReg8MemBaseDisp(EAX, EDX, 0))
        return false;

    jit.Bind(finished);
    return true;
}

bool Jit6502Compiler::EmitMemoryWrite(Jit& jit, const Instruction&) const
{
    Jit::Label checkCartridge;
    Jit::Label mappedWrite;
    Jit::Label finished;

    if(!jit.CmpRegImm(EDI, 0x2000))
        return false;

    if(!jit.Jump(Below, checkCartridge))
        return false;

    if(!jit.CmpRegImm(EDI, 0x4017))
        return false;

    if(!jit.Jump(Above, checkCartridge))
        return false;

    jit.Bind(mappedWrite);

    // JitWriteIo(context, address, value).
    if(!jit.PushReg(EBX))
        return false;

    if(!jit.PushReg(EDI))
        return false;

    if(!jit.PushReg(ESI))
        return false;

    if(!jit.MovRegImm(EAX, (uint32_t)(uintptr_t)&JitWriteIo))
        return false;

    if(!jit.CallReg(EAX))
        return false;

    if(!jit.AddRegImm(ESP, 12))
        return false;

    if(!jit.Jump(finished))
        return false;

    jit.Bind(checkCartridge);

    if(!jit.CmpRegImm(EDI, 0x6000))
        return false;

    if(!jit.Jump(AboveOrEqual, mappedWrite))
        return false;

    // Direct RAM write.
    if(!jit.MovRegMemBaseDisp(EDX, ESI, ContextOffsetMemory))
        return false;

    if(!jit.AddRegReg(EDX, EDI))
        return false;

    if(!jit.MovMemReg8BaseDisp(EDX, 0, EBX))
        return false;

    jit.Bind(finished);
    return true;
}

bool Jit6502Compiler::EmitReadOperand(Jit& jit, const Instruction& instruction) const
{
    if(instruction.mode == Immediate)
        return jit.MovRegImm(EAX, instruction.operand & 0xFF);

    if(!EmitEffectiveAddress(jit, instruction))
        return false;

    return EmitMemoryRead(jit, instruction);
}

bool Jit6502Compiler::EmitSetFlag(Jit& jit, uint8_t flag, bool value) const
{
    if(!jit.MovzxReg8MemBaseDisp(ECX, ESI, ContextOffsetP))
        return false;

    if(!jit.AndRegImm(ECX, (uint32_t)(~flag & 0xFF)))
        return false;

    if(value && !jit.OrRegImm(ECX, flag))
        return false;

    return jit.MovMemReg8BaseDisp(ESI, ContextOffsetP, ECX);
}

bool Jit6502Compiler::EmitSetFlagFromTest(Jit& jit, JitRegister value, uint32_t mask, uint8_t flag, bool setWhenNonzero) const
{
    Jit::Label setFlag;
    Jit::Label finished;

    if(!jit.TestRegImm(value, mask))
        return false;

    if(!jit.Jump(setWhenNonzero ? NotEqual : Equal, setFlag))
        return false;

    if(!EmitSetFlag(jit, flag, false))
        return false;

    if(!jit.Jump(finished))
        return false;

    jit.Bind(setFlag);

    if(!EmitSetFlag(jit, flag, true))
        return false;

    jit.Bind(finished);
    return true;
}

bool Jit6502Compiler::EmitSetFlagFromCompare(Jit& jit, JitRegister left, JitRegister right, uint8_t flag, JitCondition condition) const
{
    Jit::Label setFlag;
    Jit::Label finished;

    if(!jit.CmpRegReg(left, right))
        return false;

    if(!jit.Jump(condition, setFlag))
        return false;

    if(!EmitSetFlag(jit, flag, false))
        return false;

    if(!jit.Jump(finished))
        return false;

    jit.Bind(setFlag);

    if(!EmitSetFlag(jit, flag, true))
        return false;

    jit.Bind(finished);
    return true;
}

bool Jit6502Compiler::EmitSetZeroNegative(Jit& jit, JitRegister value) const
{
    Jit::Label nonzero;
    Jit::Label nonnegative;

    if(!jit.MovzxReg8MemBaseDisp(ECX, ESI, ContextOffsetP))
        return false;

    if(!jit.AndRegImm(ECX, ~(FlagZero | FlagNegative) & 0xFF))
        return false;

    if(!jit.TestRegReg(value, value))
        return false;

    if(!jit.Jump(NotEqual, nonzero))
        return false;

    if(!jit.OrRegImm(ECX, FlagZero))
        return false;

    jit.Bind(nonzero);

    if(!jit.TestRegImm(value, FlagNegative))
        return false;

    if(!jit.Jump(Equal, nonnegative))
        return false;

    if(!jit.OrRegImm(ECX, FlagNegative))
        return false;

    jit.Bind(nonnegative);

    return jit.MovMemReg8BaseDisp(ESI, ContextOffsetP, ECX);
}

bool Jit6502Compiler::EmitLoad(Jit& jit, const Instruction& instruction) const
{
    int32_t destinationOffset;

    switch(instruction.operation)
    {
        case JitOperation::LDA:
            destinationOffset = ContextOffsetA;
            break;

        case JitOperation::LDX:
            destinationOffset = ContextOffsetX;
            break;

        case JitOperation::LDY:
            destinationOffset = ContextOffsetY;
            break;

        default:
            return false;
    }

    if(!EmitReadOperand(jit, instruction))
        return false;

    if(!jit.MovMemReg8BaseDisp(ESI, destinationOffset, EAX))
        return false;

    return EmitSetZeroNegative(jit, EAX);
}

bool Jit6502Compiler::EmitStore(Jit& jit, const Instruction& instruction) const
{
    int32_t sourceOffset;

    switch(instruction.operation)
    {
        case JitOperation::STA:
            sourceOffset = ContextOffsetA;
            break;

        case JitOperation::STX:
            sourceOffset = ContextOffsetX;
            break;

        case JitOperation::STY:
            sourceOffset = ContextOffsetY;
            break;

        default:
            return false;
    }

    if(!EmitEffectiveAddress(jit, instruction))
        return false;

    if(!jit.MovzxReg8MemBaseDisp(EBX, ESI, sourceOffset))
        return false;

    return EmitMemoryWrite(jit, instruction);
}

bool Jit6502Compiler::EmitLogical(Jit& jit, const Instruction& instruction) const
{
    if(!EmitReadOperand(jit, instruction))
        return false;

    if(!jit.MovzxReg8MemBaseDisp(ECX, ESI, ContextOffsetA))
        return false;

    switch(instruction.operation)
    {
        case JitOperation::AND:
            if(!jit.AndRegReg(EAX, ECX))
                return false;
            break;

        case JitOperation::ORA:
            if(!jit.OrRegReg(EAX, ECX))
                return false;
            break;

        case JitOperation::EOR:
            if(!jit.XorRegReg(EAX, ECX))
                return false;
            break;

        default:
            return false;
    }

    if(!jit.MovMemReg8BaseDisp(ESI, ContextOffsetA, EAX))
        return false;

    return EmitSetZeroNegative(jit, EAX);
}

bool Jit6502Compiler::EmitArithmetic(Jit& jit, const Instruction& instruction) const
{
    Jit::Label noCarryIn;
    Jit::Label noBorrow;
    Jit::Label noOverflow;
    Jit::Label overflowFinished;

    if(!EmitReadOperand(jit, instruction))
        return false;

    if(!jit.MovRegReg(ECX, EAX))
        return false;

    if(!jit.MovzxReg8MemBaseDisp(EBX, ESI, ContextOffsetA))
        return false;

    if(instruction.operation == JitOperation::ADC)
    {
        // EDX = A + operand + carry.
        if(!jit.MovRegReg(EDX, EBX))
            return false;

        if(!jit.AddRegReg(EDX, ECX))
            return false;

        if(!jit.MovzxReg8MemBaseDisp(EAX, ESI, ContextOffsetP))
            return false;

        if(!jit.TestRegImm(EAX, FlagCarry))
            return false;

        if(!jit.Jump(Equal, noCarryIn))
            return false;

        if(!jit.IncReg(EDX))
            return false;

        jit.Bind(noCarryIn);

        // Preserve the full sum while calculating overflow.
        if(!jit.MovRegReg(EAX, EDX))
            return false;

        if(!jit.AndRegImm(EAX, 0xFF))
            return false;

        if(!jit.PushReg(EDX))
            return false;

        // ADC overflow: ~(A ^ operand) & (A ^ result) & 0x80.
        if(!jit.MovRegReg(EDX, EBX))
            return false;

        if(!jit.XorRegReg(EDX, ECX))
            return false;

        if(!jit.TestRegImm(EDX, 0x80))
            return false;

        if(!jit.Jump(NotEqual, noOverflow))
            return false;

        if(!jit.MovRegReg(EDX, EBX))
            return false;

        if(!jit.XorRegReg(EDX, EAX))
            return false;

        if(!jit.TestRegImm(EDX, 0x80))
            return false;

        if(!jit.Jump(Equal, noOverflow))
            return false;

        if(!EmitSetFlag(jit, FlagOverflow, true))
            return false;

        if(!jit.Jump(overflowFinished))
            return false;

        jit.Bind(noOverflow);

        if(!EmitSetFlag(jit, FlagOverflow, false))
            return false;

        jit.Bind(overflowFinished);

        if(!jit.PopReg(EDX))
            return false;

        // Carry is set when the full sum exceeds 255.
        {
            Jit::Label setCarry;
            Jit::Label carryFinished;

            if(!jit.CmpRegImm(EDX, 0xFF))
                return false;

            if(!jit.Jump(Above, setCarry))
                return false;

            if(!EmitSetFlag(jit, FlagCarry, false))
                return false;

            if(!jit.Jump(carryFinished))
                return false;

            jit.Bind(setCarry);

            if(!EmitSetFlag(jit, FlagCarry, true))
                return false;

            jit.Bind(carryFinished);
        }
    }
    else if(instruction.operation == JitOperation::SBC)
    {
        // ECX retains the original operand.
        // EDX = operand + (1 - carry).
        if(!jit.MovRegReg(EDX, ECX))
            return false;

        if(!jit.MovzxReg8MemBaseDisp(EAX, ESI, ContextOffsetP))
            return false;

        if(!jit.TestRegImm(EAX, FlagCarry))
            return false;

        if(!jit.Jump(NotEqual, noBorrow))
            return false;

        if(!jit.IncReg(EDX))
            return false;

        jit.Bind(noBorrow);

        // Result is an 8-bit subtraction.
        if(!jit.MovRegReg(EAX, EBX))
            return false;

        if(!jit.SubRegReg(EAX, EDX))
            return false;

        if(!jit.AndRegImm(EAX, 0xFF))
            return false;

        // Preserve adjusted operand while calculating overflow.
        if(!jit.PushReg(EDX))
            return false;

        // SBC overflow: (A ^ operand) & (A ^ result) & 0x80.
        if(!jit.MovRegReg(EDX, EBX))
            return false;

        if(!jit.XorRegReg(EDX, ECX))
            return false;

        if(!jit.TestRegImm(EDX, 0x80))
            return false;

        if(!jit.Jump(Equal, noOverflow))
            return false;

        if(!jit.MovRegReg(EDX, EBX))
            return false;

        if(!jit.XorRegReg(EDX, EAX))
            return false;

        if(!jit.TestRegImm(EDX, 0x80))
            return false;

        if(!jit.Jump(Equal, noOverflow))
            return false;

        if(!EmitSetFlag(jit, FlagOverflow, true))
            return false;

        if(!jit.Jump(overflowFinished))
            return false;

        jit.Bind(noOverflow);

        if(!EmitSetFlag(jit, FlagOverflow, false))
            return false;

        jit.Bind(overflowFinished);

        if(!jit.PopReg(EDX))
            return false;

        // SBC carry means no borrow: A >= operand + borrow.
        if(!EmitSetFlagFromCompare(jit, EBX, EDX, FlagCarry, AboveOrEqual))
            return false;
    }
    else
    {
        return false;
    }

    if(!jit.MovMemReg8BaseDisp(ESI, ContextOffsetA, EAX))
        return false;

    return EmitSetZeroNegative(jit, EAX);
}

bool Jit6502Compiler::EmitCompare(Jit& jit, const Instruction& instruction) const
{
    int32_t sourceOffset;

    switch(instruction.operation)
    {
        case JitOperation::CMP:
            sourceOffset = ContextOffsetA;
            break;

        case JitOperation::CPX:
            sourceOffset = ContextOffsetX;
            break;

        case JitOperation::CPY:
            sourceOffset = ContextOffsetY;
            break;

        default:
            return false;
    }

    if(!EmitReadOperand(jit, instruction))
        return false;

    if(!jit.MovRegReg(ECX, EAX))
        return false;

    if(!jit.MovzxReg8MemBaseDisp(EBX, ESI, sourceOffset))
        return false;

    if(!jit.MovRegReg(EDX, EBX))
        return false;

    if(!jit.SubRegReg(EDX, ECX))
        return false;

    if(!jit.AndRegImm(EDX, 0xFF))
        return false;

    if(!EmitSetFlagFromCompare(jit, EBX, ECX, FlagCarry, AboveOrEqual))
        return false;

    return EmitSetZeroNegative(jit, EDX);
}

bool Jit6502Compiler::EmitBit(Jit& jit, const Instruction& instruction) const
{
    if(!EmitReadOperand(jit, instruction))
        return false;

    if(!jit.MovRegReg(EBX, EAX))
        return false;

    if(!jit.MovzxReg8MemBaseDisp(ECX, ESI, ContextOffsetA))
        return false;

    if(!jit.AndRegReg(ECX, EBX))
        return false;

    if(!EmitSetFlagFromTest(jit, ECX, 0xFF, FlagZero, false))
        return false;

    if(!EmitSetFlagFromTest(jit, EBX, 0x80, FlagNegative, true))
        return false;

    return EmitSetFlagFromTest(jit, EBX, 0x40, FlagOverflow, true);
}

bool Jit6502Compiler::EmitShift(Jit& jit, const Instruction& instruction) const
{
    Jit::Label noRotateCarry;
    Jit::Label rotateFinished;

    bool accumulator = instruction.mode == Accumulator;

    if(accumulator)
    {
        if(!jit.MovzxReg8MemBaseDisp(EAX, ESI, ContextOffsetA))
            return false;
    }
    else
    {
        if(!EmitEffectiveAddress(jit, instruction))
            return false;

        if(!EmitMemoryRead(jit, instruction))
            return false;
    }

    if(!jit.MovRegReg(EBX, EAX))
        return false;

    switch(instruction.operation)
    {
        case JitOperation::ASL:
            if(!jit.ShlRegImm(EAX, 1))
                return false;
            break;

        case JitOperation::LSR:
            if(!jit.ShrRegImm(EAX, 1))
                return false;
            break;

        case JitOperation::ROL:
        case JitOperation::ROR:
        {
            if(!jit.MovzxReg8MemBaseDisp(ECX, ESI, ContextOffsetP))
                return false;

            if(!jit.TestRegImm(ECX, FlagCarry))
                return false;

            if(!jit.Jump(Equal, noRotateCarry))
                return false;

            if(instruction.operation == JitOperation::ROL)
            {
                if(!jit.ShlRegImm(EAX, 1))
                    return false;

                if(!jit.OrRegImm(EAX, 1))
                    return false;
            }
            else
            {
                if(!jit.ShrRegImm(EAX, 1))
                    return false;

                if(!jit.OrRegImm(EAX, 0x80))
                    return false;
            }

            if(!jit.Jump(rotateFinished))
                return false;

            jit.Bind(noRotateCarry);

            if(instruction.operation == JitOperation::ROL)
            {
                if(!jit.ShlRegImm(EAX, 1))
                    return false;
            }
            else
            {
                if(!jit.ShrRegImm(EAX, 1))
                    return false;
            }

            jit.Bind(rotateFinished);
            break;
        }

        default:
            return false;
    }

    if(!jit.AndRegImm(EAX, 0xFF))
        return false;

    uint32_t carryMask = (instruction.operation == JitOperation::ASL || instruction.operation == JitOperation::ROL) ? 0x80 : 0x01;

    if(!EmitSetFlagFromTest(jit, EBX, carryMask, FlagCarry, true))
        return false;

    if(!EmitSetZeroNegative(jit, EAX))
        return false;

    if(accumulator)
        return jit.MovMemReg8BaseDisp(ESI, ContextOffsetA, EAX);

    if(!jit.MovRegReg(EBX, EAX))
        return false;

    return EmitMemoryWrite(jit, instruction);
}

bool Jit6502Compiler::EmitIncrementDecrement(Jit& jit, const Instruction& instruction) const
{
    if(!EmitEffectiveAddress(jit, instruction))
        return false;

    if(!EmitMemoryRead(jit, instruction))
        return false;

    if(instruction.operation == JitOperation::INC)
    {
        if(!jit.IncReg(EAX))
            return false;
    }
    else if(instruction.operation == JitOperation::DEC)
    {
        if(!jit.DecReg(EAX))
            return false;
    }
    else
    {
        return false;
    }

    if(!jit.AndRegImm(EAX, 0xFF))
        return false;

    if(!EmitSetZeroNegative(jit, EAX))
        return false;

    if(!jit.MovRegReg(EBX, EAX))
        return false;

    return EmitMemoryWrite(jit, instruction);
}

bool Jit6502Compiler::EmitStack(Jit& jit, const Instruction& instruction) const
{
    bool push = instruction.operation == JitOperation::PHA || instruction.operation == JitOperation::PHP;

    if(push)
    {
        if(instruction.operation == JitOperation::PHA)
        {
            if(!jit.MovzxReg8MemBaseDisp(EBX, ESI, ContextOffsetA))
                return false;
        }
        else
        {
            if(!jit.MovzxReg8MemBaseDisp(EBX, ESI, ContextOffsetP))
                return false;

            if(!jit.OrRegImm(EBX, FlagBreak | FlagUnused))
                return false;
        }

        if(!jit.MovzxReg8MemBaseDisp(ECX, ESI, ContextOffsetSP))
            return false;

        if(!jit.MovRegReg(EDI, ECX))
            return false;

        if(!jit.AddRegImm(EDI, 0x100))
            return false;

        if(!jit.MovRegMemBaseDisp(EDX, ESI, ContextOffsetMemory))
            return false;

        if(!jit.AddRegReg(EDX, EDI))
            return false;

        if(!jit.MovMemReg8BaseDisp(EDX, 0, EBX))
            return false;

        if(!jit.DecReg(ECX))
            return false;

        return jit.MovMemReg8BaseDisp(ESI, ContextOffsetSP, ECX);
    }

    if(instruction.operation != JitOperation::PLA && instruction.operation != JitOperation::PLP)
        return false;

    if(!jit.MovzxReg8MemBaseDisp(ECX, ESI, ContextOffsetSP))
        return false;

    if(!jit.IncReg(ECX))
        return false;

    if(!jit.AndRegImm(ECX, 0xFF))
        return false;

    if(!jit.MovMemReg8BaseDisp(ESI, ContextOffsetSP, ECX))
        return false;

    if(!jit.MovRegReg(EDI, ECX))
        return false;

    if(!jit.AddRegImm(EDI, 0x100))
        return false;

    if(!jit.MovRegMemBaseDisp(EDX, ESI, ContextOffsetMemory))
        return false;

    if(!jit.AddRegReg(EDX, EDI))
        return false;

    if(!jit.MovzxReg8MemBaseDisp(EAX, EDX, 0))
        return false;

    if(instruction.operation == JitOperation::PLA)
    {
        if(!jit.MovMemReg8BaseDisp(ESI, ContextOffsetA, EAX))
            return false;

        return EmitSetZeroNegative(jit, EAX);
    }

    // PLP: B is cleared and the unused status bit is always set.
    if(!jit.AndRegImm(EAX, 0xCF))
        return false;

    if(!jit.OrRegImm(EAX, FlagUnused))
        return false;

    return jit.MovMemReg8BaseDisp(ESI, ContextOffsetP, EAX);
}

bool Jit6502Compiler::EmitImplied(Jit& jit, const Instruction& instruction) const
{
    int32_t sourceOffset = -1;
    int32_t destinationOffset = -1;
    bool updateZeroNegative = false;
    bool increment = false;

    switch(instruction.operation)
    {
        case JitOperation::CLC:
            return EmitSetFlag(jit, FlagCarry, false);

        case JitOperation::SEC:
            return EmitSetFlag(jit, FlagCarry, true);

        case JitOperation::CLD:
            return EmitSetFlag(jit, FlagDecimal, false);

        case JitOperation::SED:
            return EmitSetFlag(jit, FlagDecimal, true);

        case JitOperation::CLI:
            return EmitSetFlag(jit, FlagInterruptDisable, false);

        case JitOperation::SEI:
            return EmitSetFlag(jit, FlagInterruptDisable, true);

        case JitOperation::CLV:
            return EmitSetFlag(jit, FlagOverflow, false);

        case JitOperation::NOP:
            return true;

        case JitOperation::DEX:
            sourceOffset = ContextOffsetX;
            destinationOffset = ContextOffsetX;
            break;

        case JitOperation::DEY:
            sourceOffset = ContextOffsetY;
            destinationOffset = ContextOffsetY;
            break;

        case JitOperation::INX:
            sourceOffset = ContextOffsetX;
            destinationOffset = ContextOffsetX;
            increment = true;
            break;

        case JitOperation::INY:
            sourceOffset = ContextOffsetY;
            destinationOffset = ContextOffsetY;
            increment = true;
            break;

        case JitOperation::TAX:
            sourceOffset = ContextOffsetA;
            destinationOffset = ContextOffsetX;
            updateZeroNegative = true;
            break;

        case JitOperation::TAY:
            sourceOffset = ContextOffsetA;
            destinationOffset = ContextOffsetY;
            updateZeroNegative = true;
            break;

        case JitOperation::TXA:
            sourceOffset = ContextOffsetX;
            destinationOffset = ContextOffsetA;
            updateZeroNegative = true;
            break;

        case JitOperation::TYA:
            sourceOffset = ContextOffsetY;
            destinationOffset = ContextOffsetA;
            updateZeroNegative = true;
            break;

        case JitOperation::TSX:
            sourceOffset = ContextOffsetSP;
            destinationOffset = ContextOffsetX;
            updateZeroNegative = true;
            break;

        case JitOperation::TXS:
            sourceOffset = ContextOffsetX;
            destinationOffset = ContextOffsetSP;
            break;

        default:
            return false;
    }

    if(!jit.MovzxReg8MemBaseDisp(EAX, ESI, sourceOffset))
        return false;

    if(increment)
    {
        if(!jit.IncReg(EAX))
            return false;
    }
    else if(instruction.operation == JitOperation::DEX || instruction.operation == JitOperation::DEY)
    {
        if(!jit.DecReg(EAX))
            return false;
    }

    if(!jit.AndRegImm(EAX, 0xFF))
        return false;

    if(!jit.MovMemReg8BaseDisp(ESI, destinationOffset, EAX))
        return false;

    if(updateZeroNegative)
        return EmitSetZeroNegative(jit, EAX);

    if(instruction.operation == JitOperation::DEX ||
       instruction.operation == JitOperation::DEY ||
       instruction.operation == JitOperation::INX ||
       instruction.operation == JitOperation::INY)
    {
        return EmitSetZeroNegative(jit, EAX);
    }

    return true;
}

bool Jit6502Compiler::EmitInstructionCompletion(Jit& jit, const Instruction& instruction) const
{
    uint8_t operandLength = OperandLength(instruction.mode);
    uint16_t nextPC = (uint16_t)(instruction.instructionPC + 1 + operandLength);

    if(!jit.MovMemImm16BaseDisp(ESI, ContextOffsetInstructionPC, instruction.instructionPC))
        return false;

    return jit.MovMemImm16BaseDisp(ESI, ContextOffsetPC, nextPC);
}

bool Jit6502Compiler::EmitInstruction(Jit& jit, const Instruction& instruction) const
{
    if(instruction.cycles == 0)
        return false;

    switch(instruction.operation)
    {
        case JitOperation::BCC:
        case JitOperation::BCS:
        case JitOperation::BEQ:
        case JitOperation::BMI:
        case JitOperation::BNE:
        case JitOperation::BPL:
        case JitOperation::BVC:
        case JitOperation::BVS:
            return EmitBranch(jit, instruction);
        case JitOperation::JMP:
        case JitOperation::JSR:
        case JitOperation::RTS:
        case JitOperation::RTI:
            return EmitControlFlow(jit, instruction);
        default:
            break;
    }

    if(!jit.AddRegImm(EBP, instruction.cycles))
        return false;

    switch(instruction.operation)
    {
        case JitOperation::LDA:
        case JitOperation::LDX:
        case JitOperation::LDY:
            if(!EmitLoad(jit, instruction))
                return false;
            break;

        case JitOperation::STA:
        case JitOperation::STX:
        case JitOperation::STY:
            if(!EmitStore(jit, instruction))
                return false;
            break;

        case JitOperation::AND:
        case JitOperation::ORA:
        case JitOperation::EOR:
            if(!EmitLogical(jit, instruction))
                return false;
            break;

        case JitOperation::ADC:
        case JitOperation::SBC:
            if(!EmitArithmetic(jit, instruction))
                return false;
            break;

        case JitOperation::CMP:
        case JitOperation::CPX:
        case JitOperation::CPY:
            if(!EmitCompare(jit, instruction))
                return false;
            break;

        case JitOperation::BIT:
            if(!EmitBit(jit, instruction))
                return false;
            break;

        case JitOperation::ASL:
        case JitOperation::LSR:
        case JitOperation::ROL:
        case JitOperation::ROR:
            if(!EmitShift(jit, instruction))
                return false;
            break;

        case JitOperation::INC:
        case JitOperation::DEC:
            if(!EmitIncrementDecrement(jit, instruction))
                return false;
            break;

        case JitOperation::CLC:
        case JitOperation::SEC:
        case JitOperation::CLD:
        case JitOperation::SED:
        case JitOperation::CLI:
        case JitOperation::SEI:
        case JitOperation::CLV:
        case JitOperation::DEX:
        case JitOperation::DEY:
        case JitOperation::INX:
        case JitOperation::INY:
        case JitOperation::TAX:
        case JitOperation::TAY:
        case JitOperation::TXA:
        case JitOperation::TYA:
        case JitOperation::TSX:
        case JitOperation::TXS:
        case JitOperation::NOP:
            if(instruction.mode != Implied || !EmitImplied(jit, instruction))
                return false;
            break;

        case JitOperation::PHA:
        case JitOperation::PHP:
        case JitOperation::PLA:
        case JitOperation::PLP:
            if(instruction.mode != Implied || !EmitStack(jit, instruction))
                return false;
            break;

        default:
            return false;
    }

    return EmitInstructionCompletion(jit, instruction);
}

bool Jit6502Compiler::EmitFinishBlock(Jit& jit) const
{
    return jit.MovRegReg(EAX, EBP);
}

bool Jit6502Compiler::CompileInstruction(Jit& jit, const Instruction& instruction) const
{
    size_t StartPosition = jit.GetPosition();

    if(!jit.BeginFunction())
        return false;

    if(!jit.LoadArgument(ESI, 0))
    {
        jit.SetPosition(StartPosition);
        return false;
    }

    if(!jit.MovRegImm(EBP, 0))
    {
        jit.SetPosition(StartPosition);
        return false;
    }

    if(!EmitInstruction(jit, instruction) ||
       !EmitFinishBlock(jit) ||
       !jit.EndFunction())
    {
        jit.SetPosition(StartPosition);
        return false;
    }

    return true;
}

bool Jit6502Compiler::CompileBlock(Jit& jit, const Instruction* instructions, size_t count) const
{
    if(instructions == 0 || count == 0 ||
    count > Jit6502Constants::MaximumInstructionsPerBlock)
    {
        return false;
    }

    size_t StartPosition = jit.GetPosition();

    if(!jit.BeginFunction())
        return false;

    if(!jit.LoadArgument(ESI, 0))
    {
        jit.SetPosition(StartPosition);
        return false;
    }

    if(!jit.MovRegImm(EBP, 0))
    {
        jit.SetPosition(StartPosition);
        return false;
    }

        for(size_t i = 0; i < count; ++i)
    {
        bool isControlFlow = false;

        switch(instructions[i].operation)
        {
            case JitOperation::BCC:
            case JitOperation::BCS:
            case JitOperation::BEQ:
            case JitOperation::BMI:
            case JitOperation::BNE:
            case JitOperation::BPL:
            case JitOperation::BVC:
            case JitOperation::BVS:
            case JitOperation::JMP:
            case JitOperation::JSR:
            case JitOperation::RTS:
            case JitOperation::RTI:
                isControlFlow = true;
                break;

            default:
                break;
        }

        if(isControlFlow && i != count - 1)
        {
            jit.SetPosition(StartPosition);
            return false;
        }

        if(!EmitInstruction(jit, instructions[i]))
        {
            jit.SetPosition(StartPosition);
            return false;
        }
    }

    if(!EmitFinishBlock(jit) || !jit.EndFunction())
    {
        jit.SetPosition(StartPosition);
        return false;
    }

    return true;
}

bool Jit6502Compiler::EmitBranch(Jit& jit, const Instruction& instruction) const
{
    if(instruction.mode != JitAddressMode::Relative)
        return false;

    uint8_t flag = 0;
    JitCondition condition = Equal;

    switch(instruction.operation)
    {
        case JitOperation::BCC:
            flag = FlagCarry;
            condition = Equal;
            break;

        case JitOperation::BCS:
            flag = FlagCarry;
            condition = NotEqual;
            break;

        case JitOperation::BEQ:
            flag = FlagZero;
            condition = NotEqual;
            break;

        case JitOperation::BMI:
            flag = FlagNegative;
            condition = NotEqual;
            break;

        case JitOperation::BNE:
            flag = FlagZero;
            condition = Equal;
            break;

        case JitOperation::BPL:
            flag = FlagNegative;
            condition = Equal;
            break;

        case JitOperation::BVC:
            flag = FlagOverflow;
            condition = Equal;
            break;

        case JitOperation::BVS:
            flag = FlagOverflow;
            condition = NotEqual;
            break;

        default:
            return false;
    }

    int32_t relative = (instruction.operand & 0x80)
        ? (int32_t)(instruction.operand & 0xFF) - 256
        : (int32_t)(instruction.operand & 0xFF);

    uint16_t nextPC = (uint16_t)(instruction.instructionPC + 2);
    uint16_t targetPC = (uint16_t)(nextPC + relative);

    Jit::Label taken;
    Jit::Label finished;

    // Every branch consumes its base cycles.
    if(!jit.AddRegImm(EBP, instruction.cycles))
        return false;

    if(!jit.MovMemImm16BaseDisp(ESI, ContextOffsetInstructionPC, instruction.instructionPC))
        return false;

    // Default to the fallthrough address.
    if(!jit.MovMemImm16BaseDisp(ESI, ContextOffsetPC, nextPC))
        return false;

    if(!jit.MovzxReg8MemBaseDisp(EAX, ESI, ContextOffsetP))
        return false;

    if(!jit.TestRegImm(EAX, flag))
        return false;

    if(!jit.Jump(condition, taken))
        return false;

    if(!jit.Jump(finished))
        return false;

    jit.Bind(taken);

    // A taken branch costs one additional cycle.
    if(!jit.IncReg(EBP))
        return false;

    // Crossing a page boundary costs one more cycle.
    if((nextPC & 0xFF00) != (targetPC & 0xFF00))
    {
        if(!jit.IncReg(EBP))
            return false;
    }

    if(!jit.MovMemImm16BaseDisp(ESI, ContextOffsetPC, targetPC))
        return false;

    jit.Bind(finished);

    return true;
}

bool Jit6502Compiler::EmitControlFlow(Jit& jit, const Instruction& instruction) const
{
    if(instruction.cycles == 0)
        return false;

    if(!jit.AddRegImm(EBP, instruction.cycles))
        return false;

    if(!jit.MovMemImm16BaseDisp(ESI, ContextOffsetInstructionPC, instruction.instructionPC))
        return false;

    switch(instruction.operation)
    {
        case JitOperation::JMP:
        {
            if(instruction.mode == JitAddressMode::Absolute)
            {
                return jit.MovMemImm16BaseDisp(ESI, ContextOffsetPC, instruction.operand);
            }

            if(instruction.mode != JitAddressMode::Indirect)
                return false;

            // Read the low byte from the indirect pointer.
            if(!jit.MovRegImm(EDI, instruction.operand))
                return false;

            if(!EmitMemoryRead(jit, instruction))
                return false;

            if(!jit.MovRegReg(EBX, EAX))
                return false;

            // The original 6502 wraps the high-byte read within
            // the same page when the pointer ends in $FF.
            uint16_t highAddress = (uint16_t)(
                (instruction.operand & 0xFF00) |
                ((instruction.operand + 1) & 0x00FF)
            );

            if(!jit.MovRegImm(EDI, highAddress))
                return false;

            if(!EmitMemoryRead(jit, instruction))
                return false;

            if(!jit.ShlRegImm(EAX, 8))
                return false;

            if(!jit.OrRegReg(EAX, EBX))
                return false;

            // Write the dynamically resolved PC.
            if(!jit.MovMemReg8BaseDisp(ESI, ContextOffsetPC, EAX))
                return false;

            if(!jit.ShrRegImm(EAX, 8))
                return false;

            return jit.MovMemReg8BaseDisp(ESI, ContextOffsetPC + 1, EAX);
        }

        case JitOperation::JSR:
        {
            if(instruction.mode != JitAddressMode::Absolute)
                return false;

            // JSR pushes the address of its final operand byte.
            if(!jit.MovRegImm(EBX, (uint16_t)(instruction.instructionPC + 2)))
                return false;

            // Push return address high byte first.
            if(!jit.MovRegReg(EAX, EBX))
                return false;

            if(!jit.ShrRegImm(EAX, 8))
                return false;

            if(!jit.MovzxReg8MemBaseDisp(ECX, ESI, ContextOffsetSP))
                return false;

            if(!jit.MovRegReg(EDI, ECX))
                return false;

            if(!jit.AddRegImm(EDI, 0x100))
                return false;

            if(!jit.MovRegMemBaseDisp(EDX, ESI, ContextOffsetMemory))
                return false;

            if(!jit.AddRegReg(EDX, EDI))
                return false;

            if(!jit.MovMemReg8BaseDisp(EDX, 0, EAX))
                return false;

            if(!jit.DecReg(ECX))
                return false;

            if(!jit.AndRegImm(ECX, 0xFF))
                return false;

            if(!jit.MovMemReg8BaseDisp(ESI, ContextOffsetSP, ECX))
                return false;

            // Push return address low byte.
            if(!jit.MovRegReg(EAX, EBX))
                return false;

            if(!jit.MovRegReg(EDI, ECX))
                return false;

            if(!jit.AddRegImm(EDI, 0x100))
                return false;

            if(!jit.MovRegMemBaseDisp(EDX, ESI, ContextOffsetMemory))
                return false;

            if(!jit.AddRegReg(EDX, EDI))
                return false;

            if(!jit.MovMemReg8BaseDisp(EDX, 0, EAX))
                return false;

            if(!jit.DecReg(ECX))
                return false;

            if(!jit.AndRegImm(ECX, 0xFF))
                return false;

            if(!jit.MovMemReg8BaseDisp(ESI, ContextOffsetSP, ECX))
                return false;

            return jit.MovMemImm16BaseDisp(ESI, ContextOffsetPC, instruction.operand);
        }

        case JitOperation::RTS:
        {
            if(instruction.mode != JitAddressMode::Implied)
                return false;

            if(!jit.MovzxReg8MemBaseDisp(ECX, ESI, ContextOffsetSP))
                return false;

            // Pull low byte.
            if(!jit.IncReg(ECX))
                return false;

            if(!jit.AndRegImm(ECX, 0xFF))
                return false;

            if(!jit.MovMemReg8BaseDisp(ESI, ContextOffsetSP, ECX))
                return false;

            if(!jit.MovRegReg(EDI, ECX))
                return false;

            if(!jit.AddRegImm(EDI, 0x100))
                return false;

            if(!jit.MovRegMemBaseDisp(EDX, ESI, ContextOffsetMemory))
                return false;

            if(!jit.AddRegReg(EDX, EDI))
                return false;

            if(!jit.MovzxReg8MemBaseDisp(EBX, EDX, 0))
                return false;

            // Pull high byte.
            if(!jit.IncReg(ECX))
                return false;

            if(!jit.AndRegImm(ECX, 0xFF))
                return false;

            if(!jit.MovMemReg8BaseDisp(ESI, ContextOffsetSP, ECX))
                return false;

            if(!jit.MovRegReg(EDI, ECX))
                return false;

            if(!jit.AddRegImm(EDI, 0x100))
                return false;

            if(!jit.MovRegMemBaseDisp(EDX, ESI, ContextOffsetMemory))
                return false;

            if(!jit.AddRegReg(EDX, EDI))
                return false;

            if(!jit.MovzxReg8MemBaseDisp(EAX, EDX, 0))
                return false;

            // Reconstruct return address and increment it.
            if(!jit.ShlRegImm(EAX, 8))
                return false;

            if(!jit.OrRegReg(EAX, EBX))
                return false;

            if(!jit.IncReg(EAX))
                return false;

            if(!jit.AndRegImm(EAX, 0xFFFF))
                return false;

            if(!jit.MovMemReg8BaseDisp(ESI, ContextOffsetPC, EAX))
                return false;

            if(!jit.ShrRegImm(EAX, 8))
                return false;

            return jit.MovMemReg8BaseDisp(ESI, ContextOffsetPC + 1, EAX);
        }

        case JitOperation::RTI:
        {
            if(instruction.mode != JitAddressMode::Implied)
                return false;

            if(!jit.MovzxReg8MemBaseDisp(ECX, ESI, ContextOffsetSP))
                return false;

            // Pull processor status.
            if(!jit.IncReg(ECX))
                return false;

            if(!jit.AndRegImm(ECX, 0xFF))
                return false;

            if(!jit.MovMemReg8BaseDisp(ESI, ContextOffsetSP, ECX))
                return false;

            if(!jit.MovRegReg(EDI, ECX))
                return false;

            if(!jit.AddRegImm(EDI, 0x100))
                return false;

            if(!jit.MovRegMemBaseDisp(EDX, ESI, ContextOffsetMemory))
                return false;

            if(!jit.AddRegReg(EDX, EDI))
                return false;

            if(!jit.MovzxReg8MemBaseDisp(EAX, EDX, 0))
                return false;

            // B is not a persistent status flag; U is always set.
            if(!jit.AndRegImm(EAX, 0xCF))
                return false;

            if(!jit.OrRegImm(EAX, FlagUnused))
                return false;

            if(!jit.MovMemReg8BaseDisp(ESI, ContextOffsetP, EAX))
                return false;

            // Pull PC low byte.
            if(!jit.IncReg(ECX))
                return false;

            if(!jit.AndRegImm(ECX, 0xFF))
                return false;

            if(!jit.MovMemReg8BaseDisp(ESI, ContextOffsetSP, ECX))
                return false;

            if(!jit.MovRegReg(EDI, ECX))
                return false;

            if(!jit.AddRegImm(EDI, 0x100))
                return false;

            if(!jit.MovRegMemBaseDisp(EDX, ESI, ContextOffsetMemory))
                return false;

            if(!jit.AddRegReg(EDX, EDI))
                return false;

            if(!jit.MovzxReg8MemBaseDisp(EBX, EDX, 0))
                return false;

            // Pull PC high byte.
            if(!jit.IncReg(ECX))
                return false;

            if(!jit.AndRegImm(ECX, 0xFF))
                return false;

            if(!jit.MovMemReg8BaseDisp(ESI, ContextOffsetSP, ECX))
                return false;

            if(!jit.MovRegReg(EDI, ECX))
                return false;

            if(!jit.AddRegImm(EDI, 0x100))
                return false;

            if(!jit.MovRegMemBaseDisp(EDX, ESI, ContextOffsetMemory))
                return false;

            if(!jit.AddRegReg(EDX, EDI))
                return false;

            if(!jit.MovzxReg8MemBaseDisp(EAX, EDX, 0))
                return false;

            // Reconstruct PC.
            if(!jit.ShlRegImm(EAX, 8))
                return false;

            if(!jit.OrRegReg(EAX, EBX))
                return false;

            if(!jit.MovMemReg8BaseDisp(ESI, ContextOffsetPC, EAX))
                return false;

            if(!jit.ShrRegImm(EAX, 8))
                return false;

            return jit.MovMemReg8BaseDisp(ESI, ContextOffsetPC + 1, EAX);
        }

        default:
            return false;
    }
}

}