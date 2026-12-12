
#ifndef ANSI_PARSER_HPP
#define ANSI_PARSER_HPP

#include "AnsiScreen.hpp"

#include <string.h>

namespace ansi
{

class AnsiParser
{
public:
    explicit AnsiParser(AnsiScreen& screen) :
        m_Screen(screen), m_State(StateNormal), m_ParamCount(1),
        m_Private(false), m_StringEscape(false)
    {
        memset(m_Params, 0, sizeof(m_Params));
    }

    void Parse(const uint8_t* data, size_t size)
    {
        if (!data) return;

        for (size_t i = 0; i < size; ++i)
        {
            uint8_t c = data[i];

            if (m_State == StateString)
            {
                if (c == 0x07)
                {
                    m_State = StateNormal;
                    m_StringEscape = false;
                }
                else if (m_StringEscape && c == '\\')
                {
                    m_State = StateNormal;
                    m_StringEscape = false;
                }
                else
                {
                    m_StringEscape = c == 0x1B;
                }
                continue;
            }

            if (m_State == StateEscape)
            {
                ProcessEscape(c);
                continue;
            }

            if (m_State == StateCsi)
            {
                ProcessCSI(c);
                continue;
            }

            if (c == 0x1B)
            {
                m_State = StateEscape;
                continue;
            }

            if (c == '\r') m_Screen.CarriageReturn();
            else if (c == '\n') m_Screen.LineFeed();
            else if (c == '\b') m_Screen.Backspace();
            else if (c == '\t') m_Screen.Tab();
            else if (c == 0x0B) m_Screen.LineFeed();
            else if (c == 0x0C) m_Screen.MoveCursor(0, 0);
            else if (c >= 0x20 && c != 0x7F) m_Screen.Put(c);
        }
    }

private:
    enum State
    {
        StateNormal,
        StateEscape,
        StateCsi,
        StateString
    };

    AnsiScreen& m_Screen;
    State m_State;
    int m_Params[16];
    int m_ParamCount;
    bool m_Private;
    bool m_StringEscape;

    int Param(int index, int defaultValue) const
    {
        if (index >= m_ParamCount || m_Params[index] == 0)
            return defaultValue;
        return m_Params[index];
    }

    void ProcessEscape(uint8_t c)
    {
        m_State = StateNormal;

        if (c == '[')
        {
            m_State = StateCsi;
            m_ParamCount = 1;
            m_Private = false;
            memset(m_Params, 0, sizeof(m_Params));
        }
        else if (c == ']' || c == 'P' || c == '^' || c == '_')
        {
            m_State = StateString;
            m_StringEscape = false;
        }
        else if (c == '7') m_Screen.SaveCursor();
        else if (c == '8') m_Screen.RestoreCursor();
        else if (c == 'D') m_Screen.LineFeed();
        else if (c == 'E')
        {
            m_Screen.CarriageReturn();
            m_Screen.LineFeed();
        }
        else if (c == 'M') m_Screen.ReverseLineFeed();
        else if (c == 'c')
        {
            m_Screen.ResetAttributes();
            m_Screen.MoveCursor(0, 0);
        }
    }

    void ProcessCSI(uint8_t c)
    {
        if ((c == '?' || c == '>' || c == '!' || c == '=') &&
            m_ParamCount == 1 && m_Params[0] == 0)
        {
            m_Private = true;
            return;
        }

        if (c >= '0' && c <= '9')
        {
            int& value = m_Params[m_ParamCount - 1];
            int digit = c - '0';
            if (value <= (INT_MAX - digit) / 10)
                value = value * 10 + digit;
            return;
        }

        if (c == ';' || c == ':')
        {
            if (m_ParamCount < 16) ++m_ParamCount;
            return;
        }

        if (c >= 0x20 && c <= 0x2F) return;

        if (c >= 0x40 && c <= 0x7E)
        {
            ExecuteCSI(c);
            m_State = StateNormal;
        }
        else if (c < 0x20)
        {
            if (c == 0x1B) m_State = StateEscape;
        }
        else
        {
            m_State = StateNormal;
        }
    }

    void ExecuteCSI(uint8_t command)
    {
        if (m_Private) return;

        int a = Param(0, 1);

        switch (command)
        {
            case 'A': m_Screen.MoveRelative(0, -a); break;
            case 'B': m_Screen.MoveRelative(0, a); break;
            case 'C': m_Screen.MoveRelative(a, 0); break;
            case 'D': m_Screen.MoveRelative(-a, 0); break;

            case 'E':
                m_Screen.MoveRelative(0, a);
                m_Screen.CarriageReturn();
                break;

            case 'F':
                m_Screen.MoveRelative(0, -a);
                m_Screen.CarriageReturn();
                break;

            case 'G':
            case '`':
                m_Screen.MoveCursor(Param(0, 1) - 1,
                                    m_Screen.GetCursorY());
                break;

            case 'd':
                m_Screen.MoveCursor(m_Screen.GetCursorX(),
                                    Param(0, 1) - 1);
                break;

            case 'H':
            case 'f':
                m_Screen.MoveCursor(Param(1, 1) - 1,
                                    Param(0, 1) - 1);
                break;

            case 'J': m_Screen.EraseDisplay(m_Params[0]); break;
            case 'K': m_Screen.EraseLine(m_Params[0]); break;
            case 'X': m_Screen.EraseCharacters(a); break;
            case 'S': m_Screen.ScrollUp(a); break;
            case 'T': m_Screen.ScrollDown(a); break;
            case '@': m_Screen.InsertCharacters(a); break;
            case 'P': m_Screen.DeleteCharacters(a); break;
            case 'L': m_Screen.InsertLines(a); break;
            case 'M': m_Screen.DeleteLines(a); break;

            case 'r':
                if (m_ParamCount == 1) m_Screen.ResetScrollRegion();
                else
                    m_Screen.SetScrollRegion(
                        Param(0, 1) - 1,
                        Param(1, m_Screen.GetHeight()) - 1);
                break;

            case 's': m_Screen.SaveCursor(); break;
            case 'u': m_Screen.RestoreCursor(); break;
            case 'm': ExecuteSGR(); break;
            case 'h':
            case 'l':
                break;
        }
    }

    void ExecuteSGR()
    {
        for (int i = 0; i < m_ParamCount; ++i)
        {
            int value = m_Params[i];

            if (value == 0) m_Screen.ResetAttributes();
            else if (value == 1) m_Screen.SetAttribute(AttrBold, true);
            else if (value == 4) m_Screen.SetAttribute(AttrUnderline, true);
            else if (value == 5) m_Screen.SetAttribute(AttrBlink, true);
            else if (value == 7) m_Screen.SetAttribute(AttrInverse, true);
            else if (value == 22) m_Screen.SetAttribute(AttrBold, false);
            else if (value == 24) m_Screen.SetAttribute(AttrUnderline, false);
            else if (value == 25) m_Screen.SetAttribute(AttrBlink, false);
            else if (value == 27) m_Screen.SetAttribute(AttrInverse, false);
            else if (value >= 30 && value <= 37)
                m_Screen.SetForeground(value - 30);
            else if (value >= 40 && value <= 47)
                m_Screen.SetBackground(value - 40);
            else if (value >= 90 && value <= 97)
                m_Screen.SetForeground(value - 90 + 8);
            else if (value >= 100 && value <= 107)
                m_Screen.SetBackground(value - 100 + 8);
            else if (value == 39) m_Screen.SetForeground(7);
            else if (value == 49) m_Screen.SetBackground(0);
        }
    }
};

}

#endif
