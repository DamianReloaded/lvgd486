#pragma once

#include <stdint.h>
#include <stddef.h>

#include "Jit.hpp"
#include "Jit6502Compiler.hpp"
#include "Jit6502Context.hpp"

namespace vgdnes
{

class JitExecution
{
public:
    JitExecution();
    ~JitExecution();

    JitExecution(const JitExecution&) = delete;
    JitExecution& operator=(const JitExecution&) = delete;

    void BeginCompilation();

    bool CompileBlock(const Jit6502Compiler::Instruction* instructions, size_t count);

    bool IsCompiled(uint16_t address) const;
    bool IsAvailable() const;

    size_t GetCapacity() const;
    size_t GetUsed() const;
    size_t GetCompiledBlockCount() const;

    bool Execute(Jit6502Context& context, uint32_t cycleBudget, uint32_t& cyclesConsumed);

private:
    enum
    {
        AddressCount = 65536
    };

    static const uint32_t InvalidOffset = 0xFFFFFFFFUL;

    Jit m_Jit;
    Jit6502Compiler m_Compiler;

    uint32_t m_BlockOffsets[AddressCount];
    size_t m_CompiledBlockCount;

    uint32_t m_BlockMaximumCycles[AddressCount];

    bool CompileBlockInternal(const Jit6502Compiler::Instruction* instructions, size_t count);
};

}