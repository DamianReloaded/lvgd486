/*
#include "Jit.hpp"
#include "Jit6502Context.hpp"
#include "Jit6502Compiler.hpp"
#include "Jit6502.hpp"

#include <string.h>
#include <stdint.h>
#include <stdio.h>
#include <assert.h>

typedef int (*JitTestFunction)();
static uint32_t g_JitIndexedMemory[8] = { 10, 20, 30, 42, 50, 60, 70, 80 };
static uint32_t g_JitMemoryTest = 0;

bool TestJitEmitter()
{
    vgdnes::Jit jit;

    if(!jit.IsAvailable())
    {
        printf("JIT executable memory unavailable\n");
        return false;
    }

    jit.Reset();

    // mov eax, 42
    if(!jit.EmitByte(0xB8) || !jit.EmitDword(42))
    {
        printf("JIT code emission failed\n");
        return false;
    }

    // ret
    if(!jit.EmitByte(0xC3))
    {
        printf("JIT code emission failed\n");
        return false;
    }

    JitTestFunction function = reinterpret_cast<JitTestFunction>(jit.GetCode());
    int result = function();

    printf("JIT emitter test: returned %d, emitted %lu bytes\n",
           result, static_cast<unsigned long>(jit.GetUsed()));

    return result == 42 && jit.GetUsed() == 6;
}

static bool ExecuteJitTest(vgdnes::Jit& jit, const char* name, int expected)
{
    JitTestFunction function = reinterpret_cast<JitTestFunction>(jit.GetCode());
    int result = function();

    printf("%s: expected %d, got %d\n", name, expected, result);

    return result == expected;
}

bool TestJitInstructions()
{
    vgdnes::Jit jit;

    if(!jit.IsAvailable())
    {
        return false;
    }

    bool passed = true;

    // MOV immediate + ADD
    jit.Reset();

    passed &= jit.MovRegImm(vgdnes::JitRegister::EAX, 20);
    passed &= jit.MovRegImm(vgdnes::JitRegister::ECX, 22);
    passed &= jit.AddRegReg(vgdnes::JitRegister::EAX, vgdnes::JitRegister::ECX);
    passed &= jit.Ret();

    if(passed)
    {
        passed &= ExecuteJitTest(jit, "ADD", 42);
    }

    // SUB
    jit.Reset();

    passed &= jit.MovRegImm(vgdnes::JitRegister::EAX, 50);
    passed &= jit.MovRegImm(vgdnes::JitRegister::ECX, 8);
    passed &= jit.SubRegReg(vgdnes::JitRegister::EAX, vgdnes::JitRegister::ECX);
    passed &= jit.Ret();

    if(passed)
    {
        passed &= ExecuteJitTest(jit, "SUB", 42);
    }

    // AND
    jit.Reset();

    passed &= jit.MovRegImm(vgdnes::JitRegister::EAX, 0x2A);
    passed &= jit.MovRegImm(vgdnes::JitRegister::ECX, 0x3F);
    passed &= jit.AndRegReg(vgdnes::JitRegister::EAX, vgdnes::JitRegister::ECX);
    passed &= jit.Ret();

    if(passed)
    {
        passed &= ExecuteJitTest(jit, "AND", 42);
    }

    // OR
    jit.Reset();

    passed &= jit.MovRegImm(vgdnes::JitRegister::EAX, 0x20);
    passed &= jit.MovRegImm(vgdnes::JitRegister::ECX, 0x0A);
    passed &= jit.OrRegReg(vgdnes::JitRegister::EAX, vgdnes::JitRegister::ECX);
    passed &= jit.Ret();

    if(passed)
    {
        passed &= ExecuteJitTest(jit, "OR", 42);
    }

    // XOR
    jit.Reset();

    passed &= jit.MovRegImm(vgdnes::JitRegister::EAX, 0xFF);
    passed &= jit.MovRegImm(vgdnes::JitRegister::ECX, 0xD5);
    passed &= jit.XorRegReg(vgdnes::JitRegister::EAX, vgdnes::JitRegister::ECX);
    passed &= jit.Ret();

    if(passed)
    {
        passed &= ExecuteJitTest(jit, "XOR", 42);
    }

    // INC / DEC
    jit.Reset();

    passed &= jit.MovRegImm(vgdnes::JitRegister::EAX, 41);
    passed &= jit.IncReg(vgdnes::JitRegister::EAX);
    passed &= jit.DecReg(vgdnes::JitRegister::EAX);
    passed &= jit.IncReg(vgdnes::JitRegister::EAX);
    passed &= jit.Ret();

    if(passed)
    {
        passed &= ExecuteJitTest(jit, "INC/DEC", 42);
    }

    // MOV register-to-register
    jit.Reset();

    passed &= jit.MovRegImm(vgdnes::JitRegister::ECX, 42);
    passed &= jit.MovRegReg(vgdnes::JitRegister::EAX, vgdnes::JitRegister::ECX);
    passed &= jit.Ret();

    if(passed)
    {
        passed &= ExecuteJitTest(jit, "MOV", 42);
    }

    return passed;
}

static bool RunJitResult(vgdnes::Jit& jit, const char* name, int expected)
{
    JitTestFunction function = reinterpret_cast<JitTestFunction>(jit.GetCode());
    int result = function();

    printf("%s: expected %d, got %d\n", name, expected, result);

    return result == expected;
}

bool TestJitMemoryInstructions()
{
    vgdnes::Jit jit;

    if(!jit.IsAvailable())
    {
        return false;
    }

    bool passed = true;
    uint32_t memoryAddress = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&g_JitMemoryTest));

    // Register -> memory -> register.
    jit.Reset();

    passed &= jit.MovRegImm(vgdnes::JitRegister::EAX, 42);
    passed &= jit.MovMemReg(memoryAddress, vgdnes::JitRegister::EAX);
    passed &= jit.MovRegImm(vgdnes::JitRegister::EAX, 0);
    passed &= jit.MovRegMem(vgdnes::JitRegister::EAX, memoryAddress);
    passed &= jit.Ret();

    if(passed)
    {
        passed &= RunJitResult(jit, "MOV memory", 42);
    }

    // Immediate -> memory.
    jit.Reset();

    passed &= jit.MovMemImm(memoryAddress, 42);
    passed &= jit.MovRegMem(vgdnes::JitRegister::EAX, memoryAddress);
    passed &= jit.Ret();

    if(passed)
    {
        passed &= RunJitResult(jit, "MOV immediate memory", 42);
    }

    // Immediate arithmetic.
    jit.Reset();

    passed &= jit.MovRegImm(vgdnes::JitRegister::EAX, 10);
    passed &= jit.AddRegImm(vgdnes::JitRegister::EAX, 40);
    passed &= jit.SubRegImm(vgdnes::JitRegister::EAX, 8);
    passed &= jit.Ret();

    if(passed)
    {
        passed &= RunJitResult(jit, "ADD/SUB immediate", 42);
    }

    // Logical immediate operations.
    jit.Reset();

    passed &= jit.MovRegImm(vgdnes::JitRegister::EAX, 0xFF);
    passed &= jit.AndRegImm(vgdnes::JitRegister::EAX, 0x3F);
    passed &= jit.XorRegImm(vgdnes::JitRegister::EAX, 0x15);
    passed &= jit.OrRegImm(vgdnes::JitRegister::EAX, 0x20);
    passed &= jit.Ret();

    if(passed)
    {
        passed &= RunJitResult(jit, "AND/XOR/OR immediate", 42);
    }

    // CMP and TEST. These instructions modify native flags.
    jit.Reset();

    passed &= jit.MovRegImm(vgdnes::JitRegister::EAX, 42);
    passed &= jit.MovRegImm(vgdnes::JitRegister::ECX, 42);
    passed &= jit.CmpRegReg(vgdnes::JitRegister::EAX, vgdnes::JitRegister::ECX);
    passed &= jit.TestRegReg(vgdnes::JitRegister::EAX, vgdnes::JitRegister::ECX);
    passed &= jit.Ret();

    if(passed)
    {
        passed &= RunJitResult(jit, "CMP/TEST register", 42);
    }

    jit.Reset();

    passed &= jit.MovRegImm(vgdnes::JitRegister::EAX, 42);
    passed &= jit.CmpRegImm(vgdnes::JitRegister::EAX, 42);
    passed &= jit.TestRegImm(vgdnes::JitRegister::EAX, 0xFF);
    passed &= jit.Ret();

    if(passed)
    {
        passed &= RunJitResult(jit, "CMP/TEST immediate", 42);
    }

    // PUSH/POP.
    jit.Reset();

    passed &= jit.MovRegImm(vgdnes::JitRegister::EAX, 42);
    passed &= jit.PushReg(vgdnes::JitRegister::EAX);
    passed &= jit.MovRegImm(vgdnes::JitRegister::EAX, 0);
    passed &= jit.PopReg(vgdnes::JitRegister::EAX);
    passed &= jit.Ret();

    if(passed)
    {
        passed &= RunJitResult(jit, "PUSH/POP", 42);
    }

    return passed;
}

static bool RunJitAddressTest(vgdnes::Jit& jit, const char* name, int expected)
{
    JitTestFunction function = reinterpret_cast<JitTestFunction>(jit.GetCode());
    int result = function();

    printf("%s: expected %d, got %d\n", name, expected, result);

    return result == expected;
}

bool TestJitAddressing()
{
    vgdnes::Jit jit;

    if(!jit.IsAvailable())
    {
        return false;
    }

    uint32_t address = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_JitIndexedMemory));
    bool passed = true;

    // [base + displacement]
    jit.Reset();

    passed &= jit.MovRegImm(vgdnes::JitRegister::EAX, address);
    passed &= jit.MovRegMemBaseDisp(vgdnes::JitRegister::ECX, vgdnes::JitRegister::EAX, 12);
    passed &= jit.MovRegReg(vgdnes::JitRegister::EAX, vgdnes::JitRegister::ECX);
    passed &= jit.Ret();

    if(passed)
    {
        passed &= RunJitAddressTest(jit, "Base + displacement", 42);
    }

    // [base + index * 4 + displacement]
    jit.Reset();

    passed &= jit.MovRegImm(vgdnes::JitRegister::EAX, address);
    passed &= jit.MovRegImm(vgdnes::JitRegister::ECX, 2);
    passed &= jit.MovRegMemIndexed(vgdnes::JitRegister::EDX, vgdnes::JitRegister::EAX, vgdnes::JitRegister::ECX, vgdnes::JitScale::Scale4, 4);
    passed &= jit.MovRegReg(vgdnes::JitRegister::EAX, vgdnes::JitRegister::EDX);
    passed &= jit.Ret();

    if(passed)
    {
        passed &= RunJitAddressTest(jit, "Indexed scale 4", 42);
    }

    // Indexed memory write followed by indexed memory read.
    jit.Reset();

    passed &= jit.MovRegImm(vgdnes::JitRegister::EAX, address);
    passed &= jit.MovRegImm(vgdnes::JitRegister::ECX, 2);
    passed &= jit.MovRegImm(vgdnes::JitRegister::EDX, 42);
    passed &= jit.MovMemRegIndexed(vgdnes::JitRegister::EAX, vgdnes::JitRegister::ECX, vgdnes::JitScale::Scale4, 4, vgdnes::JitRegister::EDX);
    passed &= jit.MovRegMemIndexed(vgdnes::JitRegister::EAX, vgdnes::JitRegister::EAX, vgdnes::JitRegister::ECX, vgdnes::JitScale::Scale4, 4);
    passed &= jit.Ret();

    if(passed)
    {
        passed &= RunJitAddressTest(jit, "Indexed memory write/read", 42);
    }

    // ESP as a base register requires a SIB byte.
    jit.Reset();

    passed &= jit.MovRegImm(vgdnes::JitRegister::EAX, address);
    passed &= jit.PushReg(vgdnes::JitRegister::EAX);
    passed &= jit.MovRegReg(vgdnes::JitRegister::ESP, vgdnes::JitRegister::ESP);
    passed &= jit.MovRegMemBaseDisp(vgdnes::JitRegister::EAX, vgdnes::JitRegister::ESP, 0);
    passed &= jit.AddRegImm(vgdnes::JitRegister::ESP, 4);
    passed &= jit.MovRegMemBaseDisp(vgdnes::JitRegister::EAX, vgdnes::JitRegister::EAX, 12);
    passed &= jit.Ret();

    if(passed)
    {
        passed &= RunJitAddressTest(jit, "ESP base addressing", 42);
    }

    return passed;
}

bool TestJitBranches()
{
    vgdnes::Jit jit;

    if(!jit.IsAvailable())
    {
        return false;
    }

    typedef int (*JitFunction)();

    bool passed = true;

    // Forward unconditional jump.
    {
        jit.Reset();
        vgdnes::Jit::Label target;

        passed &= jit.Jump(target);
        passed &= jit.MovRegImm(vgdnes::JitRegister::EAX, 0);
        jit.Bind(target);
        passed &= jit.MovRegImm(vgdnes::JitRegister::EAX, 42);
        passed &= jit.Ret();

        if(passed)
        {
            passed &= reinterpret_cast<JitFunction>(jit.GetCode())() == 42;
        }
    }

    // Conditional jump: JE.
    {
        jit.Reset();
        vgdnes::Jit::Label target;

        passed &= jit.MovRegImm(vgdnes::JitRegister::EAX, 42);
        passed &= jit.CmpRegImm(vgdnes::JitRegister::EAX, 42);
        passed &= jit.Jump(vgdnes::JitCondition::Equal, target);
        passed &= jit.MovRegImm(vgdnes::JitRegister::EAX, 0);
        jit.Bind(target);
        passed &= jit.Ret();

        if(passed)
        {
            passed &= reinterpret_cast<JitFunction>(jit.GetCode())() == 42;
        }
    }

    // Backward jump: loop three times.
    {
        jit.Reset();
        vgdnes::Jit::Label loop;

        passed &= jit.MovRegImm(vgdnes::JitRegister::ECX, 3);
        passed &= jit.MovRegImm(vgdnes::JitRegister::EAX, 0);

        jit.Bind(loop);

        passed &= jit.IncReg(vgdnes::JitRegister::EAX);
        passed &= jit.DecReg(vgdnes::JitRegister::ECX);
        passed &= jit.CmpRegImm(vgdnes::JitRegister::ECX, 0);
        passed &= jit.Jump(vgdnes::JitCondition::NotEqual, loop);
        passed &= jit.Ret();

        if(passed)
        {
            passed &= reinterpret_cast<JitFunction>(jit.GetCode())() == 3;
        }
    }

    return passed;
}

bool TestFunctionCall()
{
    vgdnes::Jit jit;

    if(!jit.BeginFunction())
        return false;

    if(!jit.LoadArgument(vgdnes::JitRegister::ESI, 0))
        return false;

    if(!jit.MovRegImm(vgdnes::JitRegister::EAX, vgdnes::JitBlockResult::BlockExit))
        return false;

    if(!jit.EndFunction())
        return false;

    vgdnes::JitBlockFunction function = reinterpret_cast<vgdnes::JitBlockFunction>(jit.GetCode());

    uint32_t context = 123;
    uint32_t result = function(&context);

    if(result != vgdnes::JitBlockResult::BlockExit)
        return false;

    return true;
}

bool TestJitContextAccess()
{
    vgdnes::Jit jit;

    if(!jit.IsAvailable())
        return false;

    // Function prologue.
    if(!jit.BeginFunction())
        return false;

    // Load the first argument: Jit6502Context*.
    if(!jit.LoadArgument(vgdnes::JitRegister::ESI, 0))
        return false;

    // EAX = context->A
    if(!jit.MovRegMemBaseDisp(vgdnes::JitRegister::EAX, vgdnes::JitRegister::ESI, vgdnes::Jit6502ContextOffset::ContextOffsetA))
        return false;

    // EAX++;
    if(!jit.AddRegImm(vgdnes::JitRegister::EAX, 1))
        return false;

    // context->A = EAX
    if(!jit.MovMemRegBaseDisp(vgdnes::JitRegister::ESI, vgdnes::Jit6502ContextOffset::ContextOffsetA, vgdnes::JitRegister::EAX))
        return false;

    // Return JitBlockContinue.
    if(!jit.MovRegImm(vgdnes::JitRegister::EAX, vgdnes::JitBlockResult::BlockContinue))
        return false;

    // Restore registers and return.
    if(!jit.EndFunction())
        return false;

    vgdnes::Jit6502Context context = {};
    context.A = 41;

    vgdnes::JitBlockFunction function =
        reinterpret_cast<vgdnes::JitBlockFunction>(jit.GetCode());

    uint32_t result = function(&context);

    return result == vgdnes::JitBlockResult::BlockContinue && context.A == 42;
}

int TestCompiler()
{
    struct TestCase
    {
        uint8_t opcode;
        uint8_t operand;
        uint8_t instructionSize;
        uint8_t initialA;
        uint8_t initialX;
        uint8_t initialY;
        uint8_t expectedA;
        uint8_t expectedX;
        uint8_t expectedY;
        uint8_t expectedP;
    };

    const TestCase tests[] =
    {
        // LDA immediate
        { 0xA9, 0x80, 2, 0x11, 0x22, 0x33, 0x80, 0x22, 0x33, 0xCD },
        { 0xA9, 0x00, 2, 0x11, 0x22, 0x33, 0x00, 0x22, 0x33, 0x4F },
        { 0xA9, 0x7F, 2, 0x11, 0x22, 0x33, 0x7F, 0x22, 0x33, 0x4D },

        // LDX immediate
        { 0xA2, 0x80, 2, 0x11, 0x22, 0x33, 0x11, 0x80, 0x33, 0xCD },
        { 0xA2, 0x00, 2, 0x11, 0x22, 0x33, 0x11, 0x00, 0x33, 0x4F },
        { 0xA2, 0x7F, 2, 0x11, 0x22, 0x33, 0x11, 0x7F, 0x33, 0x4D },

        // LDY immediate
        { 0xA0, 0x80, 2, 0x11, 0x22, 0x33, 0x11, 0x22, 0x80, 0xCD },
        { 0xA0, 0x00, 2, 0x11, 0x22, 0x33, 0x11, 0x22, 0x00, 0x4F },
        { 0xA0, 0x7F, 2, 0x11, 0x22, 0x33, 0x11, 0x22, 0x7F, 0x4D },

        // TAX
        { 0xAA, 0x00, 1, 0x80, 0x22, 0x33, 0x80, 0x80, 0x33, 0xCD },
        { 0xAA, 0x00, 1, 0x00, 0x22, 0x33, 0x00, 0x00, 0x33, 0x4F },
        { 0xAA, 0x00, 1, 0x7F, 0x22, 0x33, 0x7F, 0x7F, 0x33, 0x4D },

        // TAY
        { 0xA8, 0x00, 1, 0x80, 0x22, 0x33, 0x80, 0x22, 0x80, 0xCD },
        { 0xA8, 0x00, 1, 0x00, 0x22, 0x33, 0x00, 0x22, 0x00, 0x4F },
        { 0xA8, 0x00, 1, 0x7F, 0x22, 0x33, 0x7F, 0x22, 0x7F, 0x4D },

        // TXA
        { 0x8A, 0x00, 1, 0x11, 0x80, 0x33, 0x80, 0x80, 0x33, 0xCD },
        { 0x8A, 0x00, 1, 0x11, 0x00, 0x33, 0x00, 0x00, 0x33, 0x4F },
        { 0x8A, 0x00, 1, 0x11, 0x7F, 0x33, 0x7F, 0x7F, 0x33, 0x4D },

        // TYA
        { 0x98, 0x00, 1, 0x11, 0x22, 0x80, 0x80, 0x22, 0x80, 0xCD },
        { 0x98, 0x00, 1, 0x11, 0x22, 0x00, 0x00, 0x22, 0x00, 0x4F },
        { 0x98, 0x00, 1, 0x11, 0x22, 0x7F, 0x7F, 0x22, 0x7F, 0x4D },

        // INX
        { 0xE8, 0x00, 1, 0x11, 0x00, 0x33, 0x11, 0x01, 0x33, 0x4D },
        { 0xE8, 0x00, 1, 0x11, 0x7F, 0x33, 0x11, 0x80, 0x33, 0xCD },
        { 0xE8, 0x00, 1, 0x11, 0xFF, 0x33, 0x11, 0x00, 0x33, 0x4F },

        // DEX
        { 0xCA, 0x00, 1, 0x11, 0x01, 0x33, 0x11, 0x00, 0x33, 0x4F },
        { 0xCA, 0x00, 1, 0x11, 0x80, 0x33, 0x11, 0x7F, 0x33, 0x4D },
        { 0xCA, 0x00, 1, 0x11, 0x00, 0x33, 0x11, 0xFF, 0x33, 0xCD },

        // INY
        { 0xC8, 0x00, 1, 0x11, 0x22, 0x00, 0x11, 0x22, 0x01, 0x4D },
        { 0xC8, 0x00, 1, 0x11, 0x22, 0x7F, 0x11, 0x22, 0x80, 0xCD },
        { 0xC8, 0x00, 1, 0x11, 0x22, 0xFF, 0x11, 0x22, 0x00, 0x4F },

        // DEY
        { 0x88, 0x00, 1, 0x11, 0x22, 0x01, 0x11, 0x22, 0x00, 0x4F },
        { 0x88, 0x00, 1, 0x11, 0x22, 0x80, 0x11, 0x22, 0x7F, 0x4D },
        { 0x88, 0x00, 1, 0x11, 0x22, 0x00, 0x11, 0x22, 0xFF, 0xCD },

        // AND immediate
        { 0x29, 0x0F, 2, 0xF0, 0x22, 0x33, 0x00, 0x22, 0x33, 0x4F },
        { 0x29, 0xFF, 2, 0x80, 0x22, 0x33, 0x80, 0x22, 0x33, 0xCD },
        { 0x29, 0x0F, 2, 0x55, 0x22, 0x33, 0x05, 0x22, 0x33, 0x4D },

        // ORA immediate
        { 0x09, 0x00, 2, 0x00, 0x22, 0x33, 0x00, 0x22, 0x33, 0x4F },
        { 0x09, 0x01, 2, 0x80, 0x22, 0x33, 0x81, 0x22, 0x33, 0xCD },
        { 0x09, 0x03, 2, 0x40, 0x22, 0x33, 0x43, 0x22, 0x33, 0x4D },

        // EOR immediate
        { 0x49, 0x55, 2, 0x55, 0x22, 0x33, 0x00, 0x22, 0x33, 0x4F },
        { 0x49, 0x01, 2, 0x80, 0x22, 0x33, 0x81, 0x22, 0x33, 0xCD },
        { 0x49, 0x0F, 2, 0x55, 0x22, 0x33, 0x5A, 0x22, 0x33, 0x4D }
    };

    vgdnes::Jit6502Compiler compiler;

    const uint8_t initialStatus = 0x4D;
    const uint16_t instructionPC = 0x8000;

    for(size_t i = 0; i < sizeof(tests) / sizeof(tests[0]); ++i)
    {
        vgdnes::Jit jit;
        vgdnes::Jit6502Context context;

        memset(&context, 0, sizeof(context));

        context.A = tests[i].initialA;
        context.X = tests[i].initialX;
        context.Y = tests[i].initialY;
        context.P = initialStatus;
        context.PC = instructionPC;
        context.CycleBudget = 10;

        if(!jit.Initialize())
        {
            printf("Test %u: JIT initialization failed\n", static_cast<unsigned>(i + 1));
            return 1;
        }

        if(!compiler.CompileInstruction(jit, instructionPC, tests[i].opcode, tests[i].operand))
        {
            printf("Test %u: compilation failed (opcode %02X)\n",
                   static_cast<unsigned>(i + 1), tests[i].opcode);
            return 2;
        }

        vgdnes::JitBlockFunction function = reinterpret_cast<vgdnes::JitBlockFunction>(jit.GetCode());
        uint32_t result = function(&context);

        uint16_t expectedPC = static_cast<uint16_t>(instructionPC + tests[i].instructionSize);

        printf("Test %02u: %02X %02X Result=%u A=%02X X=%02X Y=%02X P=%02X PC=%04X Cycles=%u Budget=%u\n",
            static_cast<unsigned>(i + 1),
            tests[i].opcode,
            tests[i].operand,
            result,
            context.A,
            context.X,
            context.Y,
            context.P,
            context.PC,
            context.CyclesRemaining,
            context.CycleBudget);

        if(context.A != tests[i].expectedA ||
            context.X != tests[i].expectedX ||
            context.Y != tests[i].expectedY ||
            context.P != tests[i].expectedP ||
            context.PC != expectedPC ||
            context.InstructionPC != instructionPC ||
            context.CyclesRemaining != 0 ||
            context.CycleBudget != 10 ||
            result != 2)
        {
            printf("FAILED: Test %u (opcode %02X)\n",
                static_cast<unsigned>(i + 1), tests[i].opcode);
            return 3;
        }
    }

    printf("All %u compiler tests passed.\n",
           static_cast<unsigned>(sizeof(tests) / sizeof(tests[0])));

    return 0;
}

int TestArithmeticCompiler()
{
    struct TestCase
    {
        uint8_t opcode;
        uint8_t operand;
        uint8_t initialA;
        uint8_t initialP;
        uint8_t expectedA;
        uint8_t expectedP;
    };

    const TestCase tests[] =
    {
        // ADC
        { 0x69, 0x50, 0x50, 0x4D, 0xA1, 0xCC },
        { 0x69, 0x00, 0xFF, 0x4D, 0x00, 0x0F },
        { 0x69, 0x00, 0x7F, 0x4D, 0x80, 0xCC },
        { 0x69, 0x00, 0x00, 0x4C, 0x00, 0x0E },

        // SBC
        { 0xE9, 0x01, 0x80, 0x4D, 0x7F, 0x4D },
        { 0xE9, 0x01, 0x00, 0x4D, 0xFF, 0x8C },
        { 0xE9, 0x00, 0x00, 0x4C, 0xFF, 0x8C },
        { 0xE9, 0x10, 0x50, 0x4D, 0x40, 0x0D }
    };

    vgdnes::Jit6502Compiler compiler;
    const uint16_t instructionPC = 0x8000;

    for(size_t i = 0; i < sizeof(tests) / sizeof(tests[0]); ++i)
    {
        vgdnes::Jit jit;
        vgdnes::Jit6502Context context;
        memset(&context, 0, sizeof(context));

        context.A = tests[i].initialA;
        context.P = tests[i].initialP;
        context.PC = instructionPC;
        context.CycleBudget = 10;

        if(!jit.Initialize())
        {
            printf("Arithmetic test %u: JIT initialization failed\n", static_cast<unsigned>(i + 1));
            return 1;
        }

        if(!compiler.CompileInstruction(jit, instructionPC, tests[i].opcode, tests[i].operand))
        {
            printf("Arithmetic test %u: compilation failed (opcode %02X)\n",
                   static_cast<unsigned>(i + 1), tests[i].opcode);
            return 2;
        }

        vgdnes::JitBlockFunction function = reinterpret_cast<vgdnes::JitBlockFunction>(jit.GetCode());
        uint32_t result = function(&context);

        printf("Arithmetic test %02u: %02X A=%02X P=%02X PC=%04X Budget=%u\n",
            static_cast<unsigned>(i + 1), tests[i].opcode,
            context.A, context.P, context.PC, context.CycleBudget);

        if(context.A != tests[i].expectedA ||
            context.P != tests[i].expectedP ||
            context.PC != static_cast<uint16_t>(instructionPC + 2) ||
            context.InstructionPC != instructionPC ||
            context.CyclesRemaining != 0 ||
            context.CycleBudget != 10 ||
            result != 2)
        {
            printf("FAILED: Arithmetic test %u\n", static_cast<unsigned>(i + 1));
            return 3;
        }
    }

    printf("All %u arithmetic compiler tests passed.\n",
           static_cast<unsigned>(sizeof(tests) / sizeof(tests[0])));
    return 0;
}

static bool CheckJit6502(const char* name, bool condition)
{
    printf("%s: %s\n", name, condition ? "PASSED" : "FAILED");
    return condition;
}

bool TestJit6502Execution()
{
    bool passed = true;
    uint32_t consumed;

    // Instruction execution may exceed the requested budget.
    {
        vgdnes::Jit6502 cpu;
        cpu.ClearMemory();
        cpu.SetPC(0x8000);
        cpu.Write(0x8000, 0xA9);
        cpu.Write(0x8001, 0x42);

        consumed = cpu.Run(1);

        passed &= CheckJit6502("LDA budget 1",
            consumed == 2 && cpu.A() == 0x42 && cpu.PC() == 0x8002);
    }

    // Exact instruction budget.
    {
        vgdnes::Jit6502 cpu;
        cpu.ClearMemory();
        cpu.SetPC(0x8000);
        cpu.Write(0x8000, 0xA9);
        cpu.Write(0x8001, 0x55);

        consumed = cpu.Run(2);

        passed &= CheckJit6502("LDA budget 2",
            consumed == 2 && cpu.A() == 0x55 && cpu.PC() == 0x8002);
    }

    // Multiple instructions in one execution batch.
    {
        vgdnes::Jit6502 cpu;
        cpu.ClearMemory();
        cpu.SetPC(0x8000);
        cpu.Write(0x8000, 0xA9);
        cpu.Write(0x8001, 0x10);
        cpu.Write(0x8002, 0x69);
        cpu.Write(0x8003, 0x20);
        cpu.Write(0x8004, 0xAA);

        consumed = cpu.Run(6);

        passed &= CheckJit6502("Multiple instructions",
            consumed == 6 && cpu.A() == 0x30 &&
            cpu.X() == 0x30 && cpu.PC() == 0x8005);
    }

    // Reset delay is consumed incrementally.
    {
        vgdnes::Jit6502 cpu;
        cpu.ClearMemory();
        cpu.Write(0xFFFC, 0x00);
        cpu.Write(0xFFFD, 0x80);
        cpu.Reset();

        consumed = cpu.Run(1);
        bool partial = consumed == 1 && cpu.PC() == 0x8000;

        consumed = cpu.Run(7);

        passed &= CheckJit6502("Reset delay",
            partial && consumed == 7 && cpu.PC() == 0x8000);
    }

    // BNE is taken because Reset initializes the Zero flag to clear.
    {
        vgdnes::Jit6502 cpu;
        cpu.ClearMemory();
        cpu.Write(0xFFFC, 0x00);
        cpu.Write(0xFFFD, 0x80);
        cpu.Reset();
        cpu.Run(8);

        cpu.Write(0x8000, 0xD0);
        cpu.Write(0x8001, 0x02);
        cpu.Write(0x8002, 0xEA);
        cpu.Write(0x8003, 0xEA);
        cpu.SetPC(0x8000);

        consumed = cpu.Run(1);

        passed &= CheckJit6502("Taken branch",
            consumed == 3 && cpu.PC() == 0x8004);
    }

    // Taken branch crossing a page boundary.
    {
        vgdnes::Jit6502 cpu;
        cpu.ClearMemory();
        cpu.Write(0xFFFC, 0x00);
        cpu.Write(0xFFFD, 0x80);
        cpu.Reset();
        cpu.Run(8);

        cpu.Write(0x80FD, 0xD0);
        cpu.Write(0x80FE, 0x01);
        cpu.SetPC(0x80FD);

        consumed = cpu.Run(1);

        passed &= CheckJit6502("Branch page crossing",
            consumed == 4 && cpu.PC() == 0x8100);
    }

    // Zero budget must not execute an instruction.
    {
        vgdnes::Jit6502 cpu;
        cpu.ClearMemory();
        cpu.SetPC(0x8000);
        cpu.Write(0x8000, 0xA9);
        cpu.Write(0x8001, 0x42);

        consumed = cpu.Run(0);

        passed &= CheckJit6502("Zero cycle budget",
            consumed == 0 && cpu.A() == 0 && cpu.PC() == 0x8000);
    }

    return passed;
}

int TestCompilerBlock()
{
    vgdnes::Jit jit;
    vgdnes::Jit6502Compiler compiler;
    vgdnes::Jit6502Context context;

    memset(&context, 0, sizeof(context));

    context.Memory = NULL;
    context.P = vgdnes::JitFlag::JitUnused;

    vgdnes::Jit6502Compiler::Instruction instructions[] =
    {
        { 0x8000, 0xA9, 0x42 },
        { 0x8002, 0xAA, 0x00 },
        { 0x8003, 0xE8, 0x00 }
    };

    if(!jit.Initialize())
    {
        printf("TestCompilerBlock: JIT initialization failed\n");
        return 1;
    }

    if (!compiler.CompileBlock(jit, instructions, 3))
    {
        printf("TestCompilerBlock: compiler.CompileBlock failed\n");
        return 2;
    }

    vgdnes::JitBlockFunction function = (vgdnes::JitBlockFunction)jit.GetCode();
    uint32_t cycles = function(&context);


    if (context.A != 0x42) return 3;
    if (context.X != 0x43) return 4;
    if (context.PC != 0x8004) return 5;
    if (context.InstructionPC != 0x8003) return 6;
    if (cycles != 6) return 7;
    if (context.CyclesRemaining != 0) return 8;
    if (context.CycleBudget != 0) return 9;

    return 0;
}

int TestJit6502NativeBlock()
{
    vgdnes::Jit6502 cpu;

    const uint8_t program[] =
    {
        0xA9, 0x42, // LDA #$42
        0xAA,       // TAX
        0xE8,       // INX
        0x29, 0x7F, // AND #$7F
        0x8D, 0x00, 0x60 // STA $6000 (interpreter fallback)
    };

    cpu.ClearMemory();
    cpu.Load(0x8000, program, sizeof(program));
    cpu.SetPC(0x8000);

    if(cpu.Run(6) != 6) return 1;
    if(cpu.A() != 0x42) return 2;
    if(cpu.X() != 0x43) return 3;
    if(cpu.PC() != 0x8004) return 4;

    if(cpu.Run(2) != 2) return 5;
    if(cpu.A() != 0x42) return 6;
    if(cpu.PC() != 0x8006) return 7;

    if(cpu.Run(4) != 4) return 8;
    if(cpu.Read(0x6000) != 0x42) return 9;
    if(cpu.PC() != 0x8009) return 10;

    return 0;
}

int main(int argc, char** argv)
{
    bool passed = true;

    passed &= TestJitEmitter();
    passed &= TestJitInstructions();
    passed &= TestJitMemoryInstructions();
    passed &= TestJitAddressing();
    passed &= TestJitBranches();
    passed &= TestFunctionCall();
    passed &= TestJitContextAccess();
    passed &= TestJit6502Execution();

    int compilerResult = TestCompiler();
    if(compilerResult != 0)
    {
        printf("TestCompiler Failed %d.\n", compilerResult);
        passed = false;
    }
    else
    {
        printf("TestCompiler Passed.\n");
    }

    int arithmeticResult = TestArithmeticCompiler();
    if(arithmeticResult != 0)
    {
        printf("TestArithmeticCompiler Failed %d.\n", arithmeticResult);
        passed = false;
    }
    else
    {
        printf("TestArithmeticCompiler Passed.\n");
    }

    int blockResult = TestCompilerBlock();
    if(blockResult != 0)
    {
        printf("TestCompilerBlock Failed %d.\n", blockResult);
        passed = false;
    }
    else
    {
        printf("TestCompilerBlock Passed.\n");
    }

    int nativeBlockResult = TestJit6502NativeBlock();
    if(nativeBlockResult != 0)
    {
        printf("TestJit6502NativeBlock Failed %d.\n", nativeBlockResult);
        passed = false;
    }
    else
    {
        printf("TestJit6502NativeBlock Passed.\n");
    }

    printf("\nOverall result: %s\n", passed ? "PASSED" : "FAILED");
    return passed ? 0 : 1;
}
*/

