
#include "AnsiFile.hpp"
#include "AnsiParser.hpp"
#include "AnsiRenderer.hpp"
#include "AnsiScreen.hpp"
#include "AnsiTypes.hpp"
#include "AnsiPostProcessor.hpp"
#include "Psf1Font.hpp"
#include "Sauce.hpp"

#include "../../vgd/Display/DisplayVesa12.hpp"
#include "../../vgd/Input/Keyboard.hpp"
#include "../../vgd/Input/Mouse.hpp"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include <new>

static volatile sig_atomic_t StopRequested = 0;

struct AnsiFileList
{
    char** Paths;
    int Count;
    int CurrentIndex;
};

static void HandleSignal(int signalNumber)
{
    (void)signalNumber;
    StopRequested = 1;
}

static const char* GetBaseName(const char* path)
{
    const char* slash = strrchr(path, '/');
    return slash ? slash + 1 : path;
}

static bool IsAnsiFilename(const char* filename)
{
    const size_t length = strlen(filename);

    if (length < 4)
        return false;

    const char* extension = filename + length - 4;

    return extension[0] == '.' &&
           (extension[1] == 'a' || extension[1] == 'A') &&
           (extension[2] == 'n' || extension[2] == 'N') &&
           (extension[3] == 's' || extension[3] == 'S');
}

static int CompareAnsiPaths(const void* a, const void* b)
{
    const char* pathA = *(const char**)a;
    const char* pathB = *(const char**)b;
    return strcmp(pathA, pathB);
}

static void FreeAnsiFileList(AnsiFileList& list)
{
    for (int i = 0; i < list.Count; ++i)
        free(list.Paths[i]);

    free(list.Paths);

    list.Paths = NULL;
    list.Count = 0;
    list.CurrentIndex = -1;
}

static bool BuildAnsiFileList(const char* initialFilename, AnsiFileList& list)
{
    list.Paths = NULL;
    list.Count = 0;
    list.CurrentIndex = -1;

    const char* slash = strrchr(initialFilename, '/');
    char* directory = NULL;

    if (!slash)
    {
        directory = (char*)malloc(2);
        if (directory)
            strcpy(directory, ".");
    }
    else
    {
        size_t directoryLength = (size_t)(slash - initialFilename);

        if (directoryLength == 0)
            directoryLength = 1;

        directory = (char*)malloc(directoryLength + 1);

        if (directory)
        {
            memcpy(directory, initialFilename, directoryLength);
            directory[directoryLength] = '\0';
        }
    }

    if (!directory)
        return false;

    DIR* dir = opendir(directory);

    if (!dir)
    {
        fprintf(stderr, "ANSI viewer: unable to open directory: %s\n", directory);
        free(directory);
        return false;
    }

    struct dirent* entry;

    while ((entry = readdir(dir)) != NULL)
    {
        if (!IsAnsiFilename(entry->d_name))
            continue;

        const size_t directoryLength = strlen(directory);
        const size_t filenameLength = strlen(entry->d_name);
        const bool needsSlash = directoryLength > 0 &&
                                directory[directoryLength - 1] != '/';

        const size_t pathLength = directoryLength +
                                  (needsSlash ? 1 : 0) +
                                  filenameLength + 1;

        char* path = (char*)malloc(pathLength);

        if (!path)
            continue;

        snprintf(path, pathLength, "%s%s%s",
                 directory, needsSlash ? "/" : "", entry->d_name);

        struct stat fileInfo;

        if (stat(path, &fileInfo) != 0 || !S_ISREG(fileInfo.st_mode))
        {
            free(path);
            continue;
        }

        char** newPaths = (char**)realloc(
            list.Paths, (size_t)(list.Count + 1) * sizeof(char*));

        if (!newPaths)
        {
            free(path);
            continue;
        }

        list.Paths = newPaths;
        list.Paths[list.Count++] = path;
    }

    closedir(dir);
    free(directory);

    if (list.Count == 0)
        return true;

    qsort(list.Paths, (size_t)list.Count, sizeof(char*), CompareAnsiPaths);

    const char* initialBaseName = GetBaseName(initialFilename);

    for (int i = 0; i < list.Count; ++i)
    {
        if (strcmp(GetBaseName(list.Paths[i]), initialBaseName) == 0)
        {
            list.CurrentIndex = i;
            break;
        }
    }

    return true;
}

static const char* CycleAnsiFile(AnsiFileList& list, int direction)
{
    if (list.Count == 0)
        return NULL;

    if (list.CurrentIndex < 0)
        list.CurrentIndex = direction > 0 ? 0 : list.Count - 1;
    else
    {
        list.CurrentIndex += direction;

        if (list.CurrentIndex < 0)
            list.CurrentIndex = list.Count - 1;
        else if (list.CurrentIndex >= list.Count)
            list.CurrentIndex = 0;
    }

    return list.Paths[list.CurrentIndex];
}

