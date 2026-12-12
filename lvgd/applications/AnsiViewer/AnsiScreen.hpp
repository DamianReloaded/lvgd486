
#ifndef ANSI_SCREEN_HPP
#define ANSI_SCREEN_HPP

#include "AnsiTypes.hpp"

namespace ansi
{

class AnsiScreen
{
public:
    AnsiScreen(int width, int height) :
        m_Width(ClampInt(width, 1, 4096)),
        m_Height(ClampInt(height, 1, 4096)),
        m_CursorX(0), m_CursorY(0), m_SavedX(0), m_SavedY(0),
        m_Foreground(7), m_Background(0), m_Attributes(0),
        m_ScrollTop(0), m_ScrollBottom(0),
        m_HasScrollRegion(false), m_WrapPending(false), m_Valid(false)
    {
        m_ScrollBottom = m_Height - 1;

        if (!m_Cells.Resize(m_Width * m_Height)) return;

        for (int i = 0; i < m_Cells.Size(); ++i)
            m_Cells[i] = BlankCell();

        m_Valid = true;
    }

    bool IsValid() const { return m_Valid; }
    int GetWidth() const { return m_Width; }
    int GetHeight() const { return m_Height; }
    int GetCursorX() const { return m_CursorX; }
    int GetCursorY() const { return m_CursorY; }

    const AnsiCell& GetCell(int x, int y) const
    {
        static const AnsiCell blank = { ' ', 7, 0, 0, 0 };

        if (x < 0 || y < 0 || x >= m_Width || y >= m_Height)
            return blank;

        return m_Cells[y * m_Width + x];
    }

    int GetRowExtent(int y)
    {
        if (y < 0 || y >= m_Height) return 0;

        for (int x = m_Width - 1; x >= 0; --x)
            if (At(x, y).Written) return x + 1;

        return 0;
    }

    void Put(uint8_t character)
    {
        if (m_WrapPending)
        {
            m_CursorX = 0;
            LineFeed();
        }

        if (!EnsureRows(m_CursorY + 1)) return;

        AnsiCell& cell = At(m_CursorX, m_CursorY);
        cell.Character = character;
        cell.Foreground = m_Foreground;
        cell.Background = m_Background;
        cell.Attributes = m_Attributes;
        cell.Written = 1;

        if (m_CursorX == m_Width - 1) m_WrapPending = true;
        else ++m_CursorX;
    }

    void CarriageReturn()
    {
        m_CursorX = 0;
        m_WrapPending = false;
    }

    void LineFeed()
    {
        m_WrapPending = false;

        if (m_HasScrollRegion && m_CursorY == m_ScrollBottom)
        {
            ScrollUp(1);
            return;
        }

        if (m_CursorY < INT_MAX - 1)
        {
            ++m_CursorY;
            EnsureRows(m_CursorY + 1);
        }
    }

    void ReverseLineFeed()
    {
        m_WrapPending = false;

        if (m_HasScrollRegion && m_CursorY == m_ScrollTop)
        {
            ScrollDown(1);
            return;
        }

        if (m_CursorY > 0) --m_CursorY;
    }

    void Backspace()
    {
        m_WrapPending = false;
        if (m_CursorX > 0) --m_CursorX;
    }

    void Tab()
    {
        m_WrapPending = false;
        int next = ((m_CursorX / 8) + 1) * 8;
        while (m_CursorX < next) Put(' ');
    }

    void MoveCursor(int x, int y)
    {
        x = ClampInt(x, 0, m_Width - 1);
        y = y < 0 ? 0 : y;

        if (y >= INT_MAX - 1 || !EnsureRows(y + 1)) return;

        m_CursorX = x;
        m_CursorY = y;
        m_WrapPending = false;
    }

    void MoveRelative(int dx, int dy)
    {
        long long x = (long long)m_CursorX + dx;
        long long y = (long long)m_CursorY + dy;

        if (x < 0) x = 0;
        if (y < 0) y = 0;
        if (x >= m_Width) x = m_Width - 1;
        if (y >= INT_MAX - 1) y = INT_MAX - 2;

        MoveCursor((int)x, (int)y);
    }

    void SetForeground(int value) { m_Foreground = value & 15; }
    void SetBackground(int value) { m_Background = value & 15; }

    void SetAttribute(int attribute, bool enabled)
    {
        if (enabled) m_Attributes |= attribute;
        else m_Attributes &= ~attribute;
    }

    void ResetAttributes()
    {
        m_Foreground = 7;
        m_Background = 0;
        m_Attributes = 0;
    }

    void SaveCursor()
    {
        m_SavedX = m_CursorX;
        m_SavedY = m_CursorY;
    }

    void RestoreCursor() { MoveCursor(m_SavedX, m_SavedY); }

    void SetScrollRegion(int top, int bottom)
    {
        if (top < 0 || bottom <= top || bottom >= INT_MAX - 1) return;
        if (!EnsureRows(bottom + 1)) return;

        m_ScrollTop = top;
        m_ScrollBottom = bottom;
        m_HasScrollRegion = true;
        MoveCursor(0, top);
    }

    void ResetScrollRegion()
    {
        m_HasScrollRegion = false;
        m_ScrollTop = 0;
        m_ScrollBottom = m_Height - 1;
        MoveCursor(0, 0);
    }

    void ScrollUp(int count)
    {
        if (count < 1) count = 1;

        int top = m_HasScrollRegion ? m_ScrollTop : 0;
        int bottom = m_HasScrollRegion ? m_ScrollBottom : m_Height - 1;

        if (bottom >= m_Height) bottom = m_Height - 1;
        if (top < 0 || top >= bottom) return;
        if (count > bottom - top + 1) count = bottom - top + 1;

        for (int n = 0; n < count; ++n)
        {
            for (int y = top; y < bottom; ++y)
                for (int x = 0; x < m_Width; ++x)
                    At(x, y) = At(x, y + 1);

            for (int x = 0; x < m_Width; ++x)
                At(x, bottom) = BlankCell();
        }
    }

