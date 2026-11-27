#pragma once

#include <stdint.h>
#include <stddef.h>

namespace vgdnes
{

typedef uint8_t Byte;
typedef uint16_t Word;

enum Result
{
    ResultOK,
    ResultInvalidArgument,
    ResultInvalidRom,
    ResultUnsupportedMapper,
    ResultOutOfMemory,
    ResultNotInitialized,
    ResultError
};

enum GameType
{
    GameGeneric,
    GameSuperMarioBros
};

struct GameSpecific
{
    struct SuperMarioBrosState
    {
        Byte ScrollX;
        Byte ScrollY;
        Byte Control;
        bool HasScroll;

        SuperMarioBrosState()
            : ScrollX(0), ScrollY(0), Control(0), HasScroll(false)
        {
        }
    };

    GameType Type;
    SuperMarioBrosState Smb;

    GameSpecific() : Type(GameGeneric) {}

    void Reset()
    {
        Smb = SuperMarioBrosState();
    }
};

}