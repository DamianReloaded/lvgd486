#pragma once

#include "IDisplay.hpp"
#include "../Util/Vm86Bios.hpp"

#include <cstdint>
#include <cstddef>
#include <termios.h>

namespace vgd
{
    class DisplayVesa12 final : public IDisplay
    {
    public:
        DisplayVesa12();
        ~DisplayVesa12();

        DisplayVesa12(const DisplayVesa12&) = delete;
        DisplayVesa12& operator=(const DisplayVesa12&) = delete;

        bool Initialize() override;
        void Shutdown() override;
        bool Present() override;
        bool SetFrameRate(unsigned int framesPerSecond);

        int GetWidth() const override;
        int GetHeight() const override;
        void Clear(uint8_t color) override;
        void PutPixel(int x, int y, uint8_t color) override;
        void DrawRectangle(int x, int y, int width, int height, uint8_t color) override;
        void DrawText(const BMPFont& font, const char* text, int x, int y, uint8_t color) override;
        uint8_t* GetBackBuffer() override;
        int GetBackBufferPitch() const override;
        bool SetPalette(const uint8_t* palette) override;

    private:
        static const int SCREEN_WIDTH = 640;
        static const int SCREEN_HEIGHT = 480;
        static const unsigned int VBE_MODE = 0x0101;
        static const unsigned int MAX_FONT_CHARS = 512;
        static const unsigned int FONT_BYTES_PER_CHAR = 32;
        static const unsigned int DEFAULT_FRAME_RATE = 60;
        static const unsigned int MAX_FRAME_RATE = 1000;

        struct ConsoleFont
        {
            unsigned int Width;
            unsigned int Height;
            unsigned int CharCount;
            uint8_t Data[MAX_FONT_CHARS * FONT_BYTES_PER_CHAR];
        };

        struct VbeModeInfo
        {
            unsigned int Attributes;
            unsigned int Pitch;
            unsigned int Width;
            unsigned int Height;
            unsigned int WindowAttributes;
            unsigned int WindowGranularity;
            unsigned int WindowSize;
            unsigned int WindowSegment;
        };

        int m_ConsoleFd;
        int m_MemoryFd;
        uint8_t* m_Framebuffer;
        uint8_t* m_BackBuffer;
        void* m_WindowMapping;
        size_t m_WindowMappingSize;
        unsigned int m_WindowOffset;
        unsigned int m_CurrentBank;
        unsigned int m_OriginalVideoMode;
        unsigned int m_Width;
        unsigned int m_Height;
        unsigned int m_Pitch;
        unsigned int m_WindowGranularity;
        unsigned int m_WindowSize;
        unsigned int m_WindowSegment;

        bool m_TerminalStateSaved;
        bool m_ConsoleModeSaved;
        bool m_FontSaved;
        bool m_GraphicsModeEnabled;
        bool m_VideoModeSet;
        bool m_Initialized;

        int m_OriginalConsoleMode;
        struct termios m_OriginalTerminal;
        struct ConsoleFont m_OriginalFont;
        Vm86Bios m_Bios;

        unsigned int m_FrameRate;
        uint64_t m_FramePeriodUs;
        uint64_t m_NextFrameDeadlineUs;
        uint64_t m_LastFrameTimeUs;

        static uint64_t GetTimeMicroseconds();
        void LimitFrameRate();
        bool SaveConsoleFont();
        void RestoreConsoleFont();
        bool GetVbeModeInfo();
        bool SetVbeMode(unsigned int mode);
        bool SetBank(unsigned int bank);
        bool MapVideoWindow();
        bool CopyFramebuffer();
        void WaitForVerticalRetrace();
        bool CallVbe(uint16_t ax, uint16_t bx, uint16_t cx, uint16_t dx,
                     uint16_t es, uint16_t di);
    };
}
