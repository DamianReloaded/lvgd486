
#include "Nes.hpp"

#include <stdio.h>
#include "../vgd/Util/Clock.hpp"

namespace vgdnes
{

const char* GetNesErrorMessage(NesErrorCode error)
{
    switch (error)
    {
        case NesErrorNone:
            return "No error";

        case NesErrorNotInitialized:
            return "NES emulator is not initialized";

        case NesErrorInvalidFilePath:
            return "Invalid ROM file path";

        case NesErrorCartridgeLoad:
            return "Cartridge loading failed";

        case NesErrorUnsupportedMapper:
            return "Unsupported mapper";

        case NesErrorNoRomLoaded:
            return "No ROM is loaded";

        case NesErrorEmulation:
            return "Emulation failed";

        default:
            return "Unknown NES error";
    }
}

Nes::Nes()
    : m_pFrameBuffer(NULL),
      m_IsInitialized(false),
      m_ProfileFrameCount(0),
      m_ProfileFrameMicroseconds(0)
{
}

Nes::~Nes()
{
    Shutdown();
}

Result Nes::Initialize(const Configuration& configuration, int audioSampleRate)
{
    if (m_IsInitialized)
        Shutdown();

    m_Configuration = configuration;

    m_Bus.Connect(
        &m_Cpu,
        &m_Ppu,
        &m_Apu,
        &m_Cartridge,
        &m_Controller1,
        &m_Controller2
    );

    m_Cpu.ConnectBus(&m_Bus);
    m_Ppu.ConnectCartridge(&m_Cartridge);

    m_Ppu.Initialize(configuration.Region);

    if (configuration.EnableAudio)
        m_Apu.Initialize(configuration.Region, audioSampleRate);

    m_IsInitialized = true;
    Reset();

    return ResultOK;
}

void Nes::Shutdown()
{
    if (!m_IsInitialized)
        return;

    PrintProfile();

    UnloadRom();

    m_Apu.Shutdown();
    m_Apu.SetListener(NULL);

    m_NesSynthesizer.Shutdown();
    m_Ppu.Shutdown();

    m_pFrameBuffer = NULL;
    m_IsInitialized = false;
}

vgd::Expected<void, NesError> Nes::LoadRom(const char* filePath)
{
    if (!m_IsInitialized)
    {
        return vgd::Expected<void, NesError>::Failure(
            NesError(NesErrorNotInitialized)
        );
    }

    if (!filePath || !filePath[0])
    {
        return vgd::Expected<void, NesError>::Failure(
            NesError(NesErrorInvalidFilePath)
        );
    }

    Result result = m_Cartridge.Load(filePath);

    if (result != ResultOK)
    {
        return vgd::Expected<void, NesError>::Failure(
            NesError(NesErrorCartridgeLoad, result)
        );
    }

    if (!m_Cartridge.IsMapperSupported())
    {
        m_Cartridge.Unload();

        return vgd::Expected<void, NesError>::Failure(
            NesError(NesErrorUnsupportedMapper)
        );
    }

    m_Ppu.ConnectCartridge(&m_Cartridge);
    Reset();

    return vgd::Expected<void, NesError>();
}

void Nes::UnloadRom()
{
    m_Cartridge.Unload();
    m_Ppu.ConnectCartridge(NULL);
}

void Nes::Reset()
{
    if (!m_IsInitialized)
        return;

    m_Bus.Reset();
    m_Ppu.Reset();

    if (m_Configuration.EnableAudio)
        m_Apu.Reset();

    m_Controller1.Reset();
    m_Controller2.Reset();

    m_Cpu.Reset();

    m_Bus.ResetProfile();
    m_ProfileFrameCount = 0;
    m_ProfileFrameMicroseconds = 0;
}

vgd::Expected<void, NesError> Nes::RunFrame()
{
    if (!m_IsInitialized)
    {
        return vgd::Expected<void, NesError>::Failure(
            NesError(NesErrorNotInitialized)
        );
    }

    if (!m_Cartridge.IsLoaded())
    {
        return vgd::Expected<void, NesError>::Failure(
            NesError(NesErrorNoRomLoaded)
        );
    }

    if (m_pFrameBuffer == NULL || m_pFrameBuffer->Pixels == NULL)
    {
        return vgd::Expected<void, NesError>::Failure(
            NesError(NesErrorEmulation)
        );
    }

    const uint64_t startTime = vgd::Clock::GetTimeNanoseconds();

    m_Ppu.ClearFrameComplete();
    m_Ppu.ResetRenderedPixelCount();

    while (!m_Ppu.IsFrameComplete())
    {
        m_Bus.Clock();
    }

    m_ProfileFrameMicroseconds +=
        (vgd::Clock::GetTimeNanoseconds() - startTime) / 1000;

    ++m_ProfileFrameCount;

    return vgd::Expected<void, NesError>();
}

void Nes::PrintProfile() const
{
    const Bus::Profile& profile = m_Bus.GetProfile();

    if (profile.SampleCount == 0 || m_ProfileFrameCount == 0)
    {
        printf("\nNo profiling samples collected.\n");
        return;
    }

    const unsigned long long total =
        profile.PpuMicroseconds +
        profile.ApuMicroseconds +
        profile.CpuMicroseconds +
        profile.DmaMicroseconds;

    printf("\n========== NES PROFILER ==========\n");
    printf("Frames:       %lu\n", (unsigned long)m_ProfileFrameCount);
    printf("Bus clocks:   %lu\n", (unsigned long)m_Bus.GetSystemClock());
    printf("Samples:      %lu\n", (unsigned long)profile.SampleCount);
    printf("Frame avg:    %lu us\n",
        (unsigned long)(m_ProfileFrameMicroseconds / m_ProfileFrameCount));

    if (total != 0)
    {
        printf("----------------------------------\n");

        printf("PPU:          %lu us  %lu%%\n",
            (unsigned long)profile.PpuMicroseconds,
            (unsigned long)(profile.PpuMicroseconds * 100 / total));

        printf("APU:          %lu us  %lu%%\n",
            (unsigned long)profile.ApuMicroseconds,
            (unsigned long)(profile.ApuMicroseconds * 100 / total));

        printf("CPU:          %lu us  %lu%%\n",
            (unsigned long)profile.CpuMicroseconds,
            (unsigned long)(profile.CpuMicroseconds * 100 / total));

        printf("DMA:          %lu us  %lu%%\n",
            (unsigned long)profile.DmaMicroseconds,
            (unsigned long)(profile.DmaMicroseconds * 100 / total));
    }

    printf("==================================\n");
    fflush(stdout);
}

void Nes::SetFrameBuffer(FrameBuffer* frameBuffer)
{
    m_pFrameBuffer = frameBuffer;
    m_Ppu.SetFrameBuffer(frameBuffer);
}

void Nes::SetControllerButton(int controller, ControllerButton button, bool pressed)
{
    if (controller == 0)
        m_Controller1.SetButton(button, pressed);
    else if (controller == 1)
        m_Controller2.SetButton(button, pressed);
}

void Nes::SetControllerButtons(int controller, Byte buttons)
{
    if (controller == 0)
        m_Controller1.SetButtons(buttons);
    else if (controller == 1)
        m_Controller2.SetButtons(buttons);
}

bool Nes::IsInitialized() const
{
    return m_IsInitialized;
}

bool Nes::IsRomLoaded() const
{
    return m_Cartridge.IsLoaded();
}

bool Nes::IsFrameComplete() const
{
    return m_Ppu.IsFrameComplete();
}

Cartridge* Nes::GetCartridge()
{
    return &m_Cartridge;
}

Cpu6502* Nes::GetCpu()
{
    return &m_Cpu;
}

Ppu* Nes::GetPpu()
{
    return &m_Ppu;
}

Apu* Nes::GetApu()
{
    return &m_Apu;
}

Bus* Nes::GetBus()
{
    return &m_Bus;
}

bool Nes::InitializeAudio(vgd::AudioMixer& mixer, int sampleRate)
{
    if (!m_IsInitialized || !m_Configuration.EnableAudio)
        return false;

    m_Apu.SetListener(NULL);
    m_NesSynthesizer.Shutdown();

    if (!m_NesSynthesizer.Initialize(mixer, m_Configuration.Region, sampleRate))
        return false;

    m_Apu.SetListener(&m_NesSynthesizer);
    return true;
}

}
