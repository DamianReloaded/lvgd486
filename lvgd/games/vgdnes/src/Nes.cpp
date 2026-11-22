#include "Nes.hpp"
#include "NesVideo.hpp"
#include "NesVideoSmb.hpp"

#include <string.h>

namespace vgdnes
{

static const unsigned int CpuCyclesPerFrame = 29780;

Nes::Nes()
    : m_ControllerStrobe(false),
      m_Initialized(false),
      m_Loaded(false),
      m_FrameCounter(0),
      m_RenderInterval(1)
{
    memset(m_ControllerButtons, 0, sizeof(m_ControllerButtons));
    memset(m_ControllerShift, 0, sizeof(m_ControllerShift));
}

Nes::~Nes()
{
    Shutdown();
}

Result Nes::Initialize()
{
    if(m_Initialized)
        return ResultOK;

    m_Cpu.ClearMemory(0);
    m_Cpu.SetIoHandlers(this, CpuReadHandler, CpuWriteHandler);

    memset(m_ControllerButtons, 0, sizeof(m_ControllerButtons));
    memset(m_ControllerShift, 0, sizeof(m_ControllerShift));

    m_ControllerStrobe = false;
    m_FrameCounter = 0;
    m_Initialized = true;

    return ResultOK;
}

void Nes::Shutdown()
{
    if(!m_Initialized)
        return;

    UnloadRom();
    m_pVideo.Reset();
    m_Cpu.SetIoHandlers(NULL, NULL, NULL);

    m_Initialized = false;
}

Result Nes::LoadRom(const char* filePath)
{
    if(!m_Initialized)
        return ResultNotInitialized;

    if(!filePath || !filePath[0])
        return ResultInvalidArgument;

    UnloadRom();

    Result result = m_Cartridge.Load(filePath);

    if(result != ResultOK)
        return result;

    if(!m_Cartridge.IsMapperSupported())
    {
        m_Cartridge.Unload();
        return ResultUnsupportedMapper;
    }

    if(!MapCartridge())
    {
        m_Cartridge.Unload();
        return ResultInvalidRom;
    }

    if(m_Cartridge.GetGameType() == GameSuperMarioBros)
    {
        vgd::UniquePtr<NesVideoSmb> video;
        video.MakeNewInstance(&m_Cpu);
        m_pVideo = std::move(video);
    }
    else
    {
        vgd::UniquePtr<NesVideo> video;
        video.MakeNewInstance();
        m_pVideo = std::move(video);
    }

    m_pVideo->SetCartridge(&m_Cartridge);
    m_pVideo->Reset();

    m_Loaded = true;
    Reset();

    return ResultOK;
}

void Nes::UnloadRom()
{
    m_Loaded = false;

    if(m_pVideo.IsValid())
        m_pVideo->SetCartridge(NULL);

    m_pVideo.Reset();
    m_Cartridge.Unload();
}

bool Nes::MapCartridge()
{
    if(!m_Cartridge.IsLoaded())
        return false;

    Byte* memory = m_Cpu.Memory();

    for(unsigned int address = 0x6000; address <= 0xFFFF; ++address)
    {
        Byte value = 0;

        if(m_Cartridge.CpuRead((Word)address, value))
        {
            memory[address] = value;
        }
        else if(address < 0x8000)
        {
            memory[address] = 0;
        }
    }

    return true;
}

void Nes::Reset()
{
    if(!m_Loaded || !m_pVideo.IsValid())
        return;

    m_pVideo->Reset();
    m_Cpu.Reset();

    memset(m_ControllerShift, 0, sizeof(m_ControllerShift));

    m_ControllerStrobe = false;
    m_FrameCounter = 0;
}

void Nes::SetVideoSurface(const VideoSurface& surface)
{
    if(m_pVideo.IsValid())
        m_pVideo->SetVideoSurface(surface);
}

void Nes::SetControllerButtons(Byte controller, Byte buttons)
{
    if(controller >= 2)
        return;

    m_ControllerButtons[controller] = buttons;

    if(m_ControllerStrobe)
        m_ControllerShift[controller] = buttons;
}

void Nes::SetRenderInterval(unsigned int interval)
{
    m_RenderInterval = interval ? interval : 1;
}

Byte Nes::ReadController(int controller)
{
    if(controller < 0 || controller >= 2)
        return 0x40;

    Byte result;

    if(m_ControllerStrobe)
    {
        result = (Byte)(m_ControllerButtons[controller] & 1);
    }
    else
    {
        result = (Byte)(m_ControllerShift[controller] & 1);

        m_ControllerShift[controller] =
            (Byte)((m_ControllerShift[controller] >> 1) | 0x80);
    }

    return (Byte)(0x40 | result);
}

bool Nes::CpuReadHandler(void* context, uint16_t address, uint8_t& value)
{
    Nes* nes = static_cast<Nes*>(context);
    return nes->ReadIo(address, value);
}

bool Nes::CpuWriteHandler(void* context, uint16_t address, uint8_t value)
{
    Nes* nes = static_cast<Nes*>(context);
    return nes->WriteIo(address, value);
}

bool Nes::ReadIo(Word address, Byte& value)
{
    if(address >= 0x2000 && address <= 0x3FFF)
    {
        if(!m_pVideo.IsValid())
            return false;

        value = m_pVideo->ReadRegister(address);
        return true;
    }

    switch(address)
    {
        case 0x4016:
            value = ReadController(0);
            return true;

        case 0x4017:
            value = ReadController(1);
            return true;
    }

    return false;
}

bool Nes::WriteIo(Word address, Byte value)
{
    if(address >= 0x2000 && address <= 0x3FFF)
    {
        if(!m_pVideo.IsValid())
            return false;

        m_pVideo->WriteRegister(address, value);
        return true;
    }

    switch(address)
    {
        case 0x4014:
            if(!m_pVideo.IsValid())
                return false;

            m_pVideo->Dma(m_Cpu.Memory() + ((Word)value << 8));
            return true;

        case 0x4016:
        {
            bool strobe = (value & 1) != 0;

            if(strobe || m_ControllerStrobe)
            {
                m_ControllerShift[0] = m_ControllerButtons[0];
                m_ControllerShift[1] = m_ControllerButtons[1];
            }

            m_ControllerStrobe = strobe;
            return true;
        }
    }

    if(address >= 0x6000 && address <= 0x7FFF)
    {
        m_Cartridge.CpuWrite(address, value);
        return true;
    }

    return false;
}

Result Nes::RunFrame()
{
    if(!m_Initialized)
        return ResultNotInitialized;

    if(!m_Loaded || !m_pVideo.IsValid())
        return ResultInvalidRom;

    m_pVideo->BeginFrame();

    if(m_pVideo->GetControl() & 0x80)
    {
        if(m_Cartridge.GetGameType() == GameSuperMarioBros)
            m_pVideo->SetSpriteZeroHit(true);

        m_Cpu.NMI();
    }

    m_Cpu.Run(CpuCyclesPerFrame);

    m_pVideo->Update();

    if(m_Cartridge.GetGameType() != GameSuperMarioBros ||
       (m_FrameCounter % m_RenderInterval) == 0)
    {
        m_pVideo->Render();
    }

    ++m_FrameCounter;

    return ResultOK;
}

Cpu6502& Nes::GetCpu()
{
    return m_Cpu;
}

const Cartridge& Nes::GetCartridge() const
{
    return m_Cartridge;
}

INesVideo* Nes::GetVideo()
{
    return m_pVideo.Get();
}

bool Nes::IsLoaded() const
{
    return m_Loaded;
}

void Nes::BeforeCpuClock()
{
}

void Nes::AfterCpuClock()
{
}

}
