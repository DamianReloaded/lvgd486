
#include "Cpu6502.hpp"
#include <string.h>

namespace vgdnes
{

Cpu6502::Handler Cpu6502::m_Dispatch[256];
bool Cpu6502::m_TableReady = false;

#define SET(c,o,m,n) do { m_Dispatch[(c)] = &Cpu6502::ExecuteSpecialized<o,m,n,0>; } while(0)
#define READ(c,o,m,n) SET(c,o,m,n)
#define PAGE(c,o,m,n) do { m_Dispatch[(c)] = &Cpu6502::ExecuteSpecialized<o,m,n,PagePenalty>; } while(0)

#define BRANCH6502(condition) \
    do \
    { \
        if(condition) \
        { \
            ++m_Cycles; \
            uint16_t branchTarget = (uint16_t)(m_PC + (int16_t)m_Relative); \
            if((m_PC & 0xFF00) != (branchTarget & 0xFF00)) ++m_Cycles; \
            m_PC = branchTarget; \
        } \
    } while(0)

static inline __attribute__((always_inline)) uint16_t Add6502(uint8_t a, uint8_t b, uint8_t carry)
{
    uint16_t result = a;
    uint16_t operand = (uint16_t)b + carry;
    asm volatile("addw %1, %0" : "+r" (result) : "rm" (operand) : "cc");
    return result;
}

#define LOGIC6502(instruction) \
    do \
    { \
        uint8_t zero; \
        asm volatile \
        ( \
            #instruction "b %2, %0\n\t" \
            "setz %1" \
            : "+&q" (m_A), "=q" (zero) \
            : "q" (value) \
            : "cc" \
        ); \
        m_P=(uint8_t)((m_P&~(Zero|Negative))|(zero?Zero:0)|(m_A&Negative)); \
    } while(0)

#define COMPARE6502(reg) \
    do \
    { \
        uint16_t compareFlags; \
        asm volatile \
        ( \
            "cmpb %2, %1\n\t" \
            "lahf" \
            : "=a" (compareFlags) \
            : "q" (reg), "qm" (value) \
            : "cc" \
        ); \
        compareFlags = (uint8_t)(compareFlags >> 8); \
        m_P = (uint8_t)((m_P & ~(Carry | Zero | Negative)) | \
            ((compareFlags & 0x01) ? 0 : Carry) | \
            ((compareFlags & 0x40) ? Zero : 0) | \
            ((compareFlags & 0x80) ? Negative : 0)); \
    } while(0)

void Cpu6502::InitializeTable()
{
    if(m_TableReady) return;

    Handler defaultHandler = &Cpu6502::ExecuteSpecialized<NOP,Implied,2,0>;

    for(unsigned i = 0; i < 256; ++i)
        m_Dispatch[i] = defaultHandler;

    READ(0x69,ADC,Immediate,2); READ(0x65,ADC,ZeroPage,3); READ(0x75,ADC,ZeroPageX,4); READ(0x6D,ADC,Absolute,4); PAGE(0x7D,ADC,AbsoluteX,4); PAGE(0x79,ADC,AbsoluteY,4); READ(0x61,ADC,IndirectX,6); PAGE(0x71,ADC,IndirectY,5);
    READ(0x29,AND,Immediate,2); READ(0x25,AND,ZeroPage,3); READ(0x35,AND,ZeroPageX,4); READ(0x2D,AND,Absolute,4); PAGE(0x3D,AND,AbsoluteX,4); PAGE(0x39,AND,AbsoluteY,4); READ(0x21,AND,IndirectX,6); PAGE(0x31,AND,IndirectY,5);
    SET(0x0A,ASL,Accumulator,2); READ(0x06,ASL,ZeroPage,5); READ(0x16,ASL,ZeroPageX,6); READ(0x0E,ASL,Absolute,6); READ(0x1E,ASL,AbsoluteX,7);
    SET(0x90,BCC,Relative,2); SET(0xB0,BCS,Relative,2); SET(0xF0,BEQ,Relative,2); SET(0x30,BMI,Relative,2); SET(0xD0,BNE,Relative,2); SET(0x10,BPL,Relative,2); SET(0x50,BVC,Relative,2); SET(0x70,BVS,Relative,2);
    READ(0x24,BIT,ZeroPage,3); READ(0x2C,BIT,Absolute,4); SET(0x00,BRK,Implied,7);
    SET(0x18,CLC,Implied,2); SET(0xD8,CLD,Implied,2); SET(0x58,CLI,Implied,2); SET(0xB8,CLV,Implied,2);
    READ(0xC9,CMP,Immediate,2); READ(0xC5,CMP,ZeroPage,3); READ(0xD5,CMP,ZeroPageX,4); READ(0xCD,CMP,Absolute,4); PAGE(0xDD,CMP,AbsoluteX,4); PAGE(0xD9,CMP,AbsoluteY,4); READ(0xC1,CMP,IndirectX,6); PAGE(0xD1,CMP,IndirectY,5);
    READ(0xE0,CPX,Immediate,2); READ(0xE4,CPX,ZeroPage,3); READ(0xEC,CPX,Absolute,4); READ(0xC0,CPY,Immediate,2); READ(0xC4,CPY,ZeroPage,3); READ(0xCC,CPY,Absolute,4);
    READ(0xC6,DEC,ZeroPage,5); READ(0xD6,DEC,ZeroPageX,6); READ(0xCE,DEC,Absolute,6); READ(0xDE,DEC,AbsoluteX,7); SET(0xCA,DEX,Implied,2); SET(0x88,DEY,Implied,2);
    READ(0x49,EOR,Immediate,2); READ(0x45,EOR,ZeroPage,3); READ(0x55,EOR,ZeroPageX,4); READ(0x4D,EOR,Absolute,4); PAGE(0x5D,EOR,AbsoluteX,4); PAGE(0x59,EOR,AbsoluteY,4); READ(0x41,EOR,IndirectX,6); PAGE(0x51,EOR,IndirectY,5);
    READ(0xE6,INC,ZeroPage,5); READ(0xF6,INC,ZeroPageX,6); READ(0xEE,INC,Absolute,6); READ(0xFE,INC,AbsoluteX,7); SET(0xE8,INX,Implied,2); SET(0xC8,INY,Implied,2);
    SET(0x4C,JMP,Absolute,3); SET(0x6C,JMP,Indirect,5); SET(0x20,JSR,Absolute,6);
    READ(0xA9,LDA,Immediate,2); READ(0xA5,LDA,ZeroPage,3); READ(0xB5,LDA,ZeroPageX,4); READ(0xAD,LDA,Absolute,4); PAGE(0xBD,LDA,AbsoluteX,4); PAGE(0xB9,LDA,AbsoluteY,4); READ(0xA1,LDA,IndirectX,6); PAGE(0xB1,LDA,IndirectY,5);
    READ(0xA2,LDX,Immediate,2); READ(0xA6,LDX,ZeroPage,3); READ(0xB6,LDX,ZeroPageY,4); READ(0xAE,LDX,Absolute,4); PAGE(0xBE,LDX,AbsoluteY,4);
    READ(0xA0,LDY,Immediate,2); READ(0xA4,LDY,ZeroPage,3); READ(0xB4,LDY,ZeroPageX,4); READ(0xAC,LDY,Absolute,4); PAGE(0xBC,LDY,AbsoluteX,4);
    SET(0x4A,LSR,Accumulator,2); READ(0x46,LSR,ZeroPage,5); READ(0x56,LSR,ZeroPageX,6); READ(0x4E,LSR,Absolute,6); READ(0x5E,LSR,AbsoluteX,7);
    READ(0x09,ORA,Immediate,2); READ(0x05,ORA,ZeroPage,3); READ(0x15,ORA,ZeroPageX,4); READ(0x0D,ORA,Absolute,4); PAGE(0x1D,ORA,AbsoluteX,4); PAGE(0x19,ORA,AbsoluteY,4); READ(0x01,ORA,IndirectX,6); PAGE(0x11,ORA,IndirectY,5);
    SET(0x48,PHA,Implied,3); SET(0x08,PHP,Implied,3); SET(0x68,PLA,Implied,4); SET(0x28,PLP,Implied,4);
    SET(0x2A,ROL,Accumulator,2); READ(0x26,ROL,ZeroPage,5); READ(0x36,ROL,ZeroPageX,6); READ(0x2E,ROL,Absolute,6); READ(0x3E,ROL,AbsoluteX,7);
    SET(0x6A,ROR,Accumulator,2); READ(0x66,ROR,ZeroPage,5); READ(0x76,ROR,ZeroPageX,6); READ(0x6E,ROR,Absolute,6); READ(0x7E,ROR,AbsoluteX,7);
    SET(0x40,RTI,Implied,6); SET(0x60,RTS,Implied,6);
    READ(0xE9,SBC,Immediate,2); READ(0xE5,SBC,ZeroPage,3); READ(0xF5,SBC,ZeroPageX,4); READ(0xED,SBC,Absolute,4); PAGE(0xFD,SBC,AbsoluteX,4); PAGE(0xF9,SBC,AbsoluteY,4); READ(0xE1,SBC,IndirectX,6); PAGE(0xF1,SBC,IndirectY,5); READ(0xEB,SBC,Immediate,2);
    SET(0x38,SEC,Implied,2); SET(0xF8,SED,Implied,2); SET(0x78,SEI,Implied,2);
    SET(0x85,STA,ZeroPage,3); SET(0x95,STA,ZeroPageX,4); SET(0x8D,STA,Absolute,4); SET(0x9D,STA,AbsoluteX,5); SET(0x99,STA,AbsoluteY,5); SET(0x81,STA,IndirectX,6); SET(0x91,STA,IndirectY,6);
    SET(0x86,STX,ZeroPage,3); SET(0x96,STX,ZeroPageY,4); SET(0x8E,STX,Absolute,4); SET(0x84,STY,ZeroPage,3); SET(0x94,STY,ZeroPageX,4); SET(0x8C,STY,Absolute,4);
    SET(0xAA,TAX,Implied,2); SET(0xA8,TAY,Implied,2); SET(0xBA,TSX,Implied,2); SET(0x8A,TXA,Implied,2); SET(0x9A,TXS,Implied,2); SET(0x98,TYA,Implied,2);

    const uint8_t impliedNops[] = {0x1A,0x3A,0x5A,0x7A,0xDA,0xFA};
    for(unsigned i = 0; i < sizeof(impliedNops); ++i)
        SET(impliedNops[i],NOP,Implied,2);

    const uint8_t immediateNops[] = {0x80,0x82,0x89,0xC2,0xE2};
    for(unsigned i = 0; i < sizeof(immediateNops); ++i)
        SET(immediateNops[i],NOP,Immediate,2);

    const uint8_t zpNops[] = {0x04,0x44,0x64};
    for(unsigned i = 0; i < sizeof(zpNops); ++i)
        SET(zpNops[i],NOP,ZeroPage,3);

    const uint8_t zpxNops[] = {0x14,0x34,0x54,0x74,0xD4,0xF4};
    for(unsigned i = 0; i < sizeof(zpxNops); ++i)
        SET(zpxNops[i],NOP,ZeroPageX,4);

    SET(0x0C,NOP,Absolute,4);

    const uint8_t absxNops[] = {0x1C,0x3C,0x5C,0x7C,0xDC,0xFC};
    for(unsigned i = 0; i < sizeof(absxNops); ++i)
        PAGE(absxNops[i],NOP,AbsoluteX,4);

    m_TableReady = true;
}

Cpu6502::Cpu6502() :
    m_A(0),m_X(0),m_Y(0),m_SP(0xFD),m_P(Unused|InterruptDisable),
    m_Opcode(0),m_Cycles(0),m_PC(0),m_Address(0),m_Relative(0),
    m_IoContext(NULL),m_IoReadHandler(NULL),m_IoWriteHandler(NULL),m_InstructionPC(0), m_NmiPending(false)
{
    InitializeTable();
    memset(m_Memory,0,sizeof(m_Memory));
}

void Cpu6502::ClearMemory(uint8_t value)
{
    memset(m_Memory,value,sizeof(m_Memory));
}

void Cpu6502::Reset()
{
    m_A=m_X=m_Y=0;
    m_SP=0xFD;
    m_P=Unused|InterruptDisable;
    m_Opcode=0;
    m_Address=m_Relative=0;
    m_PC=(uint16_t)(m_Memory[0xFFFC]|(m_Memory[0xFFFD]<<8));
    m_Cycles=8;
    m_InstructionPC=m_PC;
    m_NmiPending = false;
}

void Cpu6502::SetPC(uint16_t address)
{
    m_PC=address;
    m_Cycles=0;
}

void Cpu6502::SetVector(uint16_t address,uint16_t target)
{
    m_Memory[address]=(uint8_t)target;
    m_Memory[(uint16_t)(address+1)]=(uint8_t)(target>>8);
}

void Cpu6502::Load(uint16_t address,const uint8_t* data,size_t size)
{
    if(size>65536u-address) size=65536u-address;
    memcpy(m_Memory+address,data,size);
}

uint8_t* Cpu6502::Memory() { return m_Memory; }
const uint8_t* Cpu6502::Memory() const { return m_Memory; }

uint8_t Cpu6502::Fetch()
{
    return m_Memory[m_PC++];
}

void Cpu6502::Push(uint8_t value)
{
    m_Memory[0x0100u+m_SP]=value;
    --m_SP;
}

uint8_t Cpu6502::Pop()
{
    ++m_SP;
    return m_Memory[0x0100u+m_SP];
}

void Cpu6502::SetZN(uint8_t value)
{
    uint8_t zero;
    uint8_t negative;
    asm volatile
    (
        "testb %[value], %[value]\n\t"
        "setz %[zero]\n\t"
        "sets %[negative]\n\t"
        : [zero] "=&q" (zero), [negative] "=&q" (negative)
        : [value] "q" (value)
        : "cc"
    );
    m_P=(uint8_t)((m_P&~(Zero|Negative))|(zero<<1)|(negative<<7));
}

void Cpu6502::SetFlag(uint8_t flag,bool value)
{
    if(value) m_P|=flag;
    else m_P&=(uint8_t)~flag;
}

bool Cpu6502::GetFlag(uint8_t flag) const
{
    return (m_P&flag)!=0;
}

void Cpu6502::Branch(bool condition)
{
    if(!condition) return;
    ++m_Cycles;
    uint16_t target=(uint16_t)(m_PC+(int16_t)m_Relative);
    if((m_PC&0xFF00)!=(target&0xFF00)) ++m_Cycles;
    m_PC=target;
}

void Cpu6502::Clock()
{
    if(!m_Cycles)
    {
        if(m_NmiPending)
        {
            m_NmiPending = false;
            ExecuteNMI();
        }
        else
        {
            m_InstructionPC = m_PC;
            m_Opcode = Fetch();
            m_Dispatch[m_Opcode](this);
        }
    }

    --m_Cycles;
}

void Cpu6502::Run(uint32_t cycles, void* context, CycleHandler cycleHandler)
{
    while(cycles)
    {
        if(!m_Cycles)
        {
            if(m_NmiPending)
            {
                m_NmiPending = false;
                ExecuteNMI();
            }
            else
            {
                m_InstructionPC = m_PC;
                m_Opcode = Fetch();
                m_Dispatch[m_Opcode](this);
            }
        }

        --m_Cycles;
        --cycles;

        if(cycleHandler)
            cycleHandler(context);
    }
}

template<Cpu6502::Op operation, Cpu6502::Mode mode, uint8_t cycles, uint8_t flags>
void Cpu6502::ExecuteSpecialized(Cpu6502* cpu)
{
    uint8_t& m_A = cpu->m_A;
    uint8_t& m_X = cpu->m_X;
    uint8_t& m_Y = cpu->m_Y;
    uint8_t& m_SP = cpu->m_SP;
    uint8_t& m_P = cpu->m_P;
    uint8_t& m_Cycles = cpu->m_Cycles;
    uint16_t& m_PC = cpu->m_PC;
    uint16_t& m_Address = cpu->m_Address;
    uint16_t& m_Relative = cpu->m_Relative;
    uint8_t* const m_Memory = cpu->m_Memory;

    uint8_t value = 0;
    uint8_t carry = 0;
    uint8_t low = 0;
    uint8_t high = 0;
    uint8_t pointer = 0;
    uint16_t base = 0;
    uint16_t result = 0;
    bool pageCrossed = false;

    m_Address = 0;

    if(mode == AbsoluteX)
    {
        low = cpu->Fetch();
        high = cpu->Fetch();
        base = (uint16_t)(low | (high << 8));
        result = (uint16_t)(base + m_X);
        m_Address = result;
        if(flags & PagePenalty)
            pageCrossed = (base & 0xFF00) != (result & 0xFF00);
    }
    else if(mode == AbsoluteY)
    {
        low = cpu->Fetch();
        high = cpu->Fetch();
        base = (uint16_t)(low | (high << 8));
        result = (uint16_t)(base + m_Y);
        m_Address = result;
        if(flags & PagePenalty)
            pageCrossed = (base & 0xFF00) != (result & 0xFF00);
    }
    else
    {
        switch(mode)
        {
            case Immediate:
                m_Address = m_PC++;
                break;

            case ZeroPage:
                m_Address = cpu->Fetch();
                break;

            case ZeroPageX:
                m_Address = (uint8_t)(cpu->Fetch() + m_X);
                break;

            case ZeroPageY:
                m_Address = (uint8_t)(cpu->Fetch() + m_Y);
                break;

            case Relative:
                value = cpu->Fetch();
                m_Relative = (uint16_t)(value < 0x80 ? value : (0xFF00 | value));
                break;

            case Absolute:
                low = cpu->Fetch();
                high = cpu->Fetch();
                m_Address = (uint16_t)(low | (high << 8));
                break;

            case Indirect:
                low = cpu->Fetch();
                high = cpu->Fetch();
                base = (uint16_t)(low | (high << 8));
                low = m_Memory[base];
                high = m_Memory[(base & 0xFF00) | ((base + 1) & 0x00FF)];
                m_Address = (uint16_t)(low | (high << 8));
                break;

            case IndirectX:
                pointer = (uint8_t)(cpu->Fetch() + m_X);
                low = m_Memory[pointer];
                high = m_Memory[(uint8_t)(pointer + 1)];
                m_Address = (uint16_t)(low | (high << 8));
                break;

            case IndirectY:
                pointer = cpu->Fetch();
                low = m_Memory[pointer];
                high = m_Memory[(uint8_t)(pointer + 1)];
                base = (uint16_t)(low | (high << 8));
                result = (uint16_t)(base + m_Y);
                m_Address = result;
                if(flags & PagePenalty)
                    pageCrossed = (base & 0xFF00) != (result & 0xFF00);
                break;

            default:
                break;
        }
    }

    m_Cycles = cycles;

    switch(operation)
    {
        case ADC:
            value = cpu->ReadData(m_Address);
            result = Add6502(m_A, value, cpu->GetFlag(Carry) ? 1 : 0);
            cpu->SetFlag(Carry, (result & 0x100) != 0);
            cpu->SetFlag(Overflow, (~(m_A ^ value) & (m_A ^ (uint8_t)result) & 0x80) != 0);
            m_A = (uint8_t)result;
            cpu->SetZN(m_A);
            break;

        case AND:
            value = cpu->ReadData(m_Address);
            LOGIC6502(and);
            break;

        case ASL:
        {
            value = mode == Accumulator ? m_A : cpu->ReadData(m_Address);
            uint8_t result8 = (uint8_t)(value << 1);
            m_P = (uint8_t)((m_P & ~(Carry | Zero | Negative)) |
                ((value & 0x80) ? Carry : 0) |
                (result8 == 0 ? Zero : 0) |
                (result8 & Negative));
            if(mode == Accumulator)
                m_A = result8;
            else
                cpu->WriteData(m_Address, result8);
            break;
        }

        case BCC: BRANCH6502(!cpu->GetFlag(Carry)); break;
        case BCS: BRANCH6502(cpu->GetFlag(Carry)); break;
        case BEQ: BRANCH6502(cpu->GetFlag(Zero)); break;
        case BMI: BRANCH6502(cpu->GetFlag(Negative)); break;
        case BNE: BRANCH6502(!cpu->GetFlag(Zero)); break;
        case BPL: BRANCH6502(!cpu->GetFlag(Negative)); break;
        case BVC: BRANCH6502(!cpu->GetFlag(Overflow)); break;
        case BVS: BRANCH6502(cpu->GetFlag(Overflow)); break;

        case BIT:
            value = cpu->ReadData(m_Address);
            m_P = (uint8_t)((m_P & ~(Zero | Overflow | Negative)) |
                ((m_A & value) == 0 ? Zero : 0) |
                (value & (Overflow | Negative)));
            break;

        case BRK:
            ++m_PC;
            cpu->Push((uint8_t)(m_PC >> 8));
            cpu->Push((uint8_t)m_PC);
            cpu->Push((uint8_t)(m_P | Break | Unused));
            cpu->SetFlag(InterruptDisable, true);
            m_PC = (uint16_t)(m_Memory[0xFFFE] | (m_Memory[0xFFFF] << 8));
            break;

        case CLC: cpu->SetFlag(Carry, false); break;
        case CLD: cpu->SetFlag(Decimal, false); break;
        case CLI: cpu->SetFlag(InterruptDisable, false); break;
        case CLV: cpu->SetFlag(Overflow, false); break;

        case CMP:
            value = cpu->ReadData(m_Address);
            COMPARE6502(m_A);
            break;

        case CPX:
            value = cpu->ReadData(m_Address);
            COMPARE6502(m_X);
            break;

        case CPY:
            value = cpu->ReadData(m_Address);
            COMPARE6502(m_Y);
            break;

        case DEC:
            value = (uint8_t)(cpu->ReadData(m_Address) - 1);
            cpu->WriteData(m_Address, value);
            cpu->SetZN(value);
            break;

        case DEX:
        {
            uint8_t result8 = (uint8_t)(m_X - 1);
            m_X = result8;
            m_P = (uint8_t)((m_P & ~(Zero | Negative)) |
                (result8 == 0 ? Zero : 0) |
                (result8 & Negative));
            break;
        }

        case DEY:
        {
            uint8_t result8 = (uint8_t)(m_Y - 1);
            m_Y = result8;
            m_P = (uint8_t)((m_P & ~(Zero | Negative)) |
                (result8 == 0 ? Zero : 0) |
                (result8 & Negative));
            break;
        }

        case EOR:
            value = cpu->ReadData(m_Address);
            LOGIC6502(xor);
            break;

        case INC:
            value = (uint8_t)(cpu->ReadData(m_Address) + 1);
            cpu->WriteData(m_Address, value);
            cpu->SetZN(value);
            break;

        case INX:
        {
            uint8_t result8 = (uint8_t)(m_X + 1);
            m_X = result8;
            m_P = (uint8_t)((m_P & ~(Zero | Negative)) |
                (result8 == 0 ? Zero : 0) |
                (result8 & Negative));
            break;
        }

        case INY:
        {
            uint8_t result8 = (uint8_t)(m_Y + 1);
            m_Y = result8;
            m_P = (uint8_t)((m_P & ~(Zero | Negative)) |
                (result8 == 0 ? Zero : 0) |
                (result8 & Negative));
            break;
        }

        case JMP:
            m_PC = m_Address;
            break;

        case JSR:
            --m_PC;
            cpu->Push((uint8_t)(m_PC >> 8));
            cpu->Push((uint8_t)m_PC);
            m_PC = m_Address;
            break;

        case LDA: m_A = cpu->ReadData(m_Address); cpu->SetZN(m_A); break;
        case LDX: m_X = cpu->ReadData(m_Address); cpu->SetZN(m_X); break;
        case LDY: m_Y = cpu->ReadData(m_Address); cpu->SetZN(m_Y); break;

        case LSR:
        {
            value = mode == Accumulator ? m_A : cpu->ReadData(m_Address);
            uint8_t result8 = (uint8_t)(value >> 1);
            m_P = (uint8_t)((m_P & ~(Carry | Zero | Negative)) |
                ((value & 1) ? Carry : 0) |
                (result8 == 0 ? Zero : 0));
            if(mode == Accumulator)
                m_A = result8;
            else
                cpu->WriteData(m_Address, result8);
            break;
        }

        case NOP:
            break;

        case ORA:
            value = cpu->ReadData(m_Address);
            LOGIC6502(or);
            break;

        case PHA: cpu->Push(m_A); break;
        case PHP: cpu->Push((uint8_t)(m_P | Break | Unused)); break;
        case PLA: m_A = cpu->Pop(); cpu->SetZN(m_A); break;
        case PLP: m_P = (uint8_t)((cpu->Pop() & ~Break) | Unused); break;

        case ROL:
        {
            value = mode == Accumulator ? m_A : cpu->ReadData(m_Address);
            carry = (m_P & Carry) ? 1 : 0;
            uint8_t result8 = (uint8_t)((value << 1) | carry);
            m_P = (uint8_t)((m_P & ~(Carry | Zero | Negative)) |
                ((value & 0x80) ? Carry : 0) |
                (result8 == 0 ? Zero : 0) |
                (result8 & Negative));
            if(mode == Accumulator)
                m_A = result8;
            else
                cpu->WriteData(m_Address, result8);
            break;
        }

        case ROR:
        {
            value = mode == Accumulator ? m_A : cpu->ReadData(m_Address);
            carry = (m_P & Carry) ? 0x80 : 0;
            uint8_t result8 = (uint8_t)((value >> 1) | carry);
            m_P = (uint8_t)((m_P & ~(Carry | Zero | Negative)) |
                ((value & 1) ? Carry : 0) |
                (result8 == 0 ? Zero : 0) |
                (result8 & Negative));
            if(mode == Accumulator)
                m_A = result8;
            else
                cpu->WriteData(m_Address, result8);
            break;
        }

        case RTI:
            m_P = (uint8_t)((cpu->Pop() & ~Break) | Unused);
            m_PC = cpu->Pop();
            m_PC |= (uint16_t)(cpu->Pop() << 8);
            break;

        case RTS:
            m_PC = cpu->Pop();
            m_PC |= (uint16_t)(cpu->Pop() << 8);
            ++m_PC;
            break;

        case SBC:
            value = (uint8_t)~cpu->ReadData(m_Address);
            result = Add6502(m_A, value, cpu->GetFlag(Carry) ? 1 : 0);
            cpu->SetFlag(Carry, (result & 0x100) != 0);
            cpu->SetFlag(Overflow, ((result ^ m_A) & (result ^ value) & 0x80) != 0);
            m_A = (uint8_t)result;
            cpu->SetZN(m_A);
            break;

        case SEC: cpu->SetFlag(Carry, true); break;
        case SED: cpu->SetFlag(Decimal, true); break;
        case SEI: cpu->SetFlag(InterruptDisable, true); break;

        case STA: cpu->WriteData(m_Address, m_A); break;
        case STX: cpu->WriteData(m_Address, m_X); break;
        case STY: cpu->WriteData(m_Address, m_Y); break;

        case TAX: m_X = m_A; cpu->SetZN(m_X); break;
        case TAY: m_Y = m_A; cpu->SetZN(m_Y); break;
        case TSX: m_X = m_SP; cpu->SetZN(m_X); break;
        case TXA: m_A = m_X; cpu->SetZN(m_A); break;
        case TXS: m_SP = m_X; break;
        case TYA: m_A = m_Y; cpu->SetZN(m_A); break;
    }

    if((flags & PagePenalty) && pageCrossed)
        ++m_Cycles;
}

void Cpu6502::IRQ()
{
    if(m_P&InterruptDisable) return;

    m_Memory[0x0100u+m_SP]=(uint8_t)(m_PC>>8);
    --m_SP;
    m_Memory[0x0100u+m_SP]=(uint8_t)m_PC;
    --m_SP;
    m_Memory[0x0100u+m_SP]=(uint8_t)((m_P&~Break)|Unused);
    --m_SP;

    m_P|=InterruptDisable;
    m_PC=(uint16_t)(m_Memory[0xFFFE]|(m_Memory[0xFFFF]<<8));
    m_Cycles=7;
}

void Cpu6502::NMI()
{
    m_NmiPending = true;
}

void Cpu6502::ExecuteNMI()
{
    m_Memory[0x0100u+m_SP]=(uint8_t)(m_PC>>8);
    --m_SP;
    m_Memory[0x0100u+m_SP]=(uint8_t)m_PC;
    --m_SP;
    m_Memory[0x0100u+m_SP]=(uint8_t)((m_P&~Break)|Unused);
    --m_SP;

    m_P|=InterruptDisable;
    m_PC=(uint16_t)(m_Memory[0xFFFA]|(m_Memory[0xFFFB]<<8));
    m_Cycles=7;
}

bool Cpu6502::IsComplete() const { return m_Cycles==0; }
bool Cpu6502::IsRunning() const { return true; }
uint8_t Cpu6502::GetCyclesRemaining() const { return m_Cycles; }
uint8_t Cpu6502::A() const { return m_A; }
uint8_t Cpu6502::X() const { return m_X; }
uint8_t Cpu6502::Y() const { return m_Y; }
uint8_t Cpu6502::SP() const { return m_SP; }
uint16_t Cpu6502::PC() const { return m_PC; }
uint8_t Cpu6502::Status() const { return m_P; }

void Cpu6502::SetIoHandlers(void* context,IoReadHandler readHandler,IoWriteHandler writeHandler)
{
    m_IoContext=context;
    m_IoReadHandler=readHandler;
    m_IoWriteHandler=writeHandler;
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
       (address >= 0x6000 && address <= 0x7FFF))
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

void Cpu6502::Write(uint16_t address,uint8_t value)
{
    WriteData(address,value);
}

#undef SET
#undef READ
#undef PAGE
#undef BRANCH6502
#undef LOGIC6502
#undef COMPARE6502

}
