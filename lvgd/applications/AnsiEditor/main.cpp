
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <termios.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <vector>
#include <string>
#include <new>
#include <signal.h>
#include <errno.h>

struct Cell
{
    unsigned char Character;
    unsigned char Foreground;
    unsigned char Background;
};

enum Key
{
    KeyNone,
    KeyUp,
    KeyDown,
    KeyLeft,
    KeyRight,
    KeyDelete,
    KeyEnter,
    KeyEscape,
    KeyCharacter
};

class AnsiEditor
{
private:
    struct termios m_OldTerminal;
    bool m_RawMode;
    bool m_Running;

    int m_Width;
    int m_Height;

    int m_TerminalWidth;
    int m_TerminalHeight;

    int m_CursorX;
    int m_CursorY;

    int m_ViewX;
    int m_ViewY;

    int m_Foreground;
    int m_Background;

    unsigned char m_Character;
    int m_KeyCharacter;

    std::vector<Cell> m_Canvas;

    static const int CanvasX = 1;
    static const int CanvasY = 3;
    static const int FooterRows = 2;
    static const int MinimumTerminalWidth = 1;
    static const int MinimumTerminalHeight = 5;

    Cell& GetCell(int x, int y)
    {
        return m_Canvas[(size_t)y * (size_t)m_Width + (size_t)x];
    }

    int ForegroundCode(int color)
    {
        return color < 8 ? 30 + color : 90 + color - 8;
    }

    int BackgroundCode(int color)
    {
        return color < 8 ? 40 + color : 100 + color - 8;
    }

    void Write(const char* text)
    {
        size_t length = strlen(text);
        const char* ptr = text;

        while (length > 0)
        {
            ssize_t result = ::write(STDOUT_FILENO, ptr, length);

            if (result <= 0)
            {
                if (result < 0 && errno == EINTR)
                    continue;

                break;
            }

            ptr += result;
            length -= (size_t)result;
        }
    }

    void WriteByte(unsigned char c)
    {
        ::write(STDOUT_FILENO, &c, 1);
    }

    void MoveTo(int x, int y)
    {
        char buffer[32];
        sprintf(buffer, "\033[%d;%dH", y, x);
        Write(buffer);
    }

    void SetColor(int fg, int bg)
    {
        char buffer[32];

        sprintf(buffer, "\033[%d;%dm",
            ForegroundCode(fg),
            BackgroundCode(bg));

        Write(buffer);
    }

    void ResetColor()
    {
        Write("\033[0m");
    }