static ansi::AnsiScreen* LoadAnsiScreen(
    const char* filename,
    ansi::SauceInfo& sauce)
{
    vgd::Vector<uint8_t> fileData;

    if (!ansi::LoadFile(filename, fileData))
    {
        fprintf(stderr, "ANSI viewer: unable to load file: %s\n", filename);
        return NULL;
    }

    ansi::StripSauce(fileData, sauce);

    int width = sauce.Width;
    int height = sauce.Height;

    if (width <= 0)
        width = ansi::DetectWidth(fileData.Data(), fileData.Size());

    if (height <= 0)
        height = 25;

    ansi::AnsiScreen* screen = new (std::nothrow) ansi::AnsiScreen(width, height);

    if (!screen)
    {
        fprintf(stderr, "ANSI viewer: unable to allocate screen.\n");
        return NULL;
    }

    if (!screen->IsValid())
    {
        fprintf(stderr, "ANSI viewer: unable to allocate screen.\n");
        delete screen;
        return NULL;
    }

    ansi::AnsiParser parser(*screen);
    parser.Parse(fileData.Data(), (size_t)fileData.Size());

    fprintf(stderr, "ANSI file: %s\n", filename);
    fprintf(stderr, "ANSI dimensions: %d columns x %d rows\n",
            screen->GetWidth(), screen->GetHeight());

    if (sauce.Width > 0 || sauce.Height > 0)
    {
        fprintf(stderr, "SAUCE dimensions: %d columns x %d rows\n",
                sauce.Width, sauce.Height);
    }

    return screen;
}

