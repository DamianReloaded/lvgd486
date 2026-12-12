#ifndef ANSI_POST_PROCESSOR_HPP
#define ANSI_POST_PROCESSOR_HPP

#include "AnsiTypes.hpp"

#include "../../vgd/Util/Vector.hpp"

#include <stdint.h>
#include <string.h>

namespace ansi
{

class AnsiPostProcessor
{
public:
    AnsiPostProcessor()
        : m_Width(0), m_Height(0), m_Pitch(0), m_Initialized(false)
    {
        memset(m_Palette, 0, sizeof(m_Palette));
        memset(m_Luminance, 0, sizeof(m_Luminance));
        memset(m_ColorLookup, 0, sizeof(m_ColorLookup));
    }

    bool Initialize(const uint8_t* palette, int width, int height, int pitch)
    {
        Shutdown();

        if (!palette || width <= 0 || height <= 0 || pitch < width)
            return false;

        if ((size_t)pitch > (size_t)-1 / (size_t)height)
            return false;

        m_Width = width;
        m_Height = height;
        m_Pitch = pitch;

        memcpy(m_Palette, palette, sizeof(m_Palette));

        for (int i = 0; i < 256; ++i)
        {
            const int r = m_Palette[i * 3 + 0];
            const int g = m_Palette[i * 3 + 1];
            const int b = m_Palette[i * 3 + 2];

            m_Luminance[i] = (uint8_t)((r * 77 + g * 150 + b * 29) >> 8);
        }

        if (!m_Scratch.Resize((size_t)pitch * (size_t)height))
        {
            Shutdown();
            return false;
        }

        BuildColorLookup();
        m_Initialized = true;
        return true;
    }

    void Shutdown()
    {
        m_Scratch.Resize(0);
        m_Width = 0;
        m_Height = 0;
        m_Pitch = 0;
        m_Initialized = false;
    }

    bool IsInitialized() const
    {
        return m_Initialized;
    }

    void Process(uint8_t* pixels)
    {
        if (!m_Initialized || !pixels)
            return;

        uint8_t* output = m_Scratch.Data();
        const size_t bufferSize = (size_t)m_Pitch * (size_t)m_Height;

        memcpy(output, pixels, bufferSize);

        for (int y = 1; y < m_Height - 1; ++y)
        {
            const uint8_t* rowAbove = pixels + (size_t)(y - 1) * m_Pitch;
            const uint8_t* row = pixels + (size_t)y * m_Pitch;
            const uint8_t* rowBelow = pixels + (size_t)(y + 1) * m_Pitch;
            uint8_t* outputRow = output + (size_t)y * m_Pitch;

            for (int x = 1; x < m_Width - 1; ++x)
            {
                const int center = row[x];
                const int west = row[x - 1];
                const int east = row[x + 1];
                const int north = rowAbove[x];
                const int south = rowBelow[x];

                const int lumaCenter = m_Luminance[center];
                const int lumaWest = m_Luminance[west];
                const int lumaEast = m_Luminance[east];
                const int lumaNorth = m_Luminance[north];
                const int lumaSouth = m_Luminance[south];

                const int minLuma = Min5(lumaCenter, lumaWest, lumaEast, lumaNorth, lumaSouth);
                const int maxLuma = Max5(lumaCenter, lumaWest, lumaEast, lumaNorth, lumaSouth);
                const int contrast = maxLuma - minLuma;

                if (contrast < 28)
                    continue;

                const int gradientX = Abs(lumaWest - lumaEast);
                const int gradientY = Abs(lumaNorth - lumaSouth);

                if (gradientX == gradientY)
                    continue;

                int r1;
                int g1;
                int b1;
                int r2;
                int g2;
                int b2;

                if (gradientX > gradientY)
                {
                    GetRgb(west, r1, g1, b1);
                    GetRgb(east, r2, g2, b2);
                }
                else
                {
                    GetRgb(north, r1, g1, b1);
                    GetRgb(south, r2, g2, b2);
                }

                int centerR;
                int centerG;
                int centerB;
                GetRgb(center, centerR, centerG, centerB);

                const int averageR = (r1 + r2) >> 1;
                const int averageG = (g1 + g2) >> 1;
                const int averageB = (b1 + b2) >> 1;

                // Blend 25% toward the average across the detected edge.
                const int resultR = (centerR * 3 + averageR) >> 2;
                const int resultG = (centerG * 3 + averageG) >> 2;
                const int resultB = (centerB * 3 + averageB) >> 2;

                outputRow[x] = FindClosestColor(resultR, resultG, resultB);
            }
        }

        memcpy(pixels, output, bufferSize);
    }

private:
    static int Abs(int value)
    {
        return value < 0 ? -value : value;
    }

    static int Min5(int a, int b, int c, int d, int e)
    {
        int result = a;
        if (b < result) result = b;
        if (c < result) result = c;
        if (d < result) result = d;
        if (e < result) result = e;
        return result;
    }

    static int Max5(int a, int b, int c, int d, int e)
    {
        int result = a;
        if (b > result) result = b;
        if (c > result) result = c;
        if (d > result) result = d;
        if (e > result) result = e;
        return result;
    }

    void GetRgb(int index, int& r, int& g, int& b) const
    {
        r = m_Palette[index * 3 + 0];
        g = m_Palette[index * 3 + 1];
        b = m_Palette[index * 3 + 2];
    }

    void BuildColorLookup()
    {
        for (int r = 0; r < 32; ++r)
        {
            for (int g = 0; g < 32; ++g)
            {
                for (int b = 0; b < 32; ++b)
                {
                    const int red = (r * 255 + 15) / 31;
                    const int green = (g * 255 + 15) / 31;
                    const int blue = (b * 255 + 15) / 31;

                    int bestIndex = 0;
                    int bestDistance = 0x7FFFFFFF;

                    for (int i = 0; i < 256; ++i)
                    {
                        const int dr = red - m_Palette[i * 3 + 0];
                        const int dg = green - m_Palette[i * 3 + 1];
                        const int db = blue - m_Palette[i * 3 + 2];
                        const int distance = dr * dr + dg * dg + db * db;

                        if (distance < bestDistance)
                        {
                            bestDistance = distance;
                            bestIndex = i;
                        }
                    }

                    m_ColorLookup[(r << 10) | (g << 5) | b] = (uint8_t)bestIndex;
                }
            }
        }
    }

    uint8_t FindClosestColor(int r, int g, int b) const
    {
        const int ri = (r * 31 + 127) / 255;
        const int gi = (g * 31 + 127) / 255;
        const int bi = (b * 31 + 127) / 255;

        return m_ColorLookup[(ri << 10) | (gi << 5) | bi];
    }

    uint8_t m_Palette[256 * 3];
    uint8_t m_Luminance[256];
    uint8_t m_ColorLookup[32 * 32 * 32];

    vgd::Vector<uint8_t> m_Scratch;

    int m_Width;
    int m_Height;
    int m_Pitch;
    bool m_Initialized;
};

}

#endif