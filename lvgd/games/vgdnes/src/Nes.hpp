
#pragma once

#include "Types.hpp"
#include "Cartridge.hpp"
#include "INesVideo.hpp"
#include "Cpu6502.hpp"
#include "../vgd/Util/UniquePtr.hpp"

namespace vgdnes
{

class Nes
{
public:
    Nes();
    ~Nes();

    Result Initialize();
    void Shutdown();

    Result LoadRom(const char* filePath);
    void UnloadRom();

    void Reset();
    Result RunFrame();

    void SetVideoSurface(const VideoSurface& surface);
    void SetControllerButtons(Byte controller, Byte buttons);
    void SetRenderInterval(unsigned int interval);

    Cpu6502& GetCpu();
    const Cartridge& GetCartridge() const;
    INesVideo* GetVideo();

    bool IsLoaded() const;

    void BeforeCpuClock();
    void AfterCpuClock();

private:
    Cpu6502 m_Cpu;
    Cartridge m_Cartridge;
    vgd::UniquePtr<INesVideo> m_pVideo;

    Byte m_ControllerButtons[2];
    Byte m_ControllerShift[2];
    bool m_ControllerStrobe;

    bool m_Initialized;
    bool m_Loaded;
    unsigned int m_FrameCounter;
    unsigned int m_RenderInterval;

    bool MapCartridge();

    static bool CpuReadHandler(void* context, uint16_t address, uint8_t& value);
    static bool CpuWriteHandler(void* context, uint16_t address, uint8_t value);

    bool ReadIo(Word address, Byte& value);
    bool WriteIo(Word address, Byte value);
    Byte ReadController(int controller);
};

}
