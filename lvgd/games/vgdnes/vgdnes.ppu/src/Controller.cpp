#include "Controller.hpp"

namespace vgdnes
{

Controller::Controller()
    : m_Buttons(0),
      m_ShiftRegister(0),
      m_Strobe(false)
{
}

void Controller::SetButton(ControllerButton button, bool pressed)
{
    if (button >= ButtonCount)
        return;

    Byte mask = (Byte)(1 << button);

    if (pressed)
        m_Buttons |= mask;
    else
        m_Buttons &= (Byte)~mask;
}

void Controller::SetButtons(Byte buttons)
{
    m_Buttons = buttons;
}

void Controller::Write(Byte value)
{
    bool strobe = (value & 1) != 0;

    if (m_Strobe || strobe)
        m_ShiftRegister = m_Buttons;

    m_Strobe = strobe;
}

Byte Controller::Read()
{
    Byte value;

    if (m_Strobe)
    {
        value = m_Buttons & 1;
    }
    else
    {
        value = m_ShiftRegister & 1;
        m_ShiftRegister = (Byte)((m_ShiftRegister >> 1) | 0x80);
    }

    return value;
}

void Controller::Reset()
{
    m_Buttons = 0;
    m_ShiftRegister = 0;
    m_Strobe = false;
}

}