static int RunViewer(const char* fontFilename, const char* ansiFilename)
{
    vgd::DisplayVesa12 display;
    vgd::Keyboard keyboard;
    vgd::Mouse mouse;

    ansi::Psf1Font font;
    ansi::SauceInfo sauce;
    ansi::AnsiScreen* screen = NULL;

    AnsiFileList fileList;
    fileList.Paths = NULL;
    fileList.Count = 0;
    fileList.CurrentIndex = -1;

    bool displayInitialized = false;
    bool keyboardInitialized = false;
    bool mouseInitialized = false;
    int result = 1;

    if (!font.Load(fontFilename))
    {
        fprintf(stderr, "ANSI viewer: unable to load PSF1 font: %s\n",
                fontFilename);
        return 1;
    }

    screen = LoadAnsiScreen(ansiFilename, sauce);

    if (!screen)
        return 1;

    if (!BuildAnsiFileList(ansiFilename, fileList))
        fprintf(stderr, "ANSI viewer: file cycling unavailable.\n");
    else
        fprintf(stderr, "ANSI files in directory: %d\n", fileList.Count);

    if (!display.Initialize())
    {
        fprintf(stderr, "ANSI viewer: VESA display initialization failed.\n");
        display.Shutdown();
        delete screen;
        FreeAnsiFileList(fileList);
        return 1;
    }

    displayInitialized = true;

    fprintf(stderr, "Display: %d x %d, pitch %d\n",
            display.GetWidth(), display.GetHeight(),
            display.GetBackBufferPitch());

    if (!keyboard.Initialize())
    {
        fprintf(stderr, "ANSI viewer: keyboard initialization failed.\n");
        goto cleanup;
    }

    keyboardInitialized = true;

    if (!mouse.Initialize())
    {
        fprintf(stderr, "ANSI viewer: mouse initialization failed.\n");
        goto cleanup;
    }

    mouseInitialized = true;

    {
        ansi::AnsiRenderer renderer(display, font);

        if (!renderer.Initialize())
        {
            fprintf(stderr, "ANSI viewer: palette initialization failed.\n");
            goto cleanup;
        }

        ansi::AnsiPostProcessor postProcessor;

        if (!postProcessor.Initialize(
                renderer.GetPalette(),
                display.GetWidth(),
                display.GetHeight(),
                display.GetBackBufferPitch()))
        {
            fprintf(stderr, "ANSI viewer: post-processor initialization failed.\n");
            goto cleanup;
        }

        int scrollX = 0;
        int scrollY = 0;
        bool dirty = true;

        result = 0;

        while (!StopRequested)
        {
            keyboard.Update();
            mouse.Update();

            if (!keyboard.IsConsoleActive())
                break;

            const bool ctrlDown =
                keyboard.IsDown(vgd::Keyboard::KeyLeftCtrl) ||
                keyboard.IsDown(vgd::Keyboard::KeyRightCtrl);

            if ((ctrlDown && keyboard.IsDown(vgd::Keyboard::KeyC)) ||
                keyboard.IsDown(vgd::Keyboard::KeyEscape))
                break;

            if (keyboard.IsDown(vgd::Keyboard::KeyLeft))
            {
                scrollX -= 3;
                dirty = true;
            }

            if (keyboard.IsDown(vgd::Keyboard::KeyRight))
            {
                scrollX += 3;
                dirty = true;
            }

            if (keyboard.IsDown(vgd::Keyboard::KeyUp))
            {
                scrollY -= 3;
                dirty = true;
            }

            if (keyboard.IsDown(vgd::Keyboard::KeyDown))
            {
                scrollY += 3;
                dirty = true;
            }

            if (keyboard.WasPressed(vgd::Keyboard::KeyPageUp) ||
                keyboard.WasPressed(vgd::Keyboard::KeyPageDown))
            {
                const int direction =
                    keyboard.WasPressed(vgd::Keyboard::KeyPageUp) ? -1 : 1;

                const char* nextFilename = CycleAnsiFile(fileList, direction);

                if (nextFilename)
                {
                    ansi::SauceInfo nextSauce;
                    ansi::AnsiScreen* nextScreen =
                        LoadAnsiScreen(nextFilename, nextSauce);

                    if (nextScreen)
                    {
                        delete screen;
                        screen = nextScreen;
                        sauce = nextSauce;
                        scrollX = 0;
                        scrollY = 0;
                        dirty = true;
                    }
                }
            }

            if (keyboard.WasPressed(vgd::Keyboard::KeyInsert))
            {
                scrollY -= display.GetHeight() * 3 / 4;
                dirty = true;
            }

            if (keyboard.WasPressed(vgd::Keyboard::KeyDelete))
            {
                scrollY += display.GetHeight() * 3 / 4;
                dirty = true;
            }

            if (keyboard.WasPressed(vgd::Keyboard::KeyHome))
            {
                scrollX -= display.GetWidth() * 3 / 4;
                dirty = true;
            }

            if (keyboard.WasPressed(vgd::Keyboard::KeyEnd))
            {
                scrollX += display.GetWidth() * 3 / 4;
                dirty = true;
            }

            if (keyboard.WasPressed(vgd::Keyboard::Key1))
            {
                renderer.SetScale(1);
                dirty = true;
            }
            if (keyboard.WasPressed(vgd::Keyboard::Key2))
            {
                renderer.SetScale(2);
                dirty = true;
            }
            if (keyboard.WasPressed(vgd::Keyboard::Key3))
            {
                renderer.SetScale(3);
                dirty = true;
            }
            if (keyboard.WasPressed(vgd::Keyboard::Key4))
            {
                renderer.SetScale(4);
                dirty = true;
            }
            if (keyboard.WasPressed(vgd::Keyboard::Key5))
            {
                renderer.SetScale(5);
                dirty = true;
            }
            if (keyboard.WasPressed(vgd::Keyboard::Key6))
            {
                renderer.SetScale(6);
                dirty = true;
            }
            if (keyboard.WasPressed(vgd::Keyboard::Key7))
            {
                renderer.SetScale(7);
                dirty = true;
            }
            if (keyboard.WasPressed(vgd::Keyboard::Key8))
            {
                renderer.SetScale(8);
                dirty = true;
            }
            if (keyboard.WasPressed(vgd::Keyboard::Key9))
            {
                renderer.SetScale(9);
                dirty = true;
            }

            const int mouseX = mouse.GetDeltaX();
            const int mouseY = mouse.GetDeltaY();

            if (mouseX != 0 || mouseY != 0)
            {
                scrollX += mouseX;
                scrollY += mouseY;
                dirty = true;
            }

            const int clampedX = ansi::ClampInt(
                scrollX, 0, renderer.GetMaxScrollX(*screen));

            const int clampedY = ansi::ClampInt(
                scrollY, 0, renderer.GetMaxScrollY(*screen));

            if (clampedX != scrollX || clampedY != scrollY)
            {
                scrollX = clampedX;
                scrollY = clampedY;
                dirty = true;
            }

            if (dirty)
            {
                renderer.SetScroll(scrollX, scrollY);
                renderer.Render(*screen);

                postProcessor.Process(display.GetBackBuffer());

                if (!display.Present())
                {
                    fprintf(stderr, "ANSI viewer: display presentation failed.\n");
                    result = 1;
                    break;
                }

                dirty = false;
            }
        }
    }

cleanup:
    if (mouseInitialized)
        mouse.Shutdown();

    if (keyboardInitialized)
        keyboard.Shutdown();

    if (displayInitialized)
        display.Shutdown();

    delete screen;
    FreeAnsiFileList(fileList);

    return result;
}

int main(int argc, char** argv)
{
    struct sigaction action;
    memset(&action, 0, sizeof(action));

    action.sa_handler = HandleSignal;
    sigemptyset(&action.sa_mask);

    sigaction(SIGINT, &action, NULL);
    sigaction(SIGTERM, &action, NULL);
    sigaction(SIGHUP, &action, NULL);

    if (argc != 3)
    {
        fprintf(stderr, "Usage: %s font.psf file.ans\n", argv[0]);
        return 1;
    }

    return RunViewer(argv[1], argv[2]);
}
