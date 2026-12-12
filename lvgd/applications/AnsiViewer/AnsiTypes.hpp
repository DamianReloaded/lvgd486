
#ifndef ANSI_TYPES_HPP
#define ANSI_TYPES_HPP

#include "../../vgd/Util/Vector.hpp"

#include <stdint.h>
#include <stddef.h>
#include <limits.h>

namespace ansi
{

inline int ClampInt(int value, int minimum, int maximum)
{
    if (value < minimum) return minimum;
    if (value > maximum) return maximum;
    return value;
}

inline uint16_t ReadLE16(const uint8_t* p)
{
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

struct AnsiCell
{
    uint8_t Character;
    uint8_t Foreground;
    uint8_t Background;
    uint8_t Attributes;
    uint8_t Written;
};

enum
{
    AttrBold = 1,
    AttrBlink = 2,
    AttrUnderline = 4,
    AttrInverse = 8
};

struct SauceInfo
{
    int Width;
    int Height;
    int DataSize;
    uint8_t Flags;

    SauceInfo() : Width(0), Height(0), DataSize(0), Flags(0) {}
};

}

#endif
