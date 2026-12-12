#ifndef ANSI_RENDERER_HPP
#define ANSI_RENDERER_HPP

#include "AnsiScreen.hpp"
#include "Psf1Font.hpp"

#include "../../vgd/Display/DisplayVesa12.hpp"

#include <limits.h>
#include <string.h>

namespace ansi
{

class AnsiRenderer
{
public:
    AnsiRenderer(vgd::DisplayVesa12& display, const Psf1Font& font)
        : m_Display(display), m_Font(font), m_ScrollX(0), m_ScrollY(0), m_Scale(1)
    {
        memset(m_Palette, 0, sizeof(m_Palette));
    }

    bool Initialize()
    {
        BuildPalette(m_Palette);
        return m_Display.SetPalette(m_Palette);
    }

    const uint8_t* GetPalette() const
    {
        return m_Palette;
    }

    void SetScale(int scale)
    {
        m_Scale = ClampInt(scale, 1, 9);
    }

    int GetScale() const
    {
        return m_Scale;
    }

    void SetScroll(int x, int y)
    {
        m_ScrollX = x < 0 ? 0 : x;
        m_ScrollY = y < 0 ? 0 : y;
    }

    int GetMaxScrollX(const AnsiScreen& screen) const
    {
        long long total = (long long)screen.GetWidth() * m_Font.GetWidth(m_Scale);

        if (total <= m_Display.GetWidth())
            return 0;

        total -= m_Display.GetWidth();
        return total > INT_MAX ? INT_MAX : (int)total;
    }

    int GetMaxScrollY(const AnsiScreen& screen) const
    {
        long long total = (long long)screen.GetHeight() * m_Font.GetHeight(m_Scale);

        if (total <= m_Display.GetHeight())
            return 0;

        total -= m_Display.GetHeight();
        return total > INT_MAX ? INT_MAX : (int)total;
    }

    int GetPageScrollY() const
    {
        return m_Display.GetHeight() * 3 / 4;
    }

    void Render(const AnsiScreen& screen)
    {
        uint8_t* buffer = m_Display.GetBackBuffer();
        const int pitch = m_Display.GetBackBufferPitch();
        const int width = m_Display.GetWidth();
        const int height = m_Display.GetHeight();

        const int glyphWidth = m_Font.GetWidth(m_Scale);
        const int glyphHeight = m_Font.GetHeight(m_Scale);

        memset(buffer, 0, (size_t)pitch * height);

        for (int py = 0; py < height; ++py)
        {
            const size_t sourceY = (size_t)py + m_ScrollY;
            const size_t cellY = sourceY / glyphHeight;
            const int glyphY = (int)(sourceY % glyphHeight);

            if (cellY >= (size_t)screen.GetHeight())
                continue;

            uint8_t* row = buffer + (size_t)py * pitch;

            for (int px = 0; px < width; ++px)
            {
                const size_t sourceX = (size_t)px + m_ScrollX;
                const size_t cellX = sourceX / glyphWidth;
                const int glyphX = (int)(sourceX % glyphWidth);

                if (cellX >= (size_t)screen.GetWidth())
                    continue;

                const AnsiCell& cell = screen.GetCell((int)cellX, (int)cellY);

                int foreground = cell.Foreground;
                int background = cell.Background;

                if (cell.Attributes & AttrInverse)
                {
                    const int temporary = foreground;
                    foreground = background;
                    background = temporary;
                }

                if (cell.Attributes & AttrBold)
                    foreground |= 8;

                const uint8_t* glyph = m_Font.GetGlyph(cell.Character, m_Scale);
                int coverage = glyph[glyphY * glyphWidth + glyphX];

                if ((cell.Attributes & AttrUnderline) && glyphY == glyphHeight - 1)
                    coverage = 255;

                row[px] = coverage >= 128
                    ? (uint8_t)(15 * 16 + foreground)
                    : (uint8_t)(15 * 16 + background);
            }
        }
    }

private:
    vgd::DisplayVesa12& m_Display;
    const Psf1Font& m_Font;

    int m_ScrollX;
    int m_ScrollY;
    int m_Scale;

    uint8_t m_Palette[256 * 3];

    static void BuildPalette(uint8_t* palette)
    {
        static const uint8_t colors[16][3] =
        {
            {0, 0, 0},     {170, 0, 0},    {0, 170, 0},    {170, 85, 0},
            {0, 0, 170},   {170, 0, 170},  {0, 170, 170},  {170, 170, 170},
            {85, 85, 85},  {255, 85, 85},  {85, 255, 85}, {255, 255, 85},
            {85, 85, 255}, {255, 85, 255}, {85, 255, 255}, {255, 255, 255}
        };

        for (int brightness = 0; brightness < 16; ++brightness)
        {
            const int factor = brightness * 255 / 15;

            for (int color = 0; color < 16; ++color)
            {
                const int index = brightness * 16 + color;

                palette[index * 3 + 0] = (uint8_t)(colors[color][0] * factor / 255);
                palette[index * 3 + 1] = (uint8_t)(colors[color][1] * factor / 255);
                palette[index * 3 + 2] = (uint8_t)(colors[color][2] * factor / 255);
            }
        }
    }
};

} // namespace ansi

#endif
