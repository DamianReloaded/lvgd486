
#pragma once
#include "Jit.hpp"
#include "JitExecution.hpp"
#include "Jit6502Context.hpp"
#include <stddef.h>
#include <stdint.h>

namespace vgdnes
{

class Jit6502
{
public:

    Jit6502();
    ~Jit6502();

    Jit6502(const Jit6502&) = delete;
    Jit6502& operator=(const Jit6502&) = delete;

    void Reset();
    
    uint32_t Run(uint32_t cycleBudget);
    
    void IRQ();
    void NMI();

    void Load(uint16_t address, const uint8_t* data, size_t size);
    void SetPC(uint16_t address);
    void SetVector(uint16_t address, uint16_t target);
    void ClearMemory(uint8_t value = 0);

    void BeginNativeCompilation();
    bool CompileNativeBlock(const Jit6502Compiler::Instruction* instructions, size_t count);
    bool IsNativeBlockCompiled(uint16_t address) const;
    size_t GetNativeBlockCount() const;

    bool PrepareNativeCode();

    uint8_t A() const;
    uint8_t X() const;
    uint8_t Y() const;
    uint8_t SP() const;
    uint16_t PC() const;
    uint8_t Status() const;
    uint16_t GetInstructionPC() const;

    uint8_t Read(uint16_t address) const;
    void Write(uint16_t address, uint8_t value);

    uint8_t* Memory();
    const uint8_t* Memory() const;

    void SetIoHandlers(void* context, JitIoReadHandler readHandler, JitIoWriteHandler writeHandler);

    struct OpcodeInfo
    {
        JitOperation operation;
        JitAddressMode mode;
        uint8_t cycles;
        uint8_t flags;
    };

    struct EffectiveAddress
    {
        uint16_t address;
        bool pageCrossed;
    };

private:
    JitExecution m_JitExecution;

    uint8_t m_Memory[65536];

    Jit6502Context m_Context;

    OpcodeInfo m_OpcodeTable[256];

    uint8_t m_InstructionCycles;

    void InitializeOpcodeTable();

    uint8_t ExecuteInstruction();

    EffectiveAddress DecodeAddress(const OpcodeInfo& info);

    uint8_t Fetch();
    uint8_t ReadData(uint16_t address) const;
    void WriteData(uint16_t address, uint8_t value);

    void Push(uint8_t value);
    uint8_t Pop();

    void SetZN(uint8_t value);
    void SetFlag(JitFlag flag, bool value);
    bool GetFlag(JitFlag flag) const;
    void Branch(bool condition, uint16_t relative);

    uint16_t ReadWord(uint16_t address) const;
    uint16_t ReadWordZeroPage(uint8_t address) const;

    void Execute(JitOperation operation, JitAddressMode mode, const EffectiveAddress& effectiveAddress);
};

}
