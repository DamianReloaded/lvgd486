
/*
 * OpenTyrian: A modern cross-platform port of Tyrian
 * Copyright (C) The OpenTyrian Development Team
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */
#ifndef VIDEO_HPP
#define VIDEO_HPP

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "vgd/Display/IDisplay.hpp"

#define vga_width 320
#define vga_height 200

#ifdef __cplusplus
namespace vgd
{
    class IDisplay;
}
extern "C" {
#endif

typedef struct VideoSurface
{
    uint8_t* pixels;
    int pitch;
    int w;
    int h;
} VideoSurface;

typedef enum
{
    SCALE_CENTER,
    SCALE_INTEGER,
    SCALE_ASPECT_8_5,
    SCALE_ASPECT_4_3,
    ScalingMode_MAX
} ScalingMode;

typedef struct VideoRect
{
    int x;
    int y;
    int w;
    int h;
} VideoRect;

void video_set_display(vgd::IDisplay* display);

static inline void video_fill_rect(VideoSurface* surface, const VideoRect* rect, uint8_t color)
{
    if (surface == NULL || surface->pixels == NULL ||
        rect == NULL || surface->w <= 0 || surface->h <= 0 ||
        surface->pitch < surface->w || rect->w <= 0 || rect->h <= 0)
        return;

    int64_t x1 = rect->x;
    int64_t y1 = rect->y;
    int64_t x2 = x1 + rect->w;
    int64_t y2 = y1 + rect->h;

    if (x1 < 0) x1 = 0;
    if (y1 < 0) y1 = 0;
    if (x2 > surface->w) x2 = surface->w;
    if (y2 > surface->h) y2 = surface->h;

    if (x1 >= x2 || y1 >= y2)
        return;

    const size_t width = (size_t)(x2 - x1);

    for (int64_t y = y1; y < y2; ++y)
    {
        uint8_t* row = surface->pixels + y * surface->pitch + x1;
        memset(row, color, width);
    }
}

extern const char* const scaling_mode_names[ScalingMode_MAX];

extern int fullscreen_display;
extern ScalingMode scaling_mode;

extern VideoSurface* VGAScreen;
extern VideoSurface* VGAScreenSeg;
extern VideoSurface* VGAScreen2;
extern VideoSurface* game_screen;

void init_video(void);
void deinit_video(void);

void video_on_win_resize(void);
void reinit_fullscreen(int new_display);
void toggle_fullscreen(void);

bool init_scaler(unsigned int new_scaler);
bool set_scaling_mode_by_name(const char* name);

void JE_clr256(VideoSurface* screen);
void JE_showVGA(void);

void mapScreenPointToWindow(int32_t* inout_x, int32_t* inout_y);
void mapWindowPointToScreen(int32_t* inout_x, int32_t* inout_y);
void scaleWindowDistanceToScreen(int32_t* inout_x, int32_t* inout_y);

bool video_set_palette(const uint8_t* palette);

void scale_and_render_screen(VideoSurface* srcSurface);
void present_screen(void);

#ifdef __cplusplus
}
#endif

#endif
