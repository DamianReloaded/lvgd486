
#include "file.h"
#include "opentyr.h"
#include "vgd/Util/String.hpp"

#include <assert.h>
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#endif

const char* customDataDirPath = NULL;

enum
{
    ERRNUM_EOF = -1
};

static vgd::String dataDirPath;
static vgd::String userDirPath;
static vgd::String baseDataDirPath;
static bool dataDirPathInitialized = false;
static bool userDirPathInitialized = false;
static bool baseDataDirPathInitialized = false;

static bool fileExists(const char* path)
{
    FILE* file = fopen(path, "rb");

    if (file != NULL)
        fclose(file);

    return file != NULL;
}

static File fileOpen(const char* path, const char* mode)
{
    errno = 0;
    FILE* file = fopen(path, mode);

    return (File) { file, errno, file == NULL };
}

static vgd::String GetBasePath(void)
{
#ifdef _WIN32
    char executablePath[4096];

    if (_getcwd(executablePath, sizeof(executablePath)) == NULL)
        return vgd::String();

    vgd::String result(executablePath);

    if (!result.Empty() && result[result.Length() - 1] != '\\')
        result += '\\';

    return result;
#else
    char executablePath[4096];

    ssize_t length = readlink("/proc/self/exe", executablePath, sizeof(executablePath) - 1);

    if (length <= 0 || static_cast<size_t>(length) >= sizeof(executablePath) - 1)
        return vgd::String();

    executablePath[length] = '\0';

    const char* lastSlash = strrchr(executablePath, '/');

    if (lastSlash == NULL)
        return vgd::String("./");

    return vgd::String(executablePath).Substring(
        0, static_cast<size_t>(lastSlash - executablePath) + 1);
#endif
}

bool findDataFiles(void)
{
    dataDirPath.Clear();
    dataDirPathInitialized = true;

    const char* filename = "tyrian1.lvl";

    if (customDataDirPath != NULL)
    {
        dataDirPath = customDataDirPath;
        return dataFileExists(filename);
    }

    if (!baseDataDirPathInitialized)
    {
        vgd::String basePath = GetBasePath();

        if (!basePath.Empty())
            baseDataDirPath = basePath + "data";

        baseDataDirPathInitialized = true;
    }

    if (!baseDataDirPath.Empty())
    {
        dataDirPath = baseDataDirPath;

        if (dataFileExists(filename))
            return true;
    }

#ifdef TYRIAN_DIR
    dataDirPath = TYRIAN_DIR;

    if (dataFileExists(filename))
        return true;
#endif

    dataDirPath.Clear();

    return fileExists(filename);
}

bool dataFileExists(const char* filename)
{
    File file = dataFileOpen(filename, "rb");
    bool result = !file.error;

    fileClose(&file);

    return result;
}

bool userFileExists(const char* filename)
{
    File file = userFileOpen(filename, "rb");
    bool result = !file.error;

    fileClose(&file);

    return result;
}

File dataFileOpen(const char* filename, const char* mode)
{
    if (!dataDirPathInitialized)
        findDataFiles();

#ifndef NDEBUG
    for (size_t i = 0; filename[i] != '\0'; ++i)
        assert(!isupper((unsigned char)filename[i]));
#endif

    if (dataDirPath.Empty())
        return fileOpen(filename, mode);

    vgd::String path = dataDirPath + "/" + filename;

    return fileOpen(path.CStr(), mode);
}