#include "Nes.hpp"
#include "Jit6502.hpp"

#include "../vgd/Display/DisplayMode13h.hpp"
#include "../vgd/Input/Keyboard.hpp"
#include "../vgd/Input/Joystick.hpp"
#include "../vgd/Util/Clock.hpp"
#include "../vgd/Font/BmpFont.hpp"
#include "../vgd/Font/FontArcade01.hpp"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <stdint.h>

using namespace vgd;

static volatile sig_atomic_t StopRequested = 0;

static const uint8_t NesMasterPalette[64][3] =
{
    {0x7C,0x7C,0x7C},{0x00,0x00,0xFC},{0x00,0x00,0xBC},{0x44,0x28,0xBC},
    {0x94,0x00,0x84},{0xA8,0x00,0x20},{0xA8,0x10,0x00},{0x88,0x14,0x00},
    {0x50,0x30,0x00},{0x00,0x78,0x00},{0x00,0x68,0x00},{0x00,0x58,0x00},
    {0x00,0x40,0x58},{0x00,0x00,0x00},{0x00,0x00,0x00},{0x00,0x00,0x00},
    {0xBC,0xBC,0xBC},{0x00,0x78,0xF8},{0x00,0x58,0xF8},{0x68,0x44,0xFC},
    {0xD8,0x00,0xCC},{0xE4,0x00,0x58},{0xF8,0x38,0x00},{0xE4,0x5C,0x10},
    {0xAC,0x7C,0x00},{0x00,0xB8,0x00},{0x00,0xA8,0x00},{0x00,0xA8,0x44},
    {0x00,0x88,0x88},{0x00,0x00,0x00},{0x00,0x00,0x00},{0x00,0x00,0x00},
    {0xF8,0xF8,0xF8},{0x3C,0xBC,0xFC},{0x68,0x88,0xFC},{0x98,0x78,0xF8},
    {0xF8,0x78,0xF8},{0xF8,0x58,0x98},{0xF8,0x78,0x58},{0xFC,0xA0,0x44},
    {0xF8,0xB8,0x00},{0xB8,0xF8,0x18},{0x58,0xD8,0x54},{0x58,0xF8,0x98},
    {0x00,0xE8,0xD8},{0x78,0x78,0x78},{0x00,0x00,0x00},{0x00,0x00,0x00},
    {0xFC,0xFC,0xFC},{0xA4,0xE4,0xFC},{0xB8,0xB8,0xF8},{0xD8,0xB8,0xF8},
    {0xF8,0xB8,0xF8},{0xF8,0xA4,0xC0},{0xF0,0xD0,0xB0},{0xFC,0xE0,0xA8},
    {0xF8,0xD8,0x78},{0xD8,0xF8,0x78},{0xB8,0xF8,0xB8},{0xB8,0xF8,0xD8},
    {0x00,0xFC,0xFC},{0xF8,0xD8,0xF8},{0x00,0x00,0x00},{0x00,0x00,0x00}
};

