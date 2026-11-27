#pragma once
#include "JitConstants.hpp"
#include <stddef.h>
#include <stdint.h>

namespace vgdnes
{

class Jit
{
public:

    struct Label
    {
        size_t position;
        size_t references[128];
        size_t referenceCount;
        bool bound;

        Label();
    };

    Jit();
    ~Jit();

    Jit(const Jit&) = delete;
    Jit& operator=(const Jit&) = delete;

    bool Initialize();
    void Reset();

    void* GetCode() const;
    size_t GetCapacity() const;
    size_t GetUsed() const;
    size_t GetRemaining() const;
    bool IsAvailable() const;

    size_t GetPosition() const;

    bool BeginFunction();
    bool LoadArgument(JitRegister destination, uint32_t argumentIndex);
    bool EndFunction();

    void Bind(Label& label);
    bool Jump(Label& label);
    bool Jump(JitCondition condition, Label& label);

    bool EmitByte(uint8_t value);
    bool EmitDword(uint32_t value);

    bool MovRegReg(JitRegister destination, JitRegister source);
    bool MovRegImm(JitRegister destination, uint32_t value);

    bool AddRegReg(JitRegister destination, JitRegister source);
    bool SubRegReg(JitRegister destination, JitRegister source);
    bool AndRegReg(JitRegister destination, JitRegister source);
    bool OrRegReg(JitRegister destination, JitRegister source);
    bool XorRegReg(JitRegister destination, JitRegister source);

    bool IncReg(JitRegister reg);
    bool DecReg(JitRegister reg);
    bool Ret();

    bool MovRegMem(JitRegister destination, uint32_t address);
    bool MovMemReg(uint32_t address, JitRegister source);
    bool MovMemImm(uint32_t address, uint32_t value);

    bool AddRegImm(JitRegister destination, uint32_t value);
    bool SubRegImm(JitRegister destination, uint32_t value);
    bool AndRegImm(JitRegister destination, uint32_t value);
    bool OrRegImm(JitRegister destination, uint32_t value);
    bool XorRegImm(JitRegister destination, uint32_t value);

    bool CmpRegReg(JitRegister left, JitRegister right);
    bool CmpRegImm(JitRegister destination, uint32_t value);

    bool TestRegReg(JitRegister left, JitRegister right);
    bool TestRegImm(JitRegister destination, uint32_t value);

    bool PushReg(JitRegister reg);
    bool PopReg(JitRegister reg);

    bool MovRegMemBaseDisp(JitRegister destination, JitRegister base, int32_t displacement);
    bool MovMemRegBaseDisp(JitRegister base, int32_t displacement, JitRegister source);

    bool MovRegMemIndexed(JitRegister destination, JitRegister base, JitRegister index, JitScale scale, int32_t displacement);
    bool MovMemRegIndexed(JitRegister base, JitRegister index, JitScale scale, int32_t displacement, JitRegister source);

    bool EmitWord(uint16_t value);

    bool MovReg8MemBaseDisp(JitRegister destination, JitRegister base, int32_t displacement);
    bool MovMemReg8BaseDisp(JitRegister base, int32_t displacement, JitRegister source);
    bool MovMemImm8BaseDisp(JitRegister base, int32_t displacement, uint8_t value);
    bool MovMemImm16BaseDisp(JitRegister base, int32_t displacement, uint16_t value);

    bool SetPosition(size_t position);

    bool PushImm32(uint32_t value);
    bool CallReg(JitRegister reg);

    bool MovzxReg8MemBaseDisp(JitRegister destination, JitRegister base, int32_t displacement);

    bool ShlRegImm(JitRegister destination, uint8_t count);
    bool ShrRegImm(JitRegister destination, uint8_t count);
    bool RolRegImm(JitRegister destination, uint8_t count);
    bool RorRegImm(JitRegister destination, uint8_t count);

private:
    void* m_ExecutableMemory;
    size_t m_ExecutableMemoryCapacity;
    size_t m_ExecutableMemoryUsed;

    void Release();

    bool EmitModRM(JitRegister reg, JitRegister rm);
    bool EmitRegReg(uint8_t opcode, JitRegister destination, JitRegister source);

    bool EmitAbsoluteMemory(uint8_t opcode, uint8_t extension, uint32_t address);
    bool EmitRegImmediate(uint8_t extension, JitRegister destination, uint32_t value);

    bool EmitMemoryOperand(uint8_t opcode, uint8_t regField, JitRegister base, bool hasIndex, JitRegister index, JitScale scale, int32_t displacement);

    bool EmitRelative32(uint8_t opcode, Label& label);
    bool PatchRelative32(size_t displacementPosition, size_t targetPosition);
};

}