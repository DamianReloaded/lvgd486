
/*
 * OpenTyrian: A modern cross-platform port of Tyrian
 * Copyright (C) The OpenTyrian Development Team
 *
 * Scale2x, Scale3x
 * Copyright (C) 2001, 2002, 2003, 2004 Andrea Mazzoleni
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 */
#include "video_scale.h"

#include <assert.h>
#include <string.h>

static void CopyIndexedSurface(VideoSurface* src, VideoSurface* dst);

uint scaler = 0;

const struct Scalers scalers[] =
{
    { vga_width, vga_height, CopyIndexedSurface, CopyIndexedSurface, "None", true },

    /* Reserved for future higher-resolution video backends. */
    { 2 * vga_width, 2 * vga_height, NULL, NULL, "2x", false },
    { 2 * vga_width, 2 * vga_height, NULL, NULL, "Scale2x", false },
    { 2 * vga_width, 2 * vga_height, NULL, NULL, "hq2x", false },

    { 3 * vga_width, 3 * vga_height, NULL, NULL, "3x", false },
    { 3 * vga_width, 3 * vga_height, NULL, NULL, "Scale3x", false },
    { 3 * vga_width, 3 * vga_height, NULL, NULL, "hq3x", false },

    { 4 * vga_width, 4 * vga_height, NULL, NULL, "4x", false },
    { 4 * vga_width, 4 * vga_height, NULL, NULL, "hq4x", false }
};

const uint scalers_count = COUNTOF(scalers);

static bool IsValidSurface(const VideoSurface* surface)
{
    return surface != NULL &&
           surface->pixels != NULL &&
           surface->w > 0 &&
           surface->h > 0 &&
           surface->pitch >= surface->w;
}

static void CopyIndexedSurface(VideoSurface* src, VideoSurface* dst)
{
    if (!IsValidSurface(src) || !IsValidSurface(dst))
    {
        assert(false);
        return;
    }

    const int width = src->w < dst->w ? src->w : dst->w;
    const int height = src->h < dst->h ? src->h : dst->h;

    for (int y = 0; y < height; ++y)
    {
        const Uint8* srcRow = src->pixels + y * src->pitch;
        Uint8* dstRow = dst->pixels + y * dst->pitch;

        memcpy(dstRow, srcRow, (size_t)width);
    }
}

void set_scaler_by_name(const char* name)
{
    if (name == NULL)
        return;

    for (uint i = 0; i < scalers_count; ++i)
    {
        if (strcmp(name, scalers[i].name) == 0)
        {
            if (scalers[i].available)
                scaler = i;

            return;
        }
    }
}
