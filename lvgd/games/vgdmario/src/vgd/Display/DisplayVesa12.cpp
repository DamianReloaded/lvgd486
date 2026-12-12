#define _LARGEFILE64_SOURCE

#include "DisplayVesa12.hpp"
#include "../Font/BmpFont.hpp"

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <time.h>
#include <sys/time.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/io.h>
#include <linux/kd.h>

namespace vgd
{
    namespace
    {
        inline void OutByte(uint16_t port, uint8_t value)
        {
            __asm__ __volatile__("outb %0, %1" : : "a"(value), "Nd"(port));
        }

        inline uint8_t InByte(uint16_t port)
        {
            uint8_t value;
            __asm__ __volatile__("inb %1, %0" : "=a"(value) : "Nd"(port));
            return value;
        }

        unsigned int Read16(const uint8_t* p)
        {
            return (unsigned int)p[0] | ((unsigned int)p[1] << 8);
        }
    }

    DisplayVesa12::DisplayVesa12()
        : m_ConsoleFd(-1), m_MemoryFd(-1), m_Framebuffer(0), m_BackBuffer(0),
          m_WindowMapping(MAP_FAILED), m_WindowMappingSize(0), m_WindowOffset(0),
          m_CurrentBank(0xFFFFFFFFU), m_OriginalVideoMode(3),
          m_Width(SCREEN_WIDTH), m_Height(SCREEN_HEIGHT), m_Pitch(0),
          m_WindowGranularity(0), m_WindowSize(0), m_WindowSegment(0),
          m_TerminalStateSaved(false), m_ConsoleModeSaved(false), m_FontSaved(false),
          m_GraphicsModeEnabled(false), m_VideoModeSet(false), m_Initialized(false),
          m_OriginalConsoleMode(KD_TEXT), m_FrameRate(DEFAULT_FRAME_RATE),
          m_FramePeriodUs((1000000ULL + DEFAULT_FRAME_RATE / 2) / DEFAULT_FRAME_RATE),
          m_NextFrameDeadlineUs(0), m_LastFrameTimeUs(0)
    {
        memset(&m_OriginalTerminal, 0, sizeof(m_OriginalTerminal));
        memset(&m_OriginalFont, 0, sizeof(m_OriginalFont));
    }

    DisplayVesa12::~DisplayVesa12()
    {
        Shutdown();
    }

    uint64_t DisplayVesa12::GetTimeMicroseconds()
    {
        struct timeval tv;
        if (gettimeofday(&tv, 0) != 0) return 0;
        return (uint64_t)tv.tv_sec * 1000000ULL + (uint64_t)tv.tv_usec;
    }

    bool DisplayVesa12::SetFrameRate(unsigned int framesPerSecond)
    {
        if (framesPerSecond > MAX_FRAME_RATE) return false;
        m_FrameRate = framesPerSecond;
        m_FramePeriodUs = framesPerSecond ?
            (1000000ULL + framesPerSecond / 2) / framesPerSecond : 0;
        if (framesPerSecond && !m_FramePeriodUs) m_FramePeriodUs = 1;
        m_NextFrameDeadlineUs = 0;
        m_LastFrameTimeUs = 0;
        return true;
    }

    void DisplayVesa12::LimitFrameRate()
    {
        if (!m_FrameRate || !m_FramePeriodUs) return;
        uint64_t now = GetTimeMicroseconds();
        if (!now) return;
        if (!m_NextFrameDeadlineUs)
        {
            m_NextFrameDeadlineUs = now + m_FramePeriodUs;
            m_LastFrameTimeUs = now;
            return;
        }
        if (m_LastFrameTimeUs && now < m_LastFrameTimeUs)
        {
            m_NextFrameDeadlineUs = now + m_FramePeriodUs;
            m_LastFrameTimeUs = now;
            return;
        }
        while (now < m_NextFrameDeadlineUs)
        {
            uint64_t remaining = m_NextFrameDeadlineUs - now;
            struct timespec ts;
            ts.tv_sec = (time_t)(remaining / 1000000ULL);
            ts.tv_nsec = (long)((remaining % 1000000ULL) * 1000ULL);
            while (nanosleep(&ts, &ts) < 0 && errno == EINTR) { }
            uint64_t updated = GetTimeMicroseconds();
            if (!updated) break;
            if (updated < now)
            {
                now = updated;
                m_NextFrameDeadlineUs = now + m_FramePeriodUs;
                m_LastFrameTimeUs = now;
                return;
            }
            now = updated;
        }
        m_LastFrameTimeUs = now;
        if (now >= m_NextFrameDeadlineUs)
            m_NextFrameDeadlineUs += ((now - m_NextFrameDeadlineUs) / m_FramePeriodUs + 1) * m_FramePeriodUs;
        else
            m_NextFrameDeadlineUs += m_FramePeriodUs;
    }

