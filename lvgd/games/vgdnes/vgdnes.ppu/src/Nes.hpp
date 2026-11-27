
#pragma once

#include "Types.hpp"
#include "Cpu6502.hpp"
#include "Bus.hpp"
#include "Cartridge.hpp"
#include "Ppu.hpp"
#include "Apu.hpp"
#include "Controller.hpp"
#include "NesSynthesizer.hpp"
#include "../vgd/Util/Expected.hpp"

namespace vgdnes
{

enum NesErrorCode
{
    NesErrorNone,
    NesErrorNotInitialized,
    NesErrorInvalidFilePath,
    NesErrorCartridgeLoad,
    NesErrorUnsupportedMapper,
    NesErrorNoRomLoaded,
    NesErrorEmulation
};

struct NesError
{
    NesErrorCode Code;
    Result Cause;

    NesError(NesErrorCode code = NesErrorNone, Result cause = ResultOK)
        : Code(code),
          Cause(cause)
    {
    }
};

const char* GetNesErrorMessage(NesErrorCode error);

class Nes
{
public:
    Nes();
    ~Nes();

    Result Initialize(const Configuration& configuration, int audioSampleRate = 44100);
    void Shutdown();

    vgd::Expected<void, NesError> LoadRom(const char* filePath);
    void UnloadRom();

    void Reset();
    vgd::Expected<void, NesError> RunFrame();

    void SetFrameBuffer(FrameBuffer* frameBuffer);

    void SetControllerButton(int controller, ControllerButton button, bool pressed);
    void SetControllerButtons(int controller, Byte buttons);

    bool IsInitialized() const;
    bool IsRomLoaded() const;
    bool IsFrameComplete() const;

    bool InitializeAudio(vgd::AudioMixer& mixer, int sampleRate);

    Cartridge* GetCartridge();
    Cpu6502* GetCpu();
    Ppu* GetPpu();
    Apu* GetApu();
    Bus* GetBus();

private:
    Nes(const Nes&);
    Nes& operator=(const Nes&);

    void PrintProfile() const;

    Configuration m_Configuration;

    Cartridge m_Cartridge;
    Cpu6502 m_Cpu;
    Ppu m_Ppu;
    Apu m_Apu;
    Bus m_Bus;

    NesSynthesizer m_NesSynthesizer;

    Controller m_Controller1;
    Controller m_Controller2;

    FrameBuffer* m_pFrameBuffer;

    bool m_IsInitialized;

    unsigned long long m_ProfileFrameCount;
    unsigned long long m_ProfileFrameMicroseconds;
};

}
