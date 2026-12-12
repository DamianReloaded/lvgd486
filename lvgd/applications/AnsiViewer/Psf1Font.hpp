
#ifndef PSF1_FONT_HPP
#define PSF1_FONT_HPP

#include "AnsiTypes.hpp"

#include <stdio.h>

namespace ansi
{

class Psf1Font
{
public:
    struct FontLevel
    {
        int Width;
        int Height;
        vgd::Vector<uint8_t> Glyphs;

        FontLevel() : Width(0), Height(0) {}
    };

    Psf1Font() : m_Height(0), m_GlyphCount(0) {}

    bool Load(const char* filename)
    {
        FILE* file = fopen(filename, "rb");

        if (!file) return false;

        uint8_t header[4];

        if (fread(header, 1, sizeof(header), file) != sizeof(header) ||
            header[0] != 0x36 || header[1] != 0x04)
        {
            fclose(file);
            return false;
        }

        m_GlyphCount = (header[2] & 1) ? 512 : 256;
        m_Height = header[3];

        if (m_Height <= 0)
        {
            fclose(file);
            return false;
        }

        size_t sourceSize = (size_t)m_GlyphCount * m_Height;
        vgd::Vector<uint8_t> source;

        if (sourceSize > INT_MAX || !source.Resize((int)sourceSize))
        {
            fclose(file);
            return false;
        }

        if (fread(source.Data(), 1, sourceSize, file) != sourceSize)
        {
            fclose(file);
            return false;
        }

        fclose(file);

        for (int scale = 1; scale <= 9; ++scale)
        {
            FontLevel level;
            level.Width = 8 / scale;
            level.Height = m_Height / scale;

            if (level.Width < 1) level.Width = 1;
            if (level.Height < 1) level.Height = 1;

            size_t pixelsPerGlyph = (size_t)level.Width * level.Height;
            size_t glyphSize = (size_t)m_GlyphCount * pixelsPerGlyph;

            if (glyphSize > INT_MAX || !level.Glyphs.Resize((int)glyphSize))
                return false;

            uint8_t* destination = level.Glyphs.Data();

            for (int glyph = 0; glyph < m_GlyphCount; ++glyph)
            {
                const uint8_t* sourceGlyph =
                    source.Data() + (size_t)glyph * m_Height;
                uint8_t* destinationGlyph =
                    destination + (size_t)glyph * pixelsPerGlyph;

                for (int y = 0; y < level.Height; ++y)
                {
                    int sourceY0 = y * m_Height / level.Height;
                    int sourceY1 = (y + 1) * m_Height / level.Height;

                    if (sourceY1 <= sourceY0) sourceY1 = sourceY0 + 1;
                    if (sourceY1 > m_Height) sourceY1 = m_Height;

                    for (int x = 0; x < level.Width; ++x)
                    {
                        int sourceX0 = x * 8 / level.Width;
                        int sourceX1 = (x + 1) * 8 / level.Width;

                        if (sourceX1 <= sourceX0) sourceX1 = sourceX0 + 1;
                        if (sourceX1 > 8) sourceX1 = 8;

                        int setPixels = 0;
                        int totalPixels = 0;

                        for (int sy = sourceY0; sy < sourceY1; ++sy)
                        {
                            uint8_t sourceRow = sourceGlyph[sy];

                            for (int sx = sourceX0; sx < sourceX1; ++sx)
                            {
                                if (sourceRow & (0x80 >> sx)) ++setPixels;
                                ++totalPixels;
                            }
                        }

                        uint8_t coverage = totalPixels > 0
                            ? (uint8_t)((setPixels * 255 + totalPixels / 2) /
                                        totalPixels)
                            : 0;

                        destinationGlyph[y * level.Width + x] = coverage;
                    }
                }
            }

            if (!m_Levels.PushBack(static_cast<FontLevel&&>(level)))
                return false;
        }

        return true;
    }

    int GetWidth(int scale) const
    {
        return m_Levels[ClampInt(scale, 1, 9) - 1].Width;
    }

    int GetHeight(int scale) const
    {
        return m_Levels[ClampInt(scale, 1, 9) - 1].Height;
    }

    const uint8_t* GetGlyph(uint8_t character, int scale) const
    {
        const FontLevel& level = m_Levels[ClampInt(scale, 1, 9) - 1];
        size_t glyphSize = (size_t)level.Width * level.Height;
        return level.Glyphs.Data() + (size_t)character * glyphSize;
    }

private:
    int m_Height;
    int m_GlyphCount;
    vgd::Vector<FontLevel> m_Levels;
};

}

#endif