    bool DisplayVesa12::SaveConsoleFont()
    {
        struct console_font_op op;
        memset(&op, 0, sizeof(op));
        op.op = KD_FONT_OP_GET;
        op.width = 32;
        op.height = 32;
        op.charcount = MAX_FONT_CHARS;
        op.data = m_OriginalFont.Data;
        if (ioctl(m_ConsoleFd, KDFONTOP, &op) < 0)
        {
            perror("KDFONTOP GET");
            return false;
        }
        if (!op.charcount || op.charcount > MAX_FONT_CHARS || !op.width || !op.height)
            return false;
        m_OriginalFont.Width = op.width;
        m_OriginalFont.Height = op.height;
        m_OriginalFont.CharCount = op.charcount;
        m_FontSaved = true;
        return true;
    }

    void DisplayVesa12::RestoreConsoleFont()
    {
        if (!m_FontSaved || m_ConsoleFd < 0) return;
        struct console_font_op op;
        memset(&op, 0, sizeof(op));
        op.op = KD_FONT_OP_SET;
        op.width = m_OriginalFont.Width;
        op.height = m_OriginalFont.Height;
        op.charcount = m_OriginalFont.CharCount;
        op.data = m_OriginalFont.Data;
        if (ioctl(m_ConsoleFd, KDFONTOP, &op) < 0) perror("KDFONTOP SET");
        m_FontSaved = false;
    }

    bool DisplayVesa12::CallVbe(uint16_t ax, uint16_t bx, uint16_t cx,
                                uint16_t dx, uint16_t es, uint16_t di)
    {
        struct vm86_regs regs;
        if (!m_Bios.Call(ax, bx, cx, dx, es, di, &regs)) return false;
        return ((unsigned int)regs.eax & 0xFFFF) == 0x004F;
    }

    bool DisplayVesa12::GetVbeModeInfo()
    {
        uint8_t* info = m_Bios.LowMemory(0x9000);
        if (!info) return false;
        memset(info, 0, 256);
        if (!CallVbe(0x4F01, 0, VBE_MODE, 0, 0x0900, 0)) return false;

        unsigned int attributes = Read16(info);
        unsigned int windowAttributes = info[2];
        unsigned int granularity = Read16(info + 4) * 1024;
        unsigned int windowSize = Read16(info + 6) * 1024;
        unsigned int windowSegment = Read16(info + 8);
        unsigned int pitch = Read16(info + 16);
        unsigned int width = Read16(info + 18);
        unsigned int height = Read16(info + 20);

        if (!(attributes & 0x01) || !(attributes & 0x10)) return false;
        if (info[25] != 8 || info[27] != 4) return false;
        if (width != SCREEN_WIDTH || height != SCREEN_HEIGHT || pitch < SCREEN_WIDTH) return false;
        if (!(windowAttributes & 0x01) || !(windowAttributes & 0x04)) return false;
        if (!granularity || !windowSize || granularity > windowSize) return false;
        if (!windowSegment) return false;

        m_Width = width;
        m_Height = height;
        m_Pitch = pitch;
        m_WindowGranularity = granularity;
        m_WindowSize = windowSize;
        m_WindowSegment = windowSegment;
        return true;
    }

    bool DisplayVesa12::SetVbeMode(unsigned int mode)
    {
        return CallVbe(0x4F02, (uint16_t)mode, 0, 0, 0, 0);
    }

    bool DisplayVesa12::SetBank(unsigned int bank)
    {
        if (bank > 0xFFFF) return false;
        if (!CallVbe(0x4F05, 0, 0, (uint16_t)bank, 0, 0)) return false;
        m_CurrentBank = bank;
        return true;
    }

    bool DisplayVesa12::MapVideoWindow()
    {
        unsigned int address = m_WindowSegment << 4;
        long pageSize = sysconf(_SC_PAGESIZE);
        if (pageSize <= 0) return false;
        unsigned int mask = (unsigned int)pageSize - 1;
        unsigned int alignedAddress = address & ~mask;
        m_WindowOffset = address - alignedAddress;
        m_WindowMappingSize = (m_WindowSize + m_WindowOffset + mask) & ~mask;
        if (address < 0xA0000 || address + m_WindowSize > 0xC0000) return false;
        m_WindowMapping = mmap64(0, m_WindowMappingSize, PROT_READ | PROT_WRITE,
                                 MAP_SHARED, m_MemoryFd, (off64_t)alignedAddress);
        if (m_WindowMapping == MAP_FAILED) return false;
        m_Framebuffer = (uint8_t*)m_WindowMapping + m_WindowOffset;
        return true;
    }

