
#pragma once

#include <stdint.h>
#include <stddef.h>

namespace vgdnes
{

typedef uint32_t (*JitBlockFunction)(void* context);

namespace Jit6502Constants
{
    // CPU memory layout
    static const uint32_t MemorySize = 0x10000;
    static const uint16_t AddressMask = 0xFFFF;
    static const uint16_t ZeroPageMask = 0x00FF;
    static const uint16_t PageMask = 0xFF00;
    static const uint16_t PageSize = 0x0100;

    // Stack
    static const uint16_t StackBase = 0x0100;
    static const uint8_t StackInitialPointer = 0xFD;

    // Address boundaries
    static const uint16_t CartridgeAddress = 0x8000;
    static const uint16_t IoAddressStart = 0x2000;
    static const uint16_t IoAddressEnd = 0x4017;
    static const uint16_t CartridgeRamAddress = 0x6000;

    // Interrupt vectors
    static const uint16_t NmiVector = 0xFFFA;
    static const uint16_t ResetVector = 0xFFFC;
    static const uint16_t IrqVector = 0xFFFE;

    // CPU status bit masks
    static const uint8_t SignBit = 0x80;
    static const uint8_t ByteMask = 0xFF;

    // Instruction sizes
    static const uint8_t ImpliedInstructionSize = 1;
    static const uint8_t ImmediateInstructionSize = 2;
    static const uint8_t AbsoluteInstructionSize = 3;

    // CPU timing
    static const uint8_t ResetCycles = 8;
    static const uint8_t InterruptCycles = 7;
    static const uint8_t BranchTakenCycles = 1;
    static const uint8_t BranchPageCrossCycles = 1;

    // Native compilation
    static const uint32_t MaximumInstructionsPerBlock = 32;
    static const uint32_t AddressCount = MemorySize;
    static const uint16_t MinimumCompiledAddress = CartridgeAddress;
}

namespace JitCodeConstants
{
    static const size_t DefaultCodeCapacity = 512 * 1024;

    // Register encoding
    static const uint8_t MaximumRegister = 7;
    static const uint8_t MaximumByteRegister = 3;
    static const uint8_t MaximumScale = 3;

    // ModRM and SIB fields
    static const uint8_t ModRMRegisterMode = 0xC0;
    static const uint8_t ModRMDisplacementMode = 0x80;
    static const uint8_t ModRMAbsoluteAddress = 0x05;
    static const uint8_t ModRMSibAddress = 0x04;
    static const uint8_t SIBNoIndex = 0x04;
    static const uint8_t SIBScaleShift = 6;
    static const uint8_t ModRMRegisterShift = 3;

    // Encoded instruction sizes
    static const size_t ByteSize = 1;
    static const size_t WordSize = 2;
    static const size_t DwordSize = 4;
    static const size_t RelativeJumpSize = 5;
    static const size_t ConditionalJumpSize = 6;
    static const size_t AbsoluteMemoryOperandSize = 6;
    static const size_t IndexedMemoryOperandSize = 7;

    // cdecl stack layout after BeginFunction()
    static const uint32_t StackArgumentBase = 20;
    static const uint32_t StackArgumentStride = 4;
    static const uint32_t MaximumArgumentIndex = 0x1FFFFFFA;

    // Label patching
    static const size_t MaximumLabelReferences = 128;

    // Shift instructions
    static const uint8_t MaximumShiftCount = 31;

    // Signed 32-bit relative displacement
    static const int64_t MinimumRelativeDisplacement = -2147483648LL;
    static const int64_t MaximumRelativeDisplacement = 2147483647LL;
}

namespace JitOpcode
{
    static const uint8_t MovRegMem = 0x8B;
    static const uint8_t MovMemReg = 0x89;
    static const uint8_t MovRegImmBase = 0xB8;

    static const uint8_t AddRegReg = 0x01;
    static const uint8_t SubRegReg = 0x29;
    static const uint8_t AndRegReg = 0x21;
    static const uint8_t OrRegReg = 0x09;
    static const uint8_t XorRegReg = 0x31;

