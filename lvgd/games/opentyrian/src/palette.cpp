/*
 * OpenTyrian: A modern cross-platform port of Tyrian
 * Copyright (C) The OpenTyrian Development Team
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */
#include "palette.h"

#include "file.h"
#include "keyboard.h"
#include "logging.h"
#include "nortsong.h"
#include "opentyr.h"
#include "video.hpp"

#include "vgd/Display/DisplayMode13h.hpp"

#include <assert.h>
#include <stdint.h>
#include <string.h>

namespace
{
    vgd::DisplayMode13h* Display = NULL;
    Palette CurrentPalette;

    static Uint32 RgbToYuv(int r, int g, int b)
    {
        int y = (r + g + b) >> 2;
        int u = 128 + ((r - b) >> 2);
        int v = 128 + ((-r + 2 * g - b) >> 3);

        return (y << 16) | (u << 8) | v;
    }

    static Uint32 RgbToPacked(int r, int g, int b)
    {
        return ((Uint32)r << 16) | ((Uint32)g << 8) | (Uint32)b;
    }

    static void UpdatePaletteEntry(unsigned int index)
    {
        const PaletteColor& color = CurrentPalette[index];

        rgb_palette[index] = RgbToPacked(color.r, color.g, color.b);
        yuv_palette[index] = RgbToYuv(color.r, color.g, color.b);
    }

    static void ApplyPalette(void)
    {
        if (Display == NULL)
        {
            return;
        }

        uint8_t data[256 * 3];

        for (unsigned int i = 0; i < 256; ++i)
        {
            data[i * 3 + 0] = CurrentPalette[i].r;
            data[i * 3 + 1] = CurrentPalette[i].g;
            data[i * 3 + 2] = CurrentPalette[i].b;
        }

        Display->SetPalette(data);
    }

    static void ValidateRange(unsigned int first_color, unsigned int last_color)
    {
        assert(first_color <= last_color);
        assert(last_color < 256);
    }
}

Palette palettes[23];
size_t palettesCount = 0;

Uint32 rgb_palette[256];
Uint32 yuv_palette[256];

Palette colors;

void paletteInitialize(void* display)
{
    Display = static_cast<vgd::DisplayMode13h*>(display);

    memset(CurrentPalette, 0, sizeof(CurrentPalette));
    memset(rgb_palette, 0, sizeof(rgb_palette));
    memset(yuv_palette, 0, sizeof(yuv_palette));

    ApplyPalette();
}

void paletteShutdown(void)
{
    Display = NULL;
}

void loadPals(void)
{
    const char* filename = "palette.dat";

    File file = dataFileOpen(filename, "rb");

    if (file.error)
    {
        logFatal("Failed to open file '%s': %s", filename, fileGetError(&file));
        return;
    }

    palettesCount = fileGetLength(&file) / (256 * 3);
    assert(palettesCount == COUNTOF(palettes));
    palettesCount = MIN(palettesCount, COUNTOF(palettes));

    for (size_t p = 0; p < palettesCount; ++p)
    {
        Uint8 data[256 * 3];

        fileReadExactly(&file, data, sizeof(data));

        for (size_t i = 0; i < 256; ++i)
        {
            const Uint8* rgb = &data[i * 3];

            // Convert the original 6-bit VGA components to 8-bit values.
            palettes[p][i].r = (rgb[0] << 2) | (rgb[0] >> 4);
            palettes[p][i].g = (rgb[1] << 2) | (rgb[1] >> 4);
            palettes[p][i].b = (rgb[2] << 2) | (rgb[2] >> 4);
        }
    }

    if (file.error)
    {
        logFatal("Failed to read from file '%s': %s", filename, fileGetError(&file));
        return;
    }

    fileClose(&file);
}

void set_palette(Palette colors, unsigned int first_color, unsigned int last_color)
{
    ValidateRange(first_color, last_color);

    for (unsigned int i = first_color; i <= last_color; ++i)
    {
        CurrentPalette[i] = colors[i];
        UpdatePaletteEntry(i);
    }

    ApplyPalette();
}

void set_colors(PaletteColor color, unsigned int first_color, unsigned int last_color)
{
    ValidateRange(first_color, last_color);

    for (unsigned int i = first_color; i <= last_color; ++i)
    {
        CurrentPalette[i] = color;
        UpdatePaletteEntry(i);
    }

    ApplyPalette();
}

void init_step_fade_palette(int diff[256][3], Palette colors, unsigned int first_color, unsigned int last_color)
{
    ValidateRange(first_color, last_color);

    for (unsigned int i = first_color; i <= last_color; ++i)
    {
        diff[i][0] = (int)colors[i].r - CurrentPalette[i].r;
        diff[i][1] = (int)colors[i].g - CurrentPalette[i].g;
        diff[i][2] = (int)colors[i].b - CurrentPalette[i].b;
    }
}

void init_step_fade_solid(int diff[256][3], PaletteColor color, unsigned int first_color, unsigned int last_color)
{
    ValidateRange(first_color, last_color);

    for (unsigned int i = first_color; i <= last_color; ++i)
    {
        diff[i][0] = (int)color.r - CurrentPalette[i].r;
        diff[i][1] = (int)color.g - CurrentPalette[i].g;
        diff[i][2] = (int)color.b - CurrentPalette[i].b;
    }
}

void step_fade_palette(int diff[256][3], int steps, unsigned int first_color, unsigned int last_color)
{
    assert(steps > 0);
    ValidateRange(first_color, last_color);

    for (unsigned int i = first_color; i <= last_color; ++i)
    {
        const int delta[3] =
        {
            diff[i][0] / steps,
            diff[i][1] / steps,
            diff[i][2] / steps
        };

        diff[i][0] -= delta[0];
        diff[i][1] -= delta[1];
        diff[i][2] -= delta[2];

        CurrentPalette[i].r += delta[0];
        CurrentPalette[i].g += delta[1];
        CurrentPalette[i].b += delta[2];

        UpdatePaletteEntry(i);
    }

    ApplyPalette();
}

void fade_palette(Palette colors, int steps, unsigned int first_color, unsigned int last_color)
{
    assert(steps > 0);

    static int diff[256][3];

    init_step_fade_palette(diff, colors, first_color, last_color);

    for (; steps > 0; --steps)
    {
        setFrameCount(1);
        step_fade_palette(diff, steps, first_color, last_color);
        JE_showVGA();
        waitUntilElapsed();
    }

    keyboardClearInput();
    mouseClearInput();
}

void fade_solid(PaletteColor color, int steps, unsigned int first_color, unsigned int last_color)
{
    assert(steps > 0);

    static int diff[256][3];

    init_step_fade_solid(diff, color, first_color, last_color);

    for (; steps > 0; --steps)
    {
        setFrameCount(1);
        step_fade_palette(diff, steps, first_color, last_color);
        JE_showVGA();
        waitUntilElapsed();
    }

    keyboardClearInput();
    mouseClearInput();
}

void fade_black(int steps)
{
    PaletteColor black = { 0, 0, 0 };
    fade_solid(black, steps, 0, 255);
}

void fade_white(int steps)
{
    PaletteColor white = { 255, 255, 255 };
    fade_solid(white, steps, 0, 255);
}