static void HandleSignal(int signalNumber)
{
    (void)signalNumber;
    StopRequested = 1;
}

struct Application
{
    DisplayMode13h Display;
    Keyboard KeyboardInput;
    Joystick JoystickInput;

    //vgdnes::Nes<vgdnes::Cpu6502> Nes;
    vgdnes::Nes<vgdnes::Jit6502> Nes;
    vgdnes::VideoSurface VideoSurface;

    Clock FrameClock;
    FontArcade01 FpsFont;

    uint64_t FpsLastUpdate;
    unsigned int FpsFrameCount;
    unsigned int Fps;
    unsigned int TargetFps;

    bool DisplayInitialized;
    bool KeyboardInitialized;
    bool JoystickInitialized;
    bool NesInitialized;

    Application()
        : FpsLastUpdate(0),
          FpsFrameCount(0),
          Fps(60),
          TargetFps(60),
          DisplayInitialized(false),
          KeyboardInitialized(false),
          JoystickInitialized(false),
          NesInitialized(false)
    {
        FrameClock.Reset();
    }

    bool InitializePalette()
    {
        uint8_t palette[256 * 3];
        memset(palette, 0, sizeof(palette));
        memcpy(palette, NesMasterPalette, sizeof(NesMasterPalette));

        if (!Display.SetPalette(palette))
        {
            fprintf(stderr, "vgdnes: failed to initialize VGA palette.\n");
            return false;
        }

        return true;
    }

