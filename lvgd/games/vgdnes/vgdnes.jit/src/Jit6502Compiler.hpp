#pragma once

#include <stdint.h>
#include <stddef.h>

#include "Jit.hpp"
#include "Jit6502Context.hpp"
#include "JitConstants.hpp"

namespace vgdnes
{

class Jit6502Compiler
{
public:

    struct Instruction
    {
        uint16_t instructionPC;
        uint16_t operand;
        uint8_t opcode;
        uint8_t operation;
        uint8_t mode;
        uint8_t cycles;
        uint8_t flags;
    };

    Jit6502Compiler();

    bool CompileInstruction(Jit& jit, const Instruction& instruction) const;
    bool EmitInstruction(Jit& jit, const Instruction& instruction) const;
    bool CompileBlock(Jit& jit, const Instruction* instructions, size_t count) const;

private:
    bool EmitInstructionCompletion(Jit& jit, const Instruction& instruction) const;
    bool EmitSetZeroNegative(Jit& jit, JitRegister value) const;
    bool EmitSetFlag(Jit& jit, uint8_t flag, bool value) const;
    bool EmitSetFlagFromTest(Jit& jit, JitRegister value, uint32_t mask, uint8_t flag, bool setWhenNonzero) const;
    bool EmitSetFlagFromCompare(Jit& jit, JitRegister left, JitRegister right, uint8_t flag, JitCondition condition) const;

    bool EmitEffectiveAddress(Jit& jit, const Instruction& instruction) const;
    bool EmitMemoryRead(Jit& jit, const Instruction& instruction) const;
    bool EmitMemoryWrite(Jit& jit, const Instruction& instruction) const;
    bool EmitReadOperand(Jit& jit, const Instruction& instruction) const;

    bool EmitLoad(Jit& jit, const Instruction& instruction) const;
    bool EmitStore(Jit& jit, const Instruction& instruction) const;
    bool EmitLogical(Jit& jit, const Instruction& instruction) const;
    bool EmitArithmetic(Jit& jit, const Instruction& instruction) const;
    bool EmitCompare(Jit& jit, const Instruction& instruction) const;
    bool EmitBit(Jit& jit, const Instruction& instruction) const;
    bool EmitShift(Jit& jit, const Instruction& instruction) const;
    bool EmitIncrementDecrement(Jit& jit, const Instruction& instruction) const;

    bool EmitRawMemoryRead(Jit& jit, JitRegister address, JitRegister destination) const;
    bool EmitPagePenalty(Jit& jit, JitRegister baseAddress, JitRegister effectiveAddress) const;
    bool EmitFinishBlock(Jit& jit) const;

    bool EmitImplied(Jit& jit, const Instruction& instruction) const;
    bool EmitStack(Jit& jit, const Instruction& instruction) const;

    bool EmitBranch(Jit& jit, const Instruction& instruction) const;
    bool EmitControlFlow(Jit& jit, const Instruction& instruction) const;
};

}