#ifndef OPENTYRIAN_ENDIAN_H
#define OPENTYRIAN_ENDIAN_H

#include <stdint.h>

#define SDL_LIL_ENDIAN 1234
#define SDL_BIG_ENDIAN 4321

#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    #define SDL_BYTEORDER SDL_BIG_ENDIAN
#else
    #define SDL_BYTEORDER SDL_LIL_ENDIAN
#endif

static inline uint16_t SDL_Swap16(uint16_t value)
{
    return (uint16_t)((value << 8) | (value >> 8));
}

static inline uint32_t SDL_Swap32(uint32_t value)
{
    return ((value & 0x000000FFU) << 24) |
           ((value & 0x0000FF00U) << 8) |
           ((value & 0x00FF0000U) >> 8) |
           ((value & 0xFF000000U) >> 24);
}

#if SDL_BYTEORDER == SDL_LIL_ENDIAN
    #define SDL_SwapLE16(value) ((uint16_t)(value))
    #define SDL_SwapLE32(value) ((uint32_t)(value))
    #define SDL_SwapBE16(value) SDL_Swap16(value)
    #define SDL_SwapBE32(value) SDL_Swap32(value)
#else
    #define SDL_SwapLE16(value) SDL_Swap16(value)
    #define SDL_SwapLE32(value) SDL_Swap32(value)
    #define SDL_SwapBE16(value) ((uint16_t)(value))
    #define SDL_SwapBE32(value) ((uint32_t)(value))
#endif

#endif