    bool Initialize(const char* romPath, int verticalOffset)
    {
        if (!Display.Initialize())
        {
            fprintf(stderr, "vgdnes: display initialization failed.\n");
            return false;
        }

        DisplayInitialized = true;

        if (!InitializePalette())
            return false;

        if (!KeyboardInput.Initialize())
        {
            fprintf(stderr, "vgdnes: keyboard initialization failed.\n");
            return false;
        }

        KeyboardInitialized = true;

        if (JoystickInput.Initialize())
        {
            JoystickInitialized = true;
            JoystickInput.SetDeadZone(6000);
            printf("vgdnes: joystick initialized (%d buttons).\n",
                JoystickInput.GetButtonCount());
        }
        else
        {
            printf("vgdnes: no compatible joystick found; using keyboard.\n");
        }

        if (Nes.Initialize() != vgdnes::ResultOK)
        {
            fprintf(stderr, "vgdnes: runtime initialization failed.\n");
            return false;
        }

        NesInitialized = true;

        vgdnes::Result result = Nes.LoadRom(romPath);

        if (result != vgdnes::ResultOK)
        {
            fprintf(stderr, "vgdnes: ROM loading failed (error %d).\n",
                (int)result);
            return false;
        }

        VideoSurface.Pixels = Display.GetBackBuffer();
        VideoSurface.Width = Display.GetWidth();
        VideoSurface.Height = Display.GetHeight();
        VideoSurface.Pitch = Display.GetBackBufferPitch();
        VideoSurface.VerticalOffset = verticalOffset;

        if (!VideoSurface.Pixels)
        {
            fprintf(stderr, "vgdnes: invalid display framebuffer.\n");
            return false;
        }

        Nes.SetVideoSurface(VideoSurface);

        printf("vgdnes: running %s\n", romPath);
        return true;
    }

