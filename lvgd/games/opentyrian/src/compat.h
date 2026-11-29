#ifndef VGD_COMPAT_H
#define VGD_COMPAT_H

#include <stddef.h>
#include <time.h>
#include <errno.h>
#include <string.h>
#include "video.hpp"

static inline void delayOneMillisecond(void)
{
    struct timespec delay;
    delay.tv_sec = 0;
    delay.tv_nsec = 1000000L;

    while (nanosleep(&delay, &delay) == -1 && errno == EINTR)
    {
    }
}

static inline int SDL_BlitSurface(VideoSurface *src, const void *srcRect, VideoSurface *dst, void *dstRect)
{
    (void)srcRect;
    (void)dstRect;

    if (src == NULL || dst == NULL || src->pixels == NULL || dst->pixels == NULL)
        return -1;

    if (src->w != dst->w || src->h != dst->h)
        return -1;

    for (int y = 0; y < src->h; ++y)
    {
        memcpy(dst->pixels + y * dst->pitch, src->pixels + y * src->pitch, src->w);
    }

    return 0;
}

#ifdef __cplusplus
extern "C" {
#endif

size_t SDL_strlcpy(char *dst, const char *src, size_t maxlen);

#ifdef __cplusplus
}
#endif

#endif