    bool EnableRawMode()
    {
        if (m_RawMode)
            return true;

        if (tcgetattr(STDIN_FILENO, &m_OldTerminal) != 0)
            return false;

        struct termios raw = m_OldTerminal;

        raw.c_lflag &= ~(ICANON | ECHO | ISIG | IEXTEN);
        raw.c_iflag &= ~(IXON | ICRNL | INLCR | IGNCR | BRKINT | ISTRIP);
        raw.c_oflag |= OPOST;

        raw.c_cc[VMIN] = 1;
        raw.c_cc[VTIME] = 0;

        if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) != 0)
            return false;

        m_RawMode = true;
        return true;
    }

    void DisableRawMode()
    {
        if (!m_RawMode)
            return;

        tcsetattr(STDIN_FILENO, TCSAFLUSH, &m_OldTerminal);
        m_RawMode = false;
    }

    int ReadByte(int timeoutMs)
    {
        fd_set readSet;
        FD_ZERO(&readSet);
        FD_SET(STDIN_FILENO, &readSet);

        struct timeval timeout;
        timeout.tv_sec = timeoutMs / 1000;
        timeout.tv_usec = (timeoutMs % 1000) * 1000;

        int result = select(STDIN_FILENO + 1,
            &readSet, NULL, NULL, &timeout);

        if (result <= 0)
            return -1;

        unsigned char c;

        if (::read(STDIN_FILENO, &c, 1) != 1)
            return -1;

        return c;
    }

    Key ReadKey()
    {
        m_KeyCharacter = 0;

        int c = ReadByte(500);

        if (c < 0)
            return KeyNone;

        if (c == 3)
            return KeyEscape;

        if (c == 13 || c == 10)
            return KeyEnter;

        if (c == 127 || c == 8)
            return KeyDelete;

        if (c != 27)
        {
            m_KeyCharacter = c;
            return KeyCharacter;
        }

        int c2 = ReadByte(40);

        if (c2 < 0)
            return KeyEscape;

        if (c2 == 'O')
        {
            int c3 = ReadByte(40);

            if (c3 == 'A') return KeyUp;
            if (c3 == 'B') return KeyDown;
            if (c3 == 'C') return KeyRight;
            if (c3 == 'D') return KeyLeft;

            return KeyNone;
        }

        if (c2 != '[')
            return KeyEscape;

        int c3 = ReadByte(40);

        if (c3 == 'A') return KeyUp;
        if (c3 == 'B') return KeyDown;
        if (c3 == 'C') return KeyRight;
        if (c3 == 'D') return KeyLeft;

        if (c3 == '3')
        {
            int c4 = ReadByte(40);
            if (c4 == '~')
                return KeyDelete;
        }

        return KeyNone;
    }

    bool UpdateTerminalSize()
    {
        struct winsize ws;

        if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) != 0)
            return false;

        int width = ws.ws_col;
        int height = ws.ws_row;

        if (width < MinimumTerminalWidth)
            width = MinimumTerminalWidth;

        if (height < MinimumTerminalHeight)
            height = MinimumTerminalHeight;

        if (width == m_TerminalWidth &&
            height == m_TerminalHeight)
            return false;

        m_TerminalWidth = width;
        m_TerminalHeight = height;

        UpdateViewport();

        return true;
    }

    int VisibleWidth()
    {
        int width = m_TerminalWidth - CanvasX + 1;
        return width > 0 ? width : 1;
    }

    int VisibleHeight()
    {
        int height = m_TerminalHeight - CanvasY - FooterRows;
        return height > 0 ? height : 1;
    }

    void UpdateViewport()
    {
        int visibleWidth = VisibleWidth();
        int visibleHeight = VisibleHeight();

        if (m_CursorX < m_ViewX)
            m_ViewX = m_CursorX;

        if (m_CursorY < m_ViewY)
            m_ViewY = m_CursorY;

        if (m_CursorX >= m_ViewX + visibleWidth)
            m_ViewX = m_CursorX - visibleWidth + 1;

        if (m_CursorY >= m_ViewY + visibleHeight)
            m_ViewY = m_CursorY - visibleHeight + 1;

        int maxViewX = m_Width - visibleWidth;
        int maxViewY = m_Height - visibleHeight;

        if (maxViewX < 0) maxViewX = 0;
        if (maxViewY < 0) maxViewY = 0;

        if (m_ViewX > maxViewX) m_ViewX = maxViewX;
        if (m_ViewY > maxViewY) m_ViewY = maxViewY;
    }

    void DrawCell(int x, int y)
    {
        if (x < m_ViewX || y < m_ViewY)
            return;

        int screenX = CanvasX + x - m_ViewX;
        int screenY = CanvasY + y - m_ViewY;

        if (screenX > m_TerminalWidth ||
            screenY > m_TerminalHeight - FooterRows)
            return;

        if (screenX < 1 || screenY < 1)
            return;

        Cell& cell = GetCell(x, y);

        MoveTo(screenX, screenY);
        SetColor(cell.Foreground, cell.Background);

        if (x == m_CursorX && y == m_CursorY)
            Write("\033[7m");

        WriteByte(cell.Character);

        ResetColor();
    }

    void DrawCanvas()
    {
        int visibleWidth = VisibleWidth();
        int visibleHeight = VisibleHeight();

        for (int y = 0; y < visibleHeight; ++y)
        {
            for (int x = 0; x < visibleWidth; ++x)
            {
                int canvasX = m_ViewX + x;
                int canvasY = m_ViewY + y;

                if (canvasX < m_Width && canvasY < m_Height)
                    DrawCell(canvasX, canvasY);
                else
                {
                    MoveTo(CanvasX + x, CanvasY + y);
                    Write(" ");
                }
            }
        }
    }

    void DrawHeader()
    {
        char buffer[256];

        MoveTo(1, 1);
        Write("\033[1;36mLVGD486 ANSI EDITOR\033[0m");
        Write("  CP437");

        sprintf(buffer,
            "  Canvas: %dx%d",
            m_Width, m_Height);

        Write(buffer);
        Write("\033[K");

        MoveTo(1, 2);

        sprintf(buffer,
            "Position: %d,%d   View: %d,%d",
            m_CursorX, m_CursorY,
            m_ViewX, m_ViewY);

        Write(buffer);
        Write("\033[K");
    }

    void DrawFooter()
    {
        char buffer[256];

        int row = m_TerminalHeight - 1;

        MoveTo(1, row);

        sprintf(buffer,
            "CHAR: %02X  FG: %d  BG: %d   Brush: ",
            m_Character, m_Foreground, m_Background);

        Write(buffer);

        SetColor(m_Foreground, m_Background);
        WriteByte(m_Character);
        ResetColor();

        Write("   ");
        Write("\033[K");

        MoveTo(1, m_TerminalHeight);

        Write("Arrows:Move ENTER:Paint DEL:Erase");
        Write("  [ ]:Char  - +:FG  , .:BG  H:Hex  ESC:Exit");
        Write("\033[K");
    }

    void DrawInterface()
    {
        Write("\033[2J");
        Write("\033[?7l");

        DrawHeader();
        DrawCanvas();
        DrawFooter();

        ResetColor();
        MoveTo(1, m_TerminalHeight);
    }

    void UpdateStatus()
    {
        DrawHeader();
        DrawFooter();
    }

    void Paint()
    {
        Cell& cell = GetCell(m_CursorX, m_CursorY);

        cell.Character = m_Character;
        cell.Foreground = m_Foreground;
        cell.Background = m_Background;

        DrawCell(m_CursorX, m_CursorY);
        DrawFooter();
    }

    void Erase()
    {
        Cell& cell = GetCell(m_CursorX, m_CursorY);

        cell.Character = ' ';
        cell.Foreground = 7;
        cell.Background = 0;

        DrawCell(m_CursorX, m_CursorY);
        DrawFooter();
    }

    void MoveCursor(int x, int y)
    {
        int oldX = m_CursorX;
        int oldY = m_CursorY;

        if (x < 0) x = 0;
        if (y < 0) y = 0;

        if (x >= m_Width) x = m_Width - 1;
        if (y >= m_Height) y = m_Height - 1;

        m_CursorX = x;
        m_CursorY = y;

        int oldViewX = m_ViewX;
        int oldViewY = m_ViewY;

        UpdateViewport();

        if (oldViewX != m_ViewX || oldViewY != m_ViewY)
        {
            DrawInterface();
            return;
        }

        DrawCell(oldX, oldY);
        DrawCell(m_CursorX, m_CursorY);

        UpdateStatus();
    }

    void ChangeCharacter(int direction)
    {
        int value = (int)m_Character + direction;

        if (value < 0) value = 255;
        if (value > 255) value = 0;

        m_Character = (unsigned char)value;

        UpdateStatus();
    }

    void ChangeForeground(int direction)
    {
        m_Foreground = (m_Foreground + direction + 16) % 16;
        UpdateStatus();
    }

    void ChangeBackground(int direction)
    {
        m_Background = (m_Background + direction + 16) % 16;
        UpdateStatus();
    }

    void PromptCharacter()
    {
        DisableRawMode();

        MoveTo(1, m_TerminalHeight);
        ResetColor();
        Write("\033[K");
        Write("Character code (hex 20-FF): ");
        fflush(stdout);

        char input[32];

        if (fgets(input, sizeof(input), stdin))
        {
            char* end = NULL;
            long value = strtol(input, &end, 16);

            if (end != input &&
                value >= 0x20 &&
                value <= 0xFF &&
                value != 0x7F)
            {
                m_Character = (unsigned char)value;
            }
        }

        EnableRawMode();
        DrawInterface();
    }

    void HandleCharacter(int c)
    {
        switch (c)
        {
            case '[':
                ChangeCharacter(-1);
                break;

            case ']':
                ChangeCharacter(1);
                break;

            case '-':
                ChangeForeground(-1);
                break;

            case '+':
                ChangeForeground(1);
                break;

            case ',':
                ChangeBackground(-1);
                break;

            case '.':
                ChangeBackground(1);
                break;

            case 'h':
            case 'H':
                PromptCharacter();
                break;

            case 'f':
                ChangeForeground(1);
                break;

            case 'F':
                ChangeForeground(-1);
                break;

            case 'b':
                ChangeBackground(1);
                break;

            case 'B':
                ChangeBackground(-1);
                break;
        }
    }

    bool Save(const char* filename)
    {
        FILE* file = fopen(filename, "wb");

        if (!file)
            return false;

        for (int y = 0; y < m_Height; ++y)
        {
            int lastFg = -1;
            int lastBg = -1;

            for (int x = 0; x < m_Width; ++x)
            {
                Cell& cell = GetCell(x, y);

                if (cell.Foreground != lastFg ||
                    cell.Background != lastBg)
                {
                    fprintf(file, "\033[%d;%dm",
                        ForegroundCode(cell.Foreground),
                        BackgroundCode(cell.Background));

                    lastFg = cell.Foreground;
                    lastBg = cell.Background;
                }

                if (fputc(cell.Character, file) == EOF)
                {
                    fclose(file);
                    return false;
                }
            }

            fprintf(file, "\033[0m");

            if (y != m_Height - 1)
                fputc('\n', file);
        }

        bool success = !ferror(file);

        if (fclose(file) != 0)
            success = false;

        return success;
    }

    void Prompt(const char* message, char* buffer, int size)
    {
        MoveTo(1, m_TerminalHeight);
        ResetColor();
        Write("\033[K");
        Write(message);
        fflush(stdout);

        if (!fgets(buffer, size, stdin))
            buffer[0] = 0;

        buffer[strcspn(buffer, "\r\n")] = 0;
    }

    bool ConfirmExit()
    {
        DisableRawMode();

        char answer[32];

        Prompt("Save changes? [Y]es / [N]o / [C]ancel: ",
            answer, sizeof(answer));

        if (answer[0] == 'c' || answer[0] == 'C')
        {
            EnableRawMode();
            DrawInterface();
            return true;
        }

        if (answer[0] == 'y' || answer[0] == 'Y')
        {
            char filename[256];

            Prompt("Filename: ", filename, sizeof(filename));

            if (filename[0] == 0)
            {
                EnableRawMode();
                DrawInterface();
                return true;
            }

            if (!Save(filename))
            {
                char message[300];

                sprintf(message, "Unable to save '%s'. Press ENTER.",
                    filename);

                Prompt(message, answer, sizeof(answer));

                EnableRawMode();
                DrawInterface();
                return true;
            }

            printf("\nSaved: %s\n", filename);
        }
        else if (answer[0] != 'n' && answer[0] != 'N')
        {
            EnableRawMode();
            DrawInterface();
            return true;
        }

        return false;
    }

