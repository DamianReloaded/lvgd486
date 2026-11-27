#pragma once

#include <stddef.h>
#include <stdint.h>

namespace vgdnes
{

typedef bool (*JitIoReadHandler)(void* context, uint16_t address, uint8_t& value);
typedef bool (*JitIoWriteHandler)(void* context, uint16_t address, uint8_t value);

struct Jit6502Context
{
    // 6502 registers
    uint8_t A;
    uint8_t X;
    uint8_t Y;
    uint8_t SP;
    uint8_t P;

    // Current instruction state
    uint8_t Opcode;
    uint8_t CyclesRemaining;
    uint16_t PC;
    uint16_t InstructionPC;

    // Execution budget for the current block invocation
    uint32_t CycleBudget;

    // Memory and I/O
    uint8_t* Memory;
    void* IoContext;
    JitIoReadHandler IoReadHandler;
    JitIoWriteHandler IoWriteHandler;
};

// Stable offsets for generated machine code.
// Always use these constants instead of hardcoding offsets.
enum Jit6502ContextOffset
{
    ContextOffsetA = offsetof(Jit6502Context, A),
    ContextOffsetX = offsetof(Jit6502Context, X),
    ContextOffsetY = offsetof(Jit6502Context, Y),
    ContextOffsetSP = offsetof(Jit6502Context, SP),
    ContextOffsetP = offsetof(Jit6502Context, P),
    ContextOffsetOpcode = offsetof(Jit6502Context, Opcode),
    ContextOffsetCyclesRemaining = offsetof(Jit6502Context, CyclesRemaining),
    ContextOffsetPC = offsetof(Jit6502Context, PC),
    ContextOffsetInstructionPC = offsetof(Jit6502Context, InstructionPC),
    ContextOffsetCycleBudget = offsetof(Jit6502Context, CycleBudget),
    ContextOffsetMemory = offsetof(Jit6502Context, Memory),
    ContextOffsetIoContext = offsetof(Jit6502Context, IoContext),
    ContextOffsetIoReadHandler = offsetof(Jit6502Context, IoReadHandler),
    ContextOffsetIoWriteHandler = offsetof(Jit6502Context, IoWriteHandler)
};

static_assert(offsetof(Jit6502Context, A) == 0, "Unexpected context layout");
static_assert(offsetof(Jit6502Context, X) == 1, "Unexpected context layout");
static_assert(offsetof(Jit6502Context, Y) == 2, "Unexpected context layout");
static_assert(offsetof(Jit6502Context, SP) == 3, "Unexpected context layout");
static_assert(offsetof(Jit6502Context, P) == 4, "Unexpected context layout");
static_assert(sizeof(Jit6502Context::A) == 1, "Invalid register size");
static_assert(sizeof(Jit6502Context::PC) == 2, "Invalid PC size");
static_assert(sizeof(Jit6502Context::CycleBudget) == 4, "Invalid cycle budget size");

}