    uint8_t GetControllerButtons()
    {
        uint8_t buttons = 0;

        if (KeyboardInput.IsDown(Keyboard::KeyZ) ||
            (JoystickInitialized && JoystickInput.GetButtonCount() > 0 &&
             JoystickInput.IsButtonPressed(0)))
            buttons |= 0x01;

        if (KeyboardInput.IsDown(Keyboard::KeyX) ||
            (JoystickInitialized && JoystickInput.GetButtonCount() > 1 &&
             JoystickInput.IsButtonPressed(1)))
            buttons |= 0x02;

        if (KeyboardInput.IsDown(Keyboard::KeyRightCtrl) ||
            (JoystickInitialized && JoystickInput.GetButtonCount() > 2 &&
             JoystickInput.IsButtonPressed(2)))
            buttons |= 0x04;

        if (KeyboardInput.IsDown(Keyboard::KeyEnter) ||
            (JoystickInitialized && JoystickInput.GetButtonCount() > 3 &&
             JoystickInput.IsButtonPressed(3)))
            buttons |= 0x08;

        if (KeyboardInput.IsDown(Keyboard::KeyUp) ||
            (JoystickInitialized &&
             (JoystickInput.IsDirectionPressed(Joystick::DirectionUp) ||
              JoystickInput.GetAxisY() < -6000)))
            buttons |= 0x10;

        if (KeyboardInput.IsDown(Keyboard::KeyDown) ||
            (JoystickInitialized &&
             (JoystickInput.IsDirectionPressed(Joystick::DirectionDown) ||
              JoystickInput.GetAxisY() > 6000)))
            buttons |= 0x20;

        if (KeyboardInput.IsDown(Keyboard::KeyLeft) ||
            (JoystickInitialized &&
             (JoystickInput.IsDirectionPressed(Joystick::DirectionLeft) ||
              JoystickInput.GetAxisX() < -6000)))
            buttons |= 0x40;

        if (KeyboardInput.IsDown(Keyboard::KeyRight) ||
            (JoystickInitialized &&
             (JoystickInput.IsDirectionPressed(Joystick::DirectionRight) ||
              JoystickInput.GetAxisX() > 6000)))
            buttons |= 0x80;

        return buttons;
    }