static void determineUserDirPath(void)
{
    userDirPath.Clear();
    userDirPathInitialized = true;

    vgd::String basePath = GetBasePath();

    if (!basePath.Empty())
    {
        const char* filename = "opentyrian.cfg";
        vgd::String filePath = basePath + filename;

        if (fileExists(filePath.CStr()))
        {
            basePath.Erase(basePath.Length() - 1);
            userDirPath = basePath;
            return;
        }
    }

#ifdef TARGET_WIN32
    const char* appData = getenv("APPDATA");

    if (appData != NULL && appData[0] != '\0')
    {
        userDirPath = vgd::String(appData) + "/OpenTyrian";
        return;
    }
#else
    const char* xdgConfigHome = getenv("XDG_CONFIG_HOME");

    if (xdgConfigHome != NULL && xdgConfigHome[0] != '\0')
    {
        userDirPath = vgd::String(xdgConfigHome) + "/opentyrian";
        return;
    }

    const char* home = getenv("HOME");

    if (home != NULL && home[0] != '\0')
    {
        userDirPath = vgd::String(home) + "/.config/opentyrian";
        return;
    }
#endif
}

File userFileOpen(const char* filename, const char* mode)
{
    if (!userDirPathInitialized)
        determineUserDirPath();

    if (userDirPath.Empty())
        return fileOpen(filename, mode);

#ifdef _WIN32
    (void)_mkdir(userDirPath.CStr());
#else
    (void)mkdir(userDirPath.CStr(), 0700);
#endif

    vgd::String path = userDirPath + "/" + filename;

    return fileOpen(path.CStr(), mode);
}

void fileSetPosition(File* file, long position)
{
    if (file->error)
        return;

    errno = 0;

    if (fseek(file->f, position, SEEK_SET) == 0)
        return;

    file->errnum = errno;
    file->error = true;
}

long fileGetPosition(File* file)
{
    if (file->error)
        return 0;

    errno = 0;
    long position = ftell(file->f);

    if (position >= 0)
        return position;

    file->errnum = errno;
    file->error = true;

    return 0;
}

long fileGetLength(File* file)
{
    if (file->error)
        return 0;

    errno = 0;
    long position = ftell(file->f);

    if (position >= 0 && fseek(file->f, 0, SEEK_END) == 0)
    {
        long length = ftell(file->f);

        if (length >= 0 && fseek(file->f, position, SEEK_SET) == 0)
            return length;
    }

    file->errnum = errno;
    file->error = true;

    return 0;
}

size_t fileReadAtMost(File* file, void* data, size_t size)
{
    if (file->error)
        return 0;

    errno = 0;
    size_t bytesRead = fread(data, 1, size, file->f);

    if (bytesRead == size)
        return bytesRead;

    file->errnum = errno;
    file->error = ferror(file->f) != 0;

    assert(file->error || feof(file->f) != 0);

    return bytesRead;
}

void fileReadExactly(File* file, void* data, size_t size)
{
    if (file->error)
    {
        memset(data, 0, size);
        return;
    }

    errno = 0;
    size_t bytesRead = fread(data, 1, size, file->f);

    if (bytesRead == size)
        return;

    file->errnum = errno;
    file->error = true;

    if (file->errnum == 0)
        file->errnum = ERRNUM_EOF;

    memset(static_cast<uint8_t*>(data) + bytesRead, 0, size - bytesRead);
}

void fileWrite(File* file, const void* data, size_t size)
{
    if (file->error)
        return;

    errno = 0;
    size_t bytesWritten = fwrite(data, 1, size, file->f);

    if (bytesWritten == size)
        return;

    file->errnum = errno;
    file->error = true;

    assert(bytesWritten < size);
}

void fileFlush(File* file)
{
    if (file->error)
        return;

    errno = 0;

    if (fflush(file->f) == 0)
        return;

    file->errnum = errno;
    file->error = true;
}

void fileClose(File* file)
{
    if (file->f == NULL)
        return;

    errno = 0;
    int result = fclose(file->f);

    file->f = NULL;

    if (result == 0)
        return;

    file->errnum = errno;
    file->error = true;
}

const char* fileGetError(File* file)
{
    switch (file->errnum)
    {
    case ERRNUM_EOF:
        return "Unexpected end of file";

    case 0:
        if (file->error)
            return "Unknown error";

        // fall through

    default:
        return strerror(file->errnum);
    }
}
