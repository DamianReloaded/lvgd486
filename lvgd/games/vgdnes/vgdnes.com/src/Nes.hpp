
#pragma once

#include "Types.hpp"
#include "Cartridge.hpp"
#include "INesVideo.hpp"
#include "../vgd/Util/UniquePtr.hpp"
#include "Apu.hpp"
#include "NesVideo.hpp"
#include "NesVideoSmb.hpp"
#include "NesSynthesizer.hpp"
#include "../vgd/Util/Clock.hpp"
#include <string.h>

namespace vgdnes
{

template <class TCpu>
class Nes
{
    static const unsigned int CpuCyclesPerFrame = 29780;

public:
    Nes()
        : m_ControllerStrobe(false),
        m_Initialized(false),
        m_Loaded(false),
        m_FrameCounter(0),
        m_RenderInterval(1)
    {
        memset(m_ControllerButtons, 0, sizeof(m_ControllerButtons));
        memset(m_ControllerShift, 0, sizeof(m_ControllerShift));
    }

    ~Nes()
    {
        Shutdown();
    }

    Result Initialize(const Configuration& configuration, int audioSampleRate = 44100)
    {
        if(m_Initialized)
            return ResultOK;

        m_Configuration = configuration;

        m_Cpu.ClearMemory(0);
        m_Cpu.SetIoHandlers(this, CpuReadHandler, CpuWriteHandler);

        memset(m_ControllerButtons, 0, sizeof(m_ControllerButtons));
        memset(m_ControllerShift, 0, sizeof(m_ControllerShift));

        if (configuration.EnableAudio)
            m_Apu.Initialize(configuration.Region, audioSampleRate);

        m_ControllerStrobe = false;
        m_FrameCounter = 0;
        m_Initialized = true;

        return ResultOK;
    }

    void Shutdown()
    {
        if(!m_Initialized)
            return;

        UnloadRom();
        m_pVideo.Reset();
        m_Cpu.SetIoHandlers(NULL, NULL, NULL);

        m_Initialized = false;
    }

    bool InitializeAudio(vgd::AudioMixer& mixer, int sampleRate)
    {
        if (!m_Initialized || !m_Configuration.EnableAudio)
            return false;

        m_Apu.SetListener(NULL);
        m_NesSynthesizer.Shutdown();

        if (!m_NesSynthesizer.Initialize(mixer, m_Configuration.Region, sampleRate))
            return false;

        m_Apu.SetListener(&m_NesSynthesizer);
        return true;
    }

    Result LoadRom(const char* filePath)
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

    void UnloadRom()
    {
        m_Loaded = false;

        if(m_pVideo.IsValid())
            m_pVideo->SetCartridge(NULL);

        m_pVideo.Reset();
        m_Cartridge.Unload();
    }

    void Reset()
    {
        if(!m_Loaded || !m_pVideo.IsValid())
            return;

        m_pVideo->Reset();
        m_Cpu.Reset();

        memset(m_ControllerShift, 0, sizeof(m_ControllerShift));

        m_ControllerStrobe = false;
        m_FrameCounter = 0;
    }

static void CpuCycleHandler(void* context)
{
    Nes* nes = static_cast<Nes*>(context);

    if(nes->m_Configuration.EnableAudio)
        nes->m_Apu.Clock();
}

Result RunFrame()
{
    if(!m_Initialized)
        return ResultNotInitialized;

    if(!m_Loaded || !m_pVideo.IsValid())
        return ResultInvalidRom;

    m_pVideo->BeginFrame();

    if(m_Cartridge.GetGameType() == GameSuperMarioBros)
        m_pVideo->SetSpriteZeroHit(true);

    m_Cpu.Run(CpuCyclesPerFrame, this, CpuCycleHandler);

    m_pVideo->Update();

    if(m_Cartridge.GetGameType() != GameSuperMarioBros ||
       (m_FrameCounter % m_RenderInterval) == 0)
    {
        m_pVideo->Render();
    }

    ++m_FrameCounter;
    return ResultOK;
}

    void SetVideoSurface(const VideoSurface& surface)
    {
        if(m_pVideo.IsValid())
            m_pVideo->SetVideoSurface(surface);
    }

    void SetControllerButtons(Byte controller, Byte buttons)
    {
        if(controller >= 2)
            return;

        m_ControllerButtons[controller] = buttons;

        if(m_ControllerStrobe)
            m_ControllerShift[controller] = buttons;
    }

    void SetRenderInterval(unsigned int interval)
    {
        m_RenderInterval = interval ? interval : 1;
    }


    TCpu& GetCpu()
    {
        return m_Cpu;
    }

    Apu* GetApu();

    const Cartridge& GetCartridge() const
    {
        return m_Cartridge;
    }

    INesVideo* GetVideo()
    {
        return m_pVideo.Get();
    }

    bool IsLoaded() const
    {
        return m_Loaded;
    }

    private:
        TCpu m_Cpu;
        Apu m_Apu;
        Cartridge m_Cartridge;
        vgd::UniquePtr<INesVideo> m_pVideo;

        NesSynthesizer m_NesSynthesizer;

        Byte m_ControllerButtons[2];
        Byte m_ControllerShift[2];
        bool m_ControllerStrobe;
        Configuration m_Configuration;

        bool m_Initialized;
        bool m_Loaded;
        unsigned int m_FrameCounter;
        unsigned int m_RenderInterval;
        unsigned int m;

    bool MapCartridge()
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

    Byte ReadController(int controller)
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

    static bool CpuReadHandler(void* context, uint16_t address, uint8_t& value)
    {
        Nes* nes = static_cast<Nes*>(context);
        return nes->ReadIo(address, value);
    }

    static bool CpuWriteHandler(void* context, uint16_t address, uint8_t value)
    {
        Nes* nes = static_cast<Nes*>(context);
        return nes->WriteIo(address, value);
    }

    bool ReadIo(Word address, Byte& value)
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
            case 0x4015:
                value = m_Apu.ReadRegister(address);
                return true;

            case 0x4016:
                value = ReadController(0);
                return true;

            case 0x4017:
                value = ReadController(1);
                return true;
        }

        return false;
    }

    bool WriteIo(Word address, Byte value)
    {
        if(address >= 0x2000 && address <= 0x3FFF)
        {
            if(!m_pVideo.IsValid())
                return false;

            m_pVideo->WriteRegister(address, value);
            return true;
        }

        if(address >= 0x4000 && address <= 0x4013)
        {
            m_Apu.WriteRegister(address, value);
            return true;
        }

        switch(address)
        {
            case 0x4014:
                if(!m_pVideo.IsValid())
                    return false;

                m_pVideo->Dma(m_Cpu.Memory() + ((Word)value << 8));
                return true;

            case 0x4015:
            case 0x4017:
                m_Apu.WriteRegister(address, value);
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

        if(address >= 0x6000)
        {
            m_Cartridge.CpuWrite(address, value);
            return true;
        }

        return false;
    }

};

}
