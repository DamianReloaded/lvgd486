#pragma once

#include "Types.hpp"

namespace vgdnes
{

enum ControllerButton
{
    ButtonA,
    ButtonB,
    ButtonSelect,
    ButtonStart,
    ButtonUp,
    ButtonDown,
    ButtonLeft,
    ButtonRight,
    ButtonCount
};

class Controller
{
public:
    Controller();

    void SetButton(ControllerButton button, bool pressed);
    void SetButtons(Byte buttons);

    void Write(Byte value);
    Byte Read();

    void Reset();

private:
    Byte m_Buttons;
    Byte m_ShiftRegister;
    bool m_Strobe;
};

}