    bool DisplayVesa12::CopyFramebuffer()
    {
        unsigned int totalSize = m_Pitch * m_Height;
        unsigned int offset = 0;
        while (offset < totalSize)
        {
            unsigned int bank = offset / m_WindowGranularity;
            unsigned int windowOffset = offset % m_WindowGranularity;
            unsigned int available = m_WindowSize - windowOffset;
            unsigned int count = totalSize - offset;
            if (count > available) count = available;
            if (bank != m_CurrentBank && !SetBank(bank)) return false;
            memcpy(m_Framebuffer + windowOffset, m_BackBuffer + offset, count);
            offset += count;
        }
        return true;
    }

    void DisplayVesa12::WaitForVerticalRetrace()
    {
        unsigned int count = 100000;
        while ((InByte(0x3DA) & 0x08) && --count) { }
        count = 100000;
        while (!(InByte(0x3DA) & 0x08) && --count) { }
    }

    bool DisplayVesa12::Initialize()
    {
        if (m_Initialized) return true;
        m_NextFrameDeadlineUs = 0;
        m_LastFrameTimeUs = 0;
        m_ConsoleFd = open("/dev/console", O_RDWR);
        if (m_ConsoleFd < 0) { perror("open /dev/console"); return false; }
        if (ioctl(m_ConsoleFd, KDGETMODE, &m_OriginalConsoleMode) < 0)
        { perror("KDGETMODE"); return false; }
        m_ConsoleModeSaved = true;
        if (m_OriginalConsoleMode != KD_TEXT)
        {
            fprintf(stderr, "Run from a text-mode Linux virtual console.\n");
            return false;
        }
        if (tcgetattr(m_ConsoleFd, &m_OriginalTerminal) < 0)
        { perror("tcgetattr"); return false; }
        m_TerminalStateSaved = true;
        if (!SaveConsoleFont()) return false;

        struct termios rawTerminal = m_OriginalTerminal;
        rawTerminal.c_lflag &= (tcflag_t)~(ICANON | ECHO);
        rawTerminal.c_cc[VMIN] = 0;
        rawTerminal.c_cc[VTIME] = 0;
        if (tcsetattr(m_ConsoleFd, TCSANOW, &rawTerminal) < 0)
        { perror("tcsetattr raw"); return false; }

        if (!m_Bios.Initialize())
        { fprintf(stderr, "Unable to initialize VM86 BIOS access.\n"); return false; }
        m_MemoryFd = m_Bios.GetMemoryFd();

        struct vm86_regs regs;
        if (!m_Bios.Call(0x0F00, 0, 0, 0, 0, 0, &regs))
        { fprintf(stderr, "Unable to query current BIOS video mode.\n"); return false; }
        m_OriginalVideoMode = (unsigned int)regs.eax & 0xFF;

        if (!GetVbeModeInfo())
        { fprintf(stderr, "VBE mode 101h is not a writable banked 640x480x256 mode.\n"); return false; }

        if (ioctl(m_ConsoleFd, KDSETMODE, KD_GRAPHICS) < 0)
        { perror("KDSETMODE KD_GRAPHICS"); return false; }
        m_GraphicsModeEnabled = true;

        if (!SetVbeMode(VBE_MODE))
        { fprintf(stderr, "Unable to set VBE mode 101h.\n"); return false; }
        m_VideoModeSet = true;

        if (!MapVideoWindow())
        { perror("mmap VBE window"); return false; }

        m_BackBuffer = new uint8_t[m_Pitch * m_Height];
        if (!m_BackBuffer)
        { fprintf(stderr, "Unable to allocate backbuffer.\n"); return false; }
        memset(m_BackBuffer, 0, m_Pitch * m_Height);
        m_CurrentBank = 0xFFFFFFFFU;
        m_Initialized = true;
        return true;
    }

