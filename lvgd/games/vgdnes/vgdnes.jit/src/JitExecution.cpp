#include "JitExecution.hpp"

#include <string.h>

namespace vgdnes
{

JitExecution::JitExecution()
    : m_CompiledBlockCount(0)
{
    BeginCompilation();
}

JitExecution::~JitExecution()
{
}

void JitExecution::BeginCompilation()
{
    m_Jit.Reset();

    for(size_t i = 0; i < AddressCount; ++i)
    {
        m_BlockOffsets[i] = InvalidOffset;
        m_BlockMaximumCycles[i] = 0;
    }

    m_CompiledBlockCount = 0;
}

bool JitExecution::CompileBlock(const Jit6502Compiler::Instruction* instructions, size_t count)
{
    if(!instructions || count == 0 || count > Jit6502Constants::MaximumInstructionsPerBlock || !m_Jit.IsAvailable())
    {
        return false;
    }

    uint16_t address = instructions[0].instructionPC;

    if(m_BlockOffsets[address] != InvalidOffset)
    {
        return true;
    }

    uint32_t maximumCycles = 0;

    for(size_t i = 0; i < count; ++i)
    {
        const Jit6502Compiler::Instruction& instruction = instructions[i];
        uint32_t instructionCycles = instruction.cycles;

        switch(static_cast<JitOperation>(instruction.operation))
        {
            case JitOperation::BCC:
            case JitOperation::BCS:
            case JitOperation::BEQ:
            case JitOperation::BMI:
            case JitOperation::BNE:
            case JitOperation::BPL:
            case JitOperation::BVC:
            case JitOperation::BVS:
                instructionCycles += Jit6502Constants::BranchTakenCycles;
                instructionCycles += Jit6502Constants::BranchPageCrossCycles;
                break;

            default:
                if(instruction.flags & JitInstructionFlag::PagePenalty)
                {
                    ++instructionCycles;
                }
                break;
        }

        maximumCycles += instructionCycles;
    }

    if(maximumCycles == 0)
    {
        return false;
    }

    size_t startPosition = m_Jit.GetPosition();

    if(!CompileBlockInternal(instructions, count))
    {
        m_Jit.SetPosition(startPosition);
        return false;
    }

    size_t offset = startPosition;

    if(offset >= m_Jit.GetUsed())
    {
        m_Jit.SetPosition(startPosition);
        return false;
    }

    m_BlockOffsets[address] = static_cast<uint32_t>(offset);
    m_BlockMaximumCycles[address] = maximumCycles;
    ++m_CompiledBlockCount;

    return true;
}

bool JitExecution::CompileBlockInternal(const Jit6502Compiler::Instruction* instructions, size_t count)
{
    return m_Compiler.CompileBlock(m_Jit, instructions, count);
}

bool JitExecution::IsCompiled(uint16_t address) const
{
    return m_BlockOffsets[address] != InvalidOffset;
}

bool JitExecution::IsAvailable() const
{
    return m_Jit.IsAvailable();
}

size_t JitExecution::GetCapacity() const
{
    return m_Jit.GetCapacity();
}

size_t JitExecution::GetUsed() const
{
    return m_Jit.GetUsed();
}

size_t JitExecution::GetCompiledBlockCount() const
{
    return m_CompiledBlockCount;
}

bool JitExecution::Execute(Jit6502Context& context, uint32_t cycleBudget, uint32_t& cyclesConsumed)
{
    cyclesConsumed = 0;

    uint16_t address = context.PC;
    uint32_t offset = m_BlockOffsets[address];

    if(offset == InvalidOffset)
    {
        return false;
    }

    if(m_BlockMaximumCycles[address] > cycleBudget)
    {
        return false;
    }

    uint8_t* code = static_cast<uint8_t*>(m_Jit.GetCode());

    if(!code)
    {
        return false;
    }

    typedef uint32_t (*CompiledFunction)(Jit6502Context*);

    CompiledFunction function = reinterpret_cast<CompiledFunction>(code + offset);

    cyclesConsumed = function(&context);

    return cyclesConsumed != 0;
}

}