    void DrawFpsOverlay()
    {
        uint64_t now = Clock::GetTimeNanoseconds();

        if (!FpsLastUpdate)
            FpsLastUpdate = now;

        ++FpsFrameCount;

        uint64_t elapsed = now - FpsLastUpdate;

        if (elapsed >= 1000000000ULL)
        {
            Fps = (unsigned int)((uint64_t)FpsFrameCount *
                1000000000ULL / elapsed);

            FpsFrameCount = 0;
            FpsLastUpdate = now;
        }

        char text[16];
        snprintf(text, sizeof(text), "FPS %u", Fps);
        Display.DrawText(FpsFont, text, 4, 4, 1);
    }

    void LimitFrameRate()
    {
        if (!TargetFps)
        {
            FrameClock.Reset();
            return;
        }

        const uint64_t frameDuration = 1000000000ULL / TargetFps;
        uint64_t elapsed = FrameClock.GetElapsedNanoseconds();

        while (elapsed < frameDuration)
            elapsed = FrameClock.GetElapsedNanoseconds();

        FrameClock.Reset();
    }

    int Run()
    {
        // Refresh the borrowed pointer in case the display changes buffers.
        VideoSurface.Pixels = Display.GetBackBuffer();
        VideoSurface.Width = Display.GetWidth();
        VideoSurface.Height = Display.GetHeight();
        VideoSurface.Pitch = Display.GetBackBufferPitch();
        Nes.SetVideoSurface(VideoSurface);

        while (!StopRequested)
        {
            KeyboardInput.Update();

            if (JoystickInitialized)
                JoystickInput.Update();

            if (!KeyboardInput.IsConsoleActive() ||
                KeyboardInput.IsDown(Keyboard::KeyEscape))
                break;

            Nes.SetControllerButtons(0, GetControllerButtons());

            vgdnes::Result result = Nes.RunFrame();

            if (result != vgdnes::ResultOK)
            {
                fprintf(stderr, "vgdnes: frame execution failed (%d).\n",
                    (int)result);
                return 1;
            }
            
            //Display.Clear(0);
            DrawFpsOverlay();

            if (!Display.Present())
            {
                fprintf(stderr, "vgdnes: display presentation failed.\n");
                return 1;
            }

            LimitFrameRate();
        }

        return 0;
    }