    static const uint8_t IncRegBase = 0x40;
    static const uint8_t DecRegBase = 0x48;

    static const uint8_t Ret = 0xC3;
    static const uint8_t PushRegBase = 0x50;
    static const uint8_t PopRegBase = 0x58;
    static const uint8_t PushImmediate32 = 0x68;

    static const uint8_t GroupImmediate = 0x81;
    static const uint8_t GroupImmediateTest = 0xF7;
    static const uint8_t GroupMemoryImmediate = 0xC7;
    static const uint8_t GroupMemoryImmediate8 = 0xC6;

    static const uint8_t CompareRegReg = 0x39;
    static const uint8_t TestRegReg = 0x85;

    static const uint8_t JumpRelative32 = 0xE9;
    static const uint8_t JumpConditionalPrefix = 0x0F;
    static const uint8_t JumpConditionalBase = 0x80;

    static const uint8_t CallReg = 0xFF;
    static const uint8_t CallRegExtension = 0xD0;

    static const uint8_t OperandSizePrefix = 0x66;
    static const uint8_t ExtendedOpcodePrefix = 0x0F;
    static const uint8_t Movzx = 0xB6;

    static const uint8_t ShiftGroup = 0xC1;
    static const uint8_t ShiftLeftExtension = 0xE0;
    static const uint8_t ShiftRightExtension = 0xE8;
    static const uint8_t RotateLeftExtension = 0xC0;
    static const uint8_t RotateRightExtension = 0xC8;
}

// x86 registers
enum JitRegister
{
    EAX = 0,
    ECX = 1,
    EDX = 2,
    EBX = 3,
    ESP = 4,
    EBP = 5,
    ESI = 6,
    EDI = 7
};

// x86 addressing scales
enum JitScale
{
    Scale1 = 0,
    Scale2 = 1,
    Scale4 = 2,
    Scale8 = 3
};

// x86 condition codes
enum JitCondition
{
    Overflow = 0x0,
    NotOverflow = 0x1,
    Below = 0x2,
    AboveOrEqual = 0x3,
    Equal = 0x4,
    NotEqual = 0x5,
    BelowOrEqual = 0x6,
    Above = 0x7,
    Sign = 0x8,
    NotSign = 0x9,
    Parity = 0xA,
    NotParity = 0xB,
    Less = 0xC,
    GreaterOrEqual = 0xD,
    LessOrEqual = 0xE,
    Greater = 0xF
};

// Native block execution results
enum class JitBlockResult
{
    Continue = 0,
    Exit = 1,
    Fault = 2
};

// 6502 status flags
enum JitFlag : uint8_t
{
    FlagCarry = 0x01,
    FlagZero = 0x02,
    FlagInterruptDisable = 0x04,
    FlagDecimal = 0x08,
    FlagBreak = 0x10,
    FlagUnused = 0x20,
    FlagOverflow = 0x40,
    FlagNegative = 0x80
};

// CPU register load targets
enum class JitLoadTarget
{
    A,
    X,
    Y
};

// 6502 addressing modes
enum JitAddressMode
{
    Implied,
    Accumulator,
    Immediate,
    ZeroPage,
    ZeroPageX,
    ZeroPageY,
    Relative,
    Absolute,
    AbsoluteX,
    AbsoluteY,
    Indirect,
    IndirectX,
    IndirectY
};

// 6502 operations
enum JitOperation
{
    ADC, AND, ASL, BCC, BCS, BEQ, BIT, BMI, BNE, BPL, BRK, BVC, BVS,
    CLC, CLD, CLI, CLV, CMP, CPX, CPY, DEC, DEX, DEY, EOR, INC, INX,
    INY, JMP, JSR, LDA, LDX, LDY, LSR, NOP, ORA, PHA, PHP, PLA, PLP,
    ROL, ROR, RTI, RTS, SBC, SEC, SED, SEI, STA, STX, STY, TAX, TAY,
    TSX, TXA, TXS, TYA
};

// Instruction metadata flags
enum JitInstructionFlag
{
    PagePenalty = 1
};

}
