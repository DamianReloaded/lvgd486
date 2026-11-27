#include "Jit.hpp"
#include "JitConstants.hpp"

#include <sys/mman.h>

namespace vgdnes
{

Jit::Jit()
    : m_ExecutableMemory(0),
      m_ExecutableMemoryCapacity(0),
      m_ExecutableMemoryUsed(0)
{
    Initialize();
}

Jit::~Jit()
{
    Release();
}

bool Jit::Initialize()
{
    if(m_ExecutableMemory)
    {
        return true;
    }

    const size_t capacity = JitCodeConstants::DefaultCodeCapacity;

    void* memory = mmap(0, capacity, PROT_READ | PROT_WRITE | PROT_EXEC,
                        MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);

    if(memory == MAP_FAILED)
    {
        return false;
    }

    m_ExecutableMemory = memory;
    m_ExecutableMemoryCapacity = capacity;
    m_ExecutableMemoryUsed = 0;

    return true;
}

void Jit::Reset()
{
    m_ExecutableMemoryUsed = 0;
}

bool Jit::SetPosition(size_t position)
{
    if(!m_ExecutableMemory || position > m_ExecutableMemoryUsed)
    {
        return false;
    }

    m_ExecutableMemoryUsed = position;
    return true;
}

bool Jit::EmitByte(uint8_t value)
{
    if(!m_ExecutableMemory || m_ExecutableMemoryUsed >= m_ExecutableMemoryCapacity)
    {
        return false;
    }

    uint8_t* memory = static_cast<uint8_t*>(m_ExecutableMemory);
    memory[m_ExecutableMemoryUsed++] = value;

    return true;
}

bool Jit::EmitWord(uint16_t value)
{
    return EmitByte(static_cast<uint8_t>(value)) &&
           EmitByte(static_cast<uint8_t>(value >> 8));
}

bool Jit::EmitDword(uint32_t value)
{
    if(!m_ExecutableMemory || GetRemaining() < JitCodeConstants::DwordSize)
    {
        return false;
    }

    uint8_t* memory = static_cast<uint8_t*>(m_ExecutableMemory);
    size_t offset = m_ExecutableMemoryUsed;

    memory[offset] = static_cast<uint8_t>(value);
    memory[offset + 1] = static_cast<uint8_t>(value >> 8);
    memory[offset + 2] = static_cast<uint8_t>(value >> 16);
    memory[offset + 3] = static_cast<uint8_t>(value >> 24);

    m_ExecutableMemoryUsed += JitCodeConstants::DwordSize;

    return true;
}

void* Jit::GetCode() const
{
    return m_ExecutableMemory;
}

size_t Jit::GetCapacity() const
{
    return m_ExecutableMemoryCapacity;
}

size_t Jit::GetUsed() const
{
    return m_ExecutableMemoryUsed;
}

size_t Jit::GetRemaining() const
{
    if(m_ExecutableMemoryUsed >= m_ExecutableMemoryCapacity)
    {
        return 0;
    }

    return m_ExecutableMemoryCapacity - m_ExecutableMemoryUsed;
}

bool Jit::IsAvailable() const
{
    return m_ExecutableMemory != 0;
}

void Jit::Release()
{
    if(m_ExecutableMemory)
    {
        munmap(m_ExecutableMemory, m_ExecutableMemoryCapacity);
    }

    m_ExecutableMemory = 0;
    m_ExecutableMemoryCapacity = 0;
    m_ExecutableMemoryUsed = 0;
}

bool Jit::EmitModRM(JitRegister reg, JitRegister rm)
{
    if(reg > EDI || rm > EDI)
    {
        return false;
    }

    return EmitByte(static_cast<uint8_t>(
        JitCodeConstants::ModRMRegisterMode |
        (reg << JitCodeConstants::ModRMRegisterShift) |
        rm));
}

bool Jit::EmitRegReg(uint8_t opcode, JitRegister destination, JitRegister source)
{
    if(destination > EDI || source > EDI)
    {
        return false;
    }

    return EmitByte(opcode) && EmitModRM(source, destination);
}

bool Jit::MovRegReg(JitRegister destination, JitRegister source)
{
    return EmitRegReg(JitOpcode::MovMemReg, destination, source);
}

bool Jit::MovRegImm(JitRegister destination, uint32_t value)
{
    if(destination > EDI)
    {
        return false;
    }

    return EmitByte(static_cast<uint8_t>(JitOpcode::MovRegImmBase + destination)) &&
           EmitDword(value);
}

bool Jit::AddRegReg(JitRegister destination, JitRegister source)
{
    return EmitRegReg(JitOpcode::AddRegReg, destination, source);
}

bool Jit::SubRegReg(JitRegister destination, JitRegister source)
{
    return EmitRegReg(JitOpcode::SubRegReg, destination, source);
}

bool Jit::AndRegReg(JitRegister destination, JitRegister source)
{
    return EmitRegReg(JitOpcode::AndRegReg, destination, source);
}

bool Jit::OrRegReg(JitRegister destination, JitRegister source)
{
    return EmitRegReg(JitOpcode::OrRegReg, destination, source);
}

bool Jit::XorRegReg(JitRegister destination, JitRegister source)
{
    return EmitRegReg(JitOpcode::XorRegReg, destination, source);
}

bool Jit::IncReg(JitRegister reg)
{
    if(reg > EDI)
    {
        return false;
    }

    return EmitByte(static_cast<uint8_t>(JitOpcode::IncRegBase + reg));
}

bool Jit::DecReg(JitRegister reg)
{
    if(reg > EDI)
    {
        return false;
    }

    return EmitByte(static_cast<uint8_t>(JitOpcode::DecRegBase + reg));
}

bool Jit::Ret()
{
    return EmitByte(JitOpcode::Ret);
}

bool Jit::EmitAbsoluteMemory(uint8_t opcode, uint8_t extension, uint32_t address)
{
    if(extension > JitCodeConstants::MaximumRegister ||
       GetRemaining() < JitCodeConstants::AbsoluteMemoryOperandSize)
    {
        return false;
    }

    return EmitByte(opcode) &&
           EmitByte(static_cast<uint8_t>(
               (extension << JitCodeConstants::ModRMRegisterShift) |
               JitCodeConstants::ModRMAbsoluteAddress)) &&
           EmitDword(address);
}

bool Jit::EmitRegImmediate(uint8_t extension, JitRegister destination, uint32_t value)
{
    if(extension > JitCodeConstants::MaximumRegister ||
       destination > EDI ||
       GetRemaining() < JitCodeConstants::AbsoluteMemoryOperandSize)
    {
        return false;
    }

    return EmitByte(JitOpcode::GroupImmediate) &&
           EmitByte(static_cast<uint8_t>(
               JitCodeConstants::ModRMRegisterMode |
               (extension << JitCodeConstants::ModRMRegisterShift) |
               destination)) &&
           EmitDword(value);
}

bool Jit::MovRegMem(JitRegister destination, uint32_t address)
{
    if(destination > EDI ||
       GetRemaining() < JitCodeConstants::AbsoluteMemoryOperandSize)
    {
        return false;
    }

    return EmitByte(JitOpcode::MovRegMem) &&
           EmitByte(static_cast<uint8_t>(
               (destination << JitCodeConstants::ModRMRegisterShift) |
               JitCodeConstants::ModRMAbsoluteAddress)) &&
           EmitDword(address);
}

bool Jit::MovMemReg(uint32_t address, JitRegister source)
{
    if(source > EDI)
    {
        return false;
    }

    return EmitAbsoluteMemory(JitOpcode::MovMemReg, source, address);
}

bool Jit::MovMemImm(uint32_t address, uint32_t value)
{
    if(GetRemaining() < JitCodeConstants::AbsoluteMemoryOperandSize +
                        JitCodeConstants::DwordSize)
    {
        return false;
    }

    size_t start = GetPosition();

    if(!EmitAbsoluteMemory(JitOpcode::GroupMemoryImmediate, 0, address) ||
       !EmitDword(value))
    {
        SetPosition(start);
        return false;
    }

    return true;
}

bool Jit::AddRegImm(JitRegister destination, uint32_t value)
{
    return EmitRegImmediate(0, destination, value);
}

bool Jit::OrRegImm(JitRegister destination, uint32_t value)
{
    return EmitRegImmediate(1, destination, value);
}

bool Jit::AndRegImm(JitRegister destination, uint32_t value)
{
    return EmitRegImmediate(4, destination, value);
}

bool Jit::SubRegImm(JitRegister destination, uint32_t value)
{
    return EmitRegImmediate(5, destination, value);
}

bool Jit::XorRegImm(JitRegister destination, uint32_t value)
{
    return EmitRegImmediate(6, destination, value);
}

bool Jit::CmpRegReg(JitRegister left, JitRegister right)
{
    return EmitRegReg(JitOpcode::CompareRegReg, left, right);
}

bool Jit::CmpRegImm(JitRegister destination, uint32_t value)
{
    return EmitRegImmediate(7, destination, value);
}

bool Jit::TestRegReg(JitRegister left, JitRegister right)
{
    return EmitRegReg(JitOpcode::TestRegReg, left, right);
}

bool Jit::TestRegImm(JitRegister destination, uint32_t value)
{
    if(destination > EDI ||
       GetRemaining() < JitCodeConstants::AbsoluteMemoryOperandSize)
    {
        return false;
    }

    return EmitByte(JitOpcode::GroupImmediateTest) &&
           EmitByte(static_cast<uint8_t>(
               JitCodeConstants::ModRMRegisterMode | destination)) &&
           EmitDword(value);
}

bool Jit::PushReg(JitRegister reg)
{
    if(reg > EDI)
    {
        return false;
    }

    return EmitByte(static_cast<uint8_t>(JitOpcode::PushRegBase + reg));
}

bool Jit::PopReg(JitRegister reg)
{
    if(reg > EDI)
    {
        return false;
    }

    return EmitByte(static_cast<uint8_t>(JitOpcode::PopRegBase + reg));
}

bool Jit::EmitMemoryOperand(uint8_t opcode, uint8_t regField, JitRegister base,
                           bool hasIndex, JitRegister index, JitScale scale,
                           int32_t displacement)
{
    if(regField > JitCodeConstants::MaximumRegister || base > EDI)
    {
        return false;
    }

    if(hasIndex &&
       (index > EDI || index == ESP || scale > Scale8))
    {
        return false;
    }

    bool useSib = hasIndex || base == ESP;

    size_t required = useSib
        ? JitCodeConstants::IndexedMemoryOperandSize
        : JitCodeConstants::AbsoluteMemoryOperandSize;

    if(GetRemaining() < required)
    {
        return false;
    }

    uint8_t rm = useSib
        ? JitCodeConstants::ModRMSibAddress
        : static_cast<uint8_t>(base);

    if(!EmitByte(opcode) ||
       !EmitByte(static_cast<uint8_t>(
           JitCodeConstants::ModRMDisplacementMode |
           (regField << JitCodeConstants::ModRMRegisterShift) |
           rm)))
    {
        return false;
    }

    if(useSib)
    {
        uint8_t indexField = hasIndex
            ? static_cast<uint8_t>(index)
            : JitCodeConstants::SIBNoIndex;

        uint8_t scaleField = hasIndex
            ? static_cast<uint8_t>(scale)
            : 0;

        uint8_t sib = static_cast<uint8_t>(
            (scaleField << JitCodeConstants::SIBScaleShift) |
            (indexField << JitCodeConstants::ModRMRegisterShift) |
            base);

        if(!EmitByte(sib))
        {
            return false;
        }
    }

    return EmitDword(static_cast<uint32_t>(displacement));
}

bool Jit::MovRegMemBaseDisp(JitRegister destination, JitRegister base, int32_t displacement)
{
    return EmitMemoryOperand(JitOpcode::MovRegMem, destination, base,
                             false, EAX, Scale1, displacement);
}

bool Jit::MovMemRegBaseDisp(JitRegister base, int32_t displacement, JitRegister source)
{
    return EmitMemoryOperand(JitOpcode::MovMemReg, source, base,
                             false, EAX, Scale1, displacement);
}

bool Jit::MovRegMemIndexed(JitRegister destination, JitRegister base,
                           JitRegister index, JitScale scale, int32_t displacement)
{
    return EmitMemoryOperand(JitOpcode::MovRegMem, destination, base,
                             true, index, scale, displacement);
}

bool Jit::MovMemRegIndexed(JitRegister base, JitRegister index, JitScale scale,
                           int32_t displacement, JitRegister source)
{
    return EmitMemoryOperand(JitOpcode::MovMemReg, source, base,
                             true, index, scale, displacement);
}

Jit::Label::Label()
    : position(0),
      referenceCount(0),
      bound(false)
{
}

size_t Jit::GetPosition() const
{
    return m_ExecutableMemoryUsed;
}

bool Jit::PatchRelative32(size_t displacementPosition, size_t targetPosition)
{
    if(!m_ExecutableMemory ||
       displacementPosition > m_ExecutableMemoryUsed ||
       m_ExecutableMemoryUsed - displacementPosition < JitCodeConstants::DwordSize)
    {
        return false;
    }

    int64_t relative = static_cast<int64_t>(targetPosition) -
        static_cast<int64_t>(displacementPosition + JitCodeConstants::DwordSize);

    if(relative < JitCodeConstants::MinimumRelativeDisplacement ||
       relative > JitCodeConstants::MaximumRelativeDisplacement)
    {
        return false;
    }

    int32_t displacement = static_cast<int32_t>(relative);
    uint8_t* memory = static_cast<uint8_t*>(m_ExecutableMemory);

    memory[displacementPosition] = static_cast<uint8_t>(displacement);
    memory[displacementPosition + 1] = static_cast<uint8_t>(displacement >> 8);
    memory[displacementPosition + 2] = static_cast<uint8_t>(displacement >> 16);
    memory[displacementPosition + 3] = static_cast<uint8_t>(displacement >> 24);

    return true;
}

void Jit::Bind(Label& label)
{
    if(label.bound)
    {
        return;
    }

    label.position = GetPosition();
    label.bound = true;

    for(size_t i = 0; i < label.referenceCount; ++i)
    {
        PatchRelative32(label.references[i], label.position);
    }

    label.referenceCount = 0;
}

bool Jit::EmitRelative32(uint8_t opcode, Label& label)
{
    if(GetRemaining() < JitCodeConstants::RelativeJumpSize)
    {
        return false;
    }

    size_t start = GetPosition();

    if(!EmitByte(opcode))
    {
        return false;
    }

    size_t displacementPosition = GetPosition();

    if(!EmitDword(0))
    {
        SetPosition(start);
        return false;
    }

    if(label.bound)
    {
        if(!PatchRelative32(displacementPosition, label.position))
        {
            SetPosition(start);
            return false;
        }

        return true;
    }

    if(label.referenceCount >= JitCodeConstants::MaximumLabelReferences)
    {
        SetPosition(start);
        return false;
    }

    label.references[label.referenceCount++] = displacementPosition;

    return true;
}

bool Jit::Jump(Label& label)
{
    return EmitRelative32(JitOpcode::JumpRelative32, label);
}

bool Jit::Jump(JitCondition condition, Label& label)
{
    if(condition > JitCondition::Greater ||
       GetRemaining() < JitCodeConstants::ConditionalJumpSize)
    {
        return false;
    }

    size_t start = GetPosition();

    if(!EmitByte(JitOpcode::JumpConditionalPrefix) ||
       !EmitByte(static_cast<uint8_t>(JitOpcode::JumpConditionalBase | condition)))
    {
        SetPosition(start);
        return false;
    }

    size_t displacementPosition = GetPosition();

    if(!EmitDword(0))
    {
        SetPosition(start);
        return false;
    }

    if(label.bound)
    {
        if(!PatchRelative32(displacementPosition, label.position))
        {
            SetPosition(start);
            return false;
        }

        return true;
    }

    if(label.referenceCount >= JitCodeConstants::MaximumLabelReferences)
    {
        SetPosition(start);
        return false;
    }

    label.references[label.referenceCount++] = displacementPosition;

    return true;
}

bool Jit::BeginFunction()
{
    if(GetRemaining() < 4 * JitCodeConstants::ByteSize)
    {
        return false;
    }

    size_t start = GetPosition();

    if(!PushReg(EBP) ||
       !PushReg(EBX) ||
       !PushReg(ESI) ||
       !PushReg(EDI))
    {
        SetPosition(start);
        return false;
    }

    return true;
}

bool Jit::LoadArgument(JitRegister destination, uint32_t argumentIndex)
{
    if(destination == ESP ||
       argumentIndex > JitCodeConstants::MaximumArgumentIndex)
    {
        return false;
    }

    int32_t displacement = static_cast<int32_t>(
        JitCodeConstants::StackArgumentBase +
        argumentIndex * JitCodeConstants::StackArgumentStride);

    return MovRegMemBaseDisp(destination, ESP, displacement);
}

bool Jit::EndFunction()
{
    if(GetRemaining() < 5 * JitCodeConstants::ByteSize)
    {
        return false;
    }

    size_t start = GetPosition();

    if(!PopReg(EDI) ||
       !PopReg(ESI) ||
       !PopReg(EBX) ||
       !PopReg(EBP) ||
       !Ret())
    {
        SetPosition(start);
        return false;
    }

    return true;
}

bool Jit::MovReg8MemBaseDisp(JitRegister destination, JitRegister base, int32_t displacement)
{
    if(destination > EBX)
    {
        return false;
    }

    return EmitMemoryOperand(JitOpcode::MovRegMem == 0 ? 0 : 0x8A,
                             static_cast<uint8_t>(destination), base,
                             false, EAX, Scale1, displacement);
}

bool Jit::MovMemReg8BaseDisp(JitRegister base, int32_t displacement, JitRegister source)
{
    if(source > EBX)
    {
        return false;
    }

    return EmitMemoryOperand(0x88, static_cast<uint8_t>(source), base,
                             false, EAX, Scale1, displacement);
}

bool Jit::MovMemImm8BaseDisp(JitRegister base, int32_t displacement, uint8_t value)
{
    size_t start = GetPosition();

    if(!EmitMemoryOperand(JitOpcode::GroupMemoryImmediate8, 0, base,
                          false, EAX, Scale1, displacement) ||
       !EmitByte(value))
    {
        SetPosition(start);
        return false;
    }

    return true;
}

bool Jit::MovMemImm16BaseDisp(JitRegister base, int32_t displacement, uint16_t value)
{
    size_t start = GetPosition();

    if(!EmitByte(JitOpcode::OperandSizePrefix) ||
       !EmitMemoryOperand(JitOpcode::GroupMemoryImmediate, 0, base,
                          false, EAX, Scale1, displacement) ||
       !EmitWord(value))
    {
        SetPosition(start);
        return false;
    }

    return true;
}

bool Jit::PushImm32(uint32_t value)
{
    size_t start = GetPosition();

    if(!EmitByte(JitOpcode::PushImmediate32) || !EmitDword(value))
    {
        SetPosition(start);
        return false;
    }

    return true;
}

bool Jit::CallReg(JitRegister reg)
{
    if(reg > EDI ||
       GetRemaining() < 2 * JitCodeConstants::ByteSize)
    {
        return false;
    }

    return EmitByte(JitOpcode::CallReg) &&
           EmitByte(static_cast<uint8_t>(JitOpcode::CallRegExtension | reg));
}

bool Jit::MovzxReg8MemBaseDisp(JitRegister destination, JitRegister base, int32_t displacement)
{
    if(destination > EDI || base > EDI)
    {
        return false;
    }

    size_t start = GetPosition();

    if(!EmitByte(JitOpcode::ExtendedOpcodePrefix) ||
       !EmitMemoryOperand(JitOpcode::Movzx, static_cast<uint8_t>(destination),
                          base, false, EAX, Scale1, displacement))
    {
        SetPosition(start);
        return false;
    }

    return true;
}

bool Jit::ShlRegImm(JitRegister destination, uint8_t count)
{
    if(destination > EDI ||
       count > JitCodeConstants::MaximumShiftCount ||
       GetRemaining() < 3 * JitCodeConstants::ByteSize)
    {
        return false;
    }

    return EmitByte(JitOpcode::ShiftGroup) &&
           EmitByte(static_cast<uint8_t>(JitOpcode::ShiftLeftExtension | destination)) &&
           EmitByte(count);
}

bool Jit::ShrRegImm(JitRegister destination, uint8_t count)
{
    if(destination > EDI ||
       count > JitCodeConstants::MaximumShiftCount ||
       GetRemaining() < 3 * JitCodeConstants::ByteSize)
    {
        return false;
    }

    return EmitByte(JitOpcode::ShiftGroup) &&
           EmitByte(static_cast<uint8_t>(JitOpcode::ShiftRightExtension | destination)) &&
           EmitByte(count);
}

bool Jit::RolRegImm(JitRegister destination, uint8_t count)
{
    if(destination > EDI ||
       count > JitCodeConstants::MaximumShiftCount ||
       GetRemaining() < 3 * JitCodeConstants::ByteSize)
    {
        return false;
    }

    return EmitByte(JitOpcode::ShiftGroup) &&
           EmitByte(static_cast<uint8_t>(JitOpcode::RotateLeftExtension | destination)) &&
           EmitByte(count);
}

bool Jit::RorRegImm(JitRegister destination, uint8_t count)
{
    if(destination > EDI ||
       count > JitCodeConstants::MaximumShiftCount ||
       GetRemaining() < 3 * JitCodeConstants::ByteSize)
    {
        return false;
    }

    return EmitByte(JitOpcode::ShiftGroup) &&
           EmitByte(static_cast<uint8_t>(JitOpcode::RotateRightExtension | destination)) &&
           EmitByte(count);
}

}