#include "compat.h"
#include <string.h>

size_t SDL_strlcpy(char *dst, const char *src, size_t maxlen)
{
    size_t srcLen = strlen(src);

    if (maxlen > 0)
    {
        size_t len = srcLen < maxlen - 1 ? srcLen : maxlen - 1;
        memcpy(dst, src, len);
        dst[len] = '\0';
    }

    return srcLen;
}