    void DisplayVesa12::Shutdown()
    {
        if (m_VideoModeSet && m_Bios.IsInitialized())
        {
            // Restore through the legacy INT 10h mode-set function.
            // VBE function 4F02h is not used for the original text mode.
            m_Bios.Call((uint16_t)m_OriginalVideoMode, 0, 0, 0, 0, 0, 0);
            m_VideoModeSet = false;
        }
        if (m_WindowMapping != MAP_FAILED)
        {
            munmap(m_WindowMapping, m_WindowMappingSize);
            m_WindowMapping = MAP_FAILED;
            m_Framebuffer = 0;
        }
        if (m_GraphicsModeEnabled && m_ConsoleFd >= 0)
        {
            if (ioctl(m_ConsoleFd, KDSETMODE, m_OriginalConsoleMode) < 0)
                perror("KDSETMODE restore");
            m_GraphicsModeEnabled = false;
        }
        RestoreConsoleFont();
        if (m_ConsoleFd >= 0 && m_TerminalStateSaved)
        {
            if (tcsetattr(m_ConsoleFd, TCSANOW, &m_OriginalTerminal) < 0)
                perror("tcsetattr restore");
            m_TerminalStateSaved = false;
        }
        delete[] m_BackBuffer;
        m_BackBuffer = 0;
        m_Bios.Shutdown();
        m_MemoryFd = -1;
        if (m_ConsoleFd >= 0) { close(m_ConsoleFd); m_ConsoleFd = -1; }
        m_ConsoleModeSaved = false;
        m_Initialized = false;
        m_CurrentBank = 0xFFFFFFFFU;
        m_NextFrameDeadlineUs = 0;
        m_LastFrameTimeUs = 0;
    }

    bool DisplayVesa12::Present()
    {
        if (!m_Initialized || !m_BackBuffer || !m_Framebuffer) return false;
        WaitForVerticalRetrace();
        if (!CopyFramebuffer()) return false;
        // Enable this if a separate software frame limiter is desired.
        // LimitFrameRate();
        return true;
    }

    int DisplayVesa12::GetWidth() const { return (int)m_Width; }
    int DisplayVesa12::GetHeight() const { return (int)m_Height; }
    uint8_t* DisplayVesa12::GetBackBuffer() { return m_BackBuffer; }
    int DisplayVesa12::GetBackBufferPitch() const { return (int)m_Pitch; }

    void DisplayVesa12::Clear(uint8_t color)
    {
        if (m_BackBuffer) memset(m_BackBuffer, color, m_Pitch * m_Height);
    }

    void DisplayVesa12::PutPixel(int x, int y, uint8_t color)
    {
        if (m_BackBuffer && x >= 0 && x < (int)m_Width && y >= 0 && y < (int)m_Height)
            m_BackBuffer[y * m_Pitch + x] = color;
    }

    void DisplayVesa12::DrawRectangle(int x, int y, int width, int height, uint8_t color)
    {
        if (!m_BackBuffer || width <= 0 || height <= 0) return;
        int left = x < 0 ? 0 : x;
        int top = y < 0 ? 0 : y;
        int right = x + width - 1;
        int bottom = y + height - 1;
        if (right >= (int)m_Width) right = (int)m_Width - 1;
        if (bottom >= (int)m_Height) bottom = (int)m_Height - 1;
        if (left > right || top > bottom) return;
        for (int px = left; px <= right; ++px)
        {
            if (y >= 0 && y < (int)m_Height) m_BackBuffer[y * m_Pitch + px] = color;
            if (bottom != y && bottom >= 0 && bottom < (int)m_Height)
                m_BackBuffer[bottom * m_Pitch + px] = color;
        }
        for (int py = top; py <= bottom; ++py)
        {
            if (x >= 0 && x < (int)m_Width) m_BackBuffer[py * m_Pitch + x] = color;
            if (right != x && right >= 0 && right < (int)m_Width)
                m_BackBuffer[py * m_Pitch + right] = color;
        }
    }

    void DisplayVesa12::DrawText(const BMPFont& font, const char* text,
                                 int x, int y, uint8_t color)
    {
        if (!text || !m_BackBuffer) return;
        struct PixelWriter
        {
            uint8_t* Buffer;
            int Pitch;
            int Width;
            int Height;
            void operator()(int px, int py, uint8_t pixelColor) const
            {
                if (px >= 0 && px < Width && py >= 0 && py < Height)
                    Buffer[py * Pitch + px] = pixelColor;
            }
        };
        PixelWriter writer = { m_BackBuffer, (int)m_Pitch, (int)m_Width, (int)m_Height };
        BMPFontDrawText(font, text, x, y, 8, 8, 1, color,
                        (int)m_Width, (int)m_Height, writer);
    }

    bool DisplayVesa12::SetPalette(const uint8_t* palette)
    {
        if (!m_Initialized || !palette || !m_Bios.IsInitialized()) return false;
        OutByte(0x3C8, 0);
        for (int i = 0; i < 256; ++i)
        {
            OutByte(0x3C9, (uint8_t)(palette[0] >> 2));
            OutByte(0x3C9, (uint8_t)(palette[1] >> 2));
            OutByte(0x3C9, (uint8_t)(palette[2] >> 2));
            palette += 3;
        }
        return true;
    }
}
