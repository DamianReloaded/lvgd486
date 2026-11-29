/*
 * OpenTyrian: A modern cross-platform port of Tyrian
 * Copyright (C) The OpenTyrian Development Team
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */
#ifndef PALETTE_H
#define PALETTE_H

#include "opentyr.h"

typedef struct PaletteColor
{
    Uint8 r;
    Uint8 g;
    Uint8 b;
} PaletteColor;

typedef PaletteColor Palette[256];

extern Palette palettes[];
extern size_t palettesCount;

extern Uint32 rgb_palette[256];
extern Uint32 yuv_palette[256];

extern Palette colors;

void paletteInitialize(void* display);
void paletteShutdown(void);

void loadPals(void);

void set_palette(Palette colors, unsigned int first_color, unsigned int last_color);
void set_colors(PaletteColor color, unsigned int first_color, unsigned int last_color);

void init_step_fade_palette(int diff[256][3], Palette colors, unsigned int first_color, unsigned int last_color);
void init_step_fade_solid(int diff[256][3], PaletteColor color, unsigned int first_color, unsigned int last_color);
void step_fade_palette(int diff[256][3], int steps, unsigned int first_color, unsigned int last_color);

void fade_palette(Palette colors, int steps, unsigned int first_color, unsigned int last_color);
void fade_solid(PaletteColor color, int steps, unsigned int first_color, unsigned int last_color);

void fade_black(int steps);
void fade_white(int steps);

#endif