public:
    AnsiEditor()
        : m_RawMode(false),
          m_Running(false),
          m_Width(0),
          m_Height(0),
          m_TerminalWidth(0),
          m_TerminalHeight(0),
          m_CursorX(0),
          m_CursorY(0),
          m_ViewX(0),
          m_ViewY(0),
          m_Foreground(7),
          m_Background(0),
          m_Character(219),
          m_KeyCharacter(0)
    {
    }

    ~AnsiEditor()
    {
        DisableRawMode();

        Write("\033[0m");
        Write("\033[?7h");
        Write("\033[?25h");
        Write("\033[2J\033[H");
    }

    bool Initialize(int width, int height)
    {
        if (width < 1 || height < 1)
        {
            printf("ERROR: Canvas dimensions must be positive.\n");
            return false;
        }

        if ((size_t)width > ((size_t)-1) / (size_t)height)
        {
            printf("ERROR: Canvas dimensions overflow memory size.\n");
            return false;
        }

        size_t count = (size_t)width * (size_t)height;

        if (count > ((size_t)-1) / sizeof(Cell))
        {
            printf("ERROR: Canvas allocation size overflow.\n");
            return false;
        }

        m_Width = width;
        m_Height = height;

        //try
        {
            m_Canvas.resize(count);
        }
        //catch (const std::bad_alloc&)
        //{
        //    printf("ERROR: Not enough memory for canvas %dx%d.\n",
        //        width, height);
        //    return false;
        //}

        for (size_t i = 0; i < m_Canvas.size(); ++i)
        {
            m_Canvas[i].Character = ' ';
            m_Canvas[i].Foreground = 7;
            m_Canvas[i].Background = 0;
        }

        struct winsize ws;

        if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) != 0)
        {
            perror("ERROR: Unable to determine terminal dimensions");
            return false;
        }

        m_TerminalWidth = ws.ws_col;
        m_TerminalHeight = ws.ws_row;

        if (m_TerminalWidth < MinimumTerminalWidth ||
            m_TerminalHeight < MinimumTerminalHeight)
        {
            printf("ERROR: Terminal is too small to display the editor.\n");
            printf("Terminal: %dx%d. Minimum height: %d rows.\n",
                m_TerminalWidth, m_TerminalHeight,
                MinimumTerminalHeight);
            return false;
        }

        UpdateViewport();

        return true;
    }

    void Run()
    {
        if (!EnableRawMode())
        {
            perror("ERROR: Unable to enable terminal raw mode");
            return;
        }

        Write("\033[?25l");
        Write("\033[?7l");

        m_Running = true;

        DrawInterface();

        while (m_Running)
        {
            if (UpdateTerminalSize())
                DrawInterface();

            Key key = ReadKey();

            switch (key)
            {
                case KeyUp:
                    MoveCursor(m_CursorX, m_CursorY - 1);
                    break;

                case KeyDown:
                    MoveCursor(m_CursorX, m_CursorY + 1);
                    break;

                case KeyLeft:
                    MoveCursor(m_CursorX - 1, m_CursorY);
                    break;

                case KeyRight:
                    MoveCursor(m_CursorX + 1, m_CursorY);
                    break;

                case KeyEnter:
                    Paint();
                    break;

                case KeyDelete:
                    Erase();
                    break;

                case KeyCharacter:
                    HandleCharacter(m_KeyCharacter);
                    break;

                case KeyEscape:
                    if (!ConfirmExit())
                        m_Running = false;
                    break;

                case KeyNone:
                    break;
            }
        }

        DisableRawMode();
    }
};

int main()
{
    int width;
    int height;

    printf("LVGD486 ANSI Editor\n");
    printf("-------------------\n\n");

    printf("Canvas width: ");
    fflush(stdout);

    if (scanf("%d", &width) != 1)
    {
        printf("ERROR: Invalid canvas width.\n");
        return 1;
    }

    printf("Canvas height: ");
    fflush(stdout);

    if (scanf("%d", &height) != 1)
    {
        printf("ERROR: Invalid canvas height.\n");
        return 1;
    }

    AnsiEditor editor;

    if (!editor.Initialize(width, height))
        return 1;

    editor.Run();

    return 0;
}
