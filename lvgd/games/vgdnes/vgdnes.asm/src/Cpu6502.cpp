#include "Cpu6502.hpp"
#include <string.h>

namespace vgdnes
{

Cpu6502::Cpu6502() :
    m_A(0), m_X(0), m_Y(0), m_SP(0xFD), m_P(Unused | InterruptDisable),
    m_Opcode(0), m_Cycles(0), m_PC(0), m_Address(0), m_Relative(0),
    m_InstructionPC(0), m_IrqPending(false), m_NmiPending(false),
    m_IoContext(NULL), m_IoReadHandler(NULL), m_IoWriteHandler(NULL)
{
    memset(m_Memory, 0, sizeof(m_Memory));
}

void Cpu6502::ClearMemory(uint8_t value)
{
    memset(m_Memory, value, sizeof(m_Memory));
}

void Cpu6502::Reset()
{
    m_A = 0;
    m_X = 0;
    m_Y = 0;
    m_SP = 0xFD;
    m_P = Unused | InterruptDisable;
    m_Opcode = 0;
    m_Address = 0;
    m_Relative = 0;
    m_IrqPending = false;
    m_NmiPending = false;
    m_PC = (uint16_t)(m_Memory[0xFFFC] | (m_Memory[0xFFFD] << 8));
    m_Cycles = 8;
    m_InstructionPC = m_PC;
}

void Cpu6502::SetPC(uint16_t address)
{
    m_PC = address;
    m_Cycles = 0;
}

void Cpu6502::SetVector(uint16_t address, uint16_t target)
{
    m_Memory[address] = (uint8_t)target;
    m_Memory[(uint16_t)(address + 1)] = (uint8_t)(target >> 8);
}

void Cpu6502::Load(uint16_t address, const uint8_t* data, size_t size)
{
    if(size > 65536u - address)
        size = 65536u - address;

    memcpy(m_Memory + address, data, size);
}

uint8_t* Cpu6502::Memory()
{
    return m_Memory;
}

const uint8_t* Cpu6502::Memory() const
{
    return m_Memory;
}

void Cpu6502::Run(uint32_t cycles)
{
    RunNative(cycles);
}

void Cpu6502::Clock()
{
    Run(1);
}

void Cpu6502::IRQ()
{
    m_IrqPending = true;
}

void Cpu6502::NMI()
{
    m_NmiPending = true;
}

bool Cpu6502::IsComplete() const
{
    return m_Cycles == 0;
}

bool Cpu6502::IsRunning() const
{
    return true;
}

uint8_t Cpu6502::GetCyclesRemaining() const
{
    return m_Cycles;
}

uint8_t Cpu6502::A() const
{
    return m_A;
}

uint8_t Cpu6502::X() const
{
    return m_X;
}

uint8_t Cpu6502::Y() const
{
    return m_Y;
}

uint8_t Cpu6502::SP() const
{
    return m_SP;
}

uint16_t Cpu6502::PC() const
{
    return m_PC;
}

uint8_t Cpu6502::Status() const
{
    return m_P;
}

void Cpu6502::SetIoHandlers(void* context, IoReadHandler readHandler, IoWriteHandler writeHandler)
{
    m_IoContext = context;
    m_IoReadHandler = readHandler;
    m_IoWriteHandler = writeHandler;
}

uint8_t Cpu6502::ReadData(uint16_t address) const
{
    if(address < 0x2000 || address > 0x4017 || !m_IoReadHandler)
        return m_Memory[address];

    uint8_t value;

    if(m_IoReadHandler(m_IoContext, address, value))
        return value;

    return m_Memory[address];
}

void Cpu6502::WriteData(uint16_t address, uint8_t value)
{
    if((address >= 0x2000 && address <= 0x4017) ||
       address >= 0x6000)
    {
        if(m_IoWriteHandler && m_IoWriteHandler(m_IoContext, address, value))
            return;
    }

    m_Memory[address] = value;
}

uint8_t Cpu6502::Read(uint16_t address) const
{
    return ReadData(address);
}

void Cpu6502::Write(uint16_t address, uint8_t value)
{
    WriteData(address, value);
}

void Cpu6502::RunNative(uint32_t cycles)
{
    if(cycles == 0)
        return;

    if(m_NmiPending)
        m_Cycles = 0;

    if(m_Cycles != 0)
    {
        uint32_t consumed = cycles < m_Cycles ? cycles : m_Cycles;
        m_Cycles = static_cast<uint8_t>(m_Cycles - consumed);
        cycles -= consumed;

        if(cycles == 0)
            return;
    }

    Cpu6502NativeState state;

    state.memory = m_Memory;
    state.pc = m_PC;
    state.a = m_A;
    state.x = m_X;
    state.y = m_Y;
    state.sp = m_SP;
    state.p = m_P;
    state.cycles = 0;
    state.ioContext = m_IoContext;
    state.ioReadHandler = m_IoReadHandler;
    state.ioWriteHandler = m_IoWriteHandler;
    state.irqPending = &m_IrqPending;
    state.nmiPending = &m_NmiPending;

    Cpu6502NativeExecute(&state, cycles);

    m_PC = static_cast<uint16_t>(state.pc);
    m_A = state.a;
    m_X = state.x;
    m_Y = state.y;
    m_SP = state.sp;
    m_P = state.p;
    m_Cycles = state.cycles;
}

}