    void Shutdown()
    {
        if (NesInitialized)
        {
            Nes.Shutdown();
            NesInitialized = false;
        }

        if (JoystickInitialized)
        {
            JoystickInput.Shutdown();
            JoystickInitialized = false;
        }

        if (KeyboardInitialized)
        {
            KeyboardInput.Shutdown();
            KeyboardInitialized = false;
        }

        if (DisplayInitialized)
        {
            Display.Shutdown();
            DisplayInitialized = false;
        }
    }
};

int main(int argc, char** argv)
{
    struct sigaction action;
    memset(&action, 0, sizeof(action));
    action.sa_handler = HandleSignal;
    sigemptyset(&action.sa_mask);

    sigaction(SIGINT, &action, NULL);
    sigaction(SIGTERM, &action, NULL);
    sigaction(SIGHUP, &action, NULL);

    const char* romPath = argc > 1 ? argv[1] : "smb.nes";
    int verticalOffset = 20;

    if (argc > 2)
    {
        char* end = NULL;
        long value = strtol(argv[2], &end, 10);

        if (end == argv[2] || *end != '\0' || value < 0 || value > 40)
        {
            fprintf(stderr, "Usage: %s [rom-path] [vertical-offset: 0-40]\n",
                argv[0]);
            return 1;
        }

        verticalOffset = (int)value;
    }

    Application application;

    bool initialized = application.Initialize(romPath, verticalOffset);
    int result = initialized ? application.Run() : 1;

    application.Shutdown();
    return result;
}
    