    void ScrollDown(int count)
    {
        if (count < 1) count = 1;

        int top = m_HasScrollRegion ? m_ScrollTop : 0;
        int bottom = m_HasScrollRegion ? m_ScrollBottom : m_Height - 1;

        if (bottom >= m_Height) bottom = m_Height - 1;
        if (top < 0 || top >= bottom) return;
        if (count > bottom - top + 1) count = bottom - top + 1;

        for (int n = 0; n < count; ++n)
        {
            for (int y = bottom; y > top; --y)
                for (int x = 0; x < m_Width; ++x)
                    At(x, y) = At(x, y - 1);

            for (int x = 0; x < m_Width; ++x)
                At(x, top) = BlankCell();
        }
    }

    void EraseLine(int mode)
    {
        if (!EnsureRows(m_CursorY + 1)) return;

        int start = mode == 1 || mode == 2 ? 0 : m_CursorX;
        int end = mode == 0 || mode == 2 ? m_Width - 1 : m_CursorX;

        for (int x = start; x <= end; ++x)
            At(x, m_CursorY) = BlankCell();
    }

    void EraseCharacters(int count)
    {
        if (count < 1) count = 1;
        int end = m_CursorX + count;
        if (end > m_Width) end = m_Width;

        for (int x = m_CursorX; x < end; ++x)
            At(x, m_CursorY) = BlankCell();
    }

    void EraseDisplay(int mode)
    {
        if (mode == 2 || mode == 3)
        {
            for (int i = 0; i < m_Cells.Size(); ++i)
                m_Cells[i] = BlankCell();
            return;
        }

        if (mode == 0)
        {
            EraseLine(0);
            for (int y = m_CursorY + 1; y < m_Height; ++y)
                for (int x = 0; x < m_Width; ++x)
                    At(x, y) = BlankCell();
        }
        else if (mode == 1)
        {
            EraseLine(1);
            for (int y = 0; y < m_CursorY; ++y)
                for (int x = 0; x < m_Width; ++x)
                    At(x, y) = BlankCell();
        }
    }

    void InsertCharacters(int count)
    {
        if (count < 1) count = 1;
        if (count > m_Width) count = m_Width;

        for (int x = m_Width - 1; x >= m_CursorX; --x)
        {
            int source = x - count;
            At(x, m_CursorY) =
                source >= m_CursorX ? At(source, m_CursorY) : BlankCell();
        }
    }

    void DeleteCharacters(int count)
    {
        if (count < 1) count = 1;

        for (int x = m_CursorX; x < m_Width; ++x)
        {
            int source = x + count;
            At(x, m_CursorY) =
                source < m_Width ? At(source, m_CursorY) : BlankCell();
        }
    }

    void InsertLines(int count)
    {
        if (m_CursorY < 0 || m_CursorY >= m_Height) return;

        int bottom = m_HasScrollRegion ? m_ScrollBottom : m_Height - 1;
        if (m_CursorY < m_ScrollTop || m_CursorY > bottom) return;

        if (count < 1) count = 1;
        if (count > bottom - m_CursorY + 1)
            count = bottom - m_CursorY + 1;

        for (int n = 0; n < count; ++n)
        {
            for (int y = bottom; y > m_CursorY; --y)
                for (int x = 0; x < m_Width; ++x)
                    At(x, y) = At(x, y - 1);

            for (int x = 0; x < m_Width; ++x)
                At(x, m_CursorY) = BlankCell();
        }
    }

    void DeleteLines(int count)
    {
        if (m_CursorY < 0 || m_CursorY >= m_Height) return;

        int bottom = m_HasScrollRegion ? m_ScrollBottom : m_Height - 1;
        if (m_CursorY < m_ScrollTop || m_CursorY > bottom) return;

        if (count < 1) count = 1;
        if (count > bottom - m_CursorY + 1)
            count = bottom - m_CursorY + 1;

        for (int n = 0; n < count; ++n)
        {
            for (int y = m_CursorY; y < bottom; ++y)
                for (int x = 0; x < m_Width; ++x)
                    At(x, y) = At(x, y + 1);

            for (int x = 0; x < m_Width; ++x)
                At(x, bottom) = BlankCell();
        }
    }

private:
    int m_Width, m_Height, m_CursorX, m_CursorY;
    int m_SavedX, m_SavedY, m_Foreground, m_Background, m_Attributes;
    int m_ScrollTop, m_ScrollBottom;
    bool m_HasScrollRegion, m_WrapPending, m_Valid;
    vgd::Vector<AnsiCell> m_Cells;

    AnsiCell BlankCell() const
    {
        AnsiCell cell;
        cell.Character = ' ';
        cell.Foreground = m_Foreground;
        cell.Background = m_Background;
        cell.Attributes = m_Attributes;
        cell.Written = 0;
        return cell;
    }

    AnsiCell& At(int x, int y) { return m_Cells[y * m_Width + x]; }

    bool EnsureRows(int rows)
    {
        if (rows <= m_Height) return true;
        if (rows < 1 || rows > INT_MAX / m_Width) return false;

        int count = m_Width * rows;
        int oldCount = m_Cells.Size();

        if (!m_Cells.Resize(count)) return false;

        for (int i = oldCount; i < count; ++i)
            m_Cells[i] = BlankCell();

        m_Height = rows;
        if (!m_HasScrollRegion) m_ScrollBottom = m_Height - 1;
        return true;
    }
};

}

#endif
