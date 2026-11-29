/*
 * OpenTyrian: A modern cross-platform port of Tyrian
 * Copyright (C) The OpenTyrian Development Team
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */
#include "video.hpp"

#include "vgd/Display/DisplayMode13h.hpp"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace
{
    static vgd::IDisplay* Display = NULL;
}
    void video_set_display(vgd::IDisplay* display)
    {
        Display = display;
    }

    VideoSurface* CreateSurface(int width, int height)
    {
        VideoSurface* surface = static_cast<VideoSurface*>(malloc(sizeof(VideoSurface)));

        if (surface == NULL)
        {
            return NULL;
        }

        surface->pitch = width;
        surface->w = width;
        surface->h = height;
        surface->pixels = static_cast<uint8_t*>(calloc(height, width));

        if (surface->pixels == NULL)
        {
            free(surface);
            return NULL;
        }

        return surface;
    }

    VideoSurface* CreateSurfaceView(uint8_t* pixels, int width, int height, int pitch)
    {
        if (pixels == NULL || pitch < width)
        {
            return NULL;
        }

        VideoSurface* surface = static_cast<VideoSurface*>(malloc(sizeof(VideoSurface)));

        if (surface == NULL)
        {
            return NULL;
        }

        surface->pixels = pixels;
        surface->pitch = pitch;
        surface->w = width;
        surface->h = height;

        return surface;
    }

    void DestroySurface(VideoSurface*& surface)
    {
        if (surface == NULL)
        {
            return;
        }

        free(surface->pixels);
        free(surface);
        surface = NULL;
    }

    void DestroySurfaceView(VideoSurface*& surface)
    {
        free(surface);
        surface = NULL;
    }

    void FatalVideoError(const char* message)
    {
        fprintf(stderr, "OpenTyrian video error: %s\n", message);
        deinit_video();
        exit(EXIT_FAILURE);
    }


const char* const scaling_mode_names[ScalingMode_MAX] = {
    "Center",
    "Integer",
    "Fit 8:5",
    "Fit 4:3"
};

int fullscreen_display = -1;
ScalingMode scaling_mode = SCALE_INTEGER;

VideoSurface* VGAScreen = NULL;
VideoSurface* VGAScreenSeg = NULL;
VideoSurface* VGAScreen2 = NULL;
VideoSurface* game_screen = NULL;

void init_video(void)
{
    VGAScreen = CreateSurfaceView(
        Display->GetBackBuffer(),
        vga_width,
        vga_height,
        Display->GetBackBufferPitch());

    if (VGAScreen == NULL)
    {
        FatalVideoError("Failed to create primary framebuffer view");
    }

    /* VGAScreenSeg is an alias, not a separately allocated surface. */
    VGAScreenSeg = VGAScreen;

    VGAScreen2 = CreateSurface(vga_width, vga_height);
    game_screen = CreateSurface(vga_width, vga_height);

    if (VGAScreen2 == NULL || game_screen == NULL)
    {
        FatalVideoError("Failed to allocate auxiliary video surfaces");
    }

    JE_clr256(VGAScreen);
    JE_clr256(VGAScreen2);
    JE_clr256(game_screen);
}

void deinit_video(void)
{
    /* The primary pixels belong to Display, not OpenTyrian. */
    VGAScreenSeg = NULL;
    DestroySurfaceView(VGAScreen);

    DestroySurface(VGAScreen2);
    DestroySurface(game_screen);

    Display->Shutdown();
}

void JE_clr256(VideoSurface* screen)
{
    if (screen == NULL || screen->pixels == NULL)
    {
        return;
    }

    for (int y = 0; y < screen->h; ++y)
    {
        memset(screen->pixels + y * screen->pitch, 0, screen->w);
    }
}

void JE_showVGA(void)
{
    Display->Present();
}

bool video_set_palette(const uint8_t* palette)
{
    return Display->SetPalette(palette);
}

/*
 * The vgd Mode 13h backend owns the display mode and presentation.
 * These functions remain temporarily for callers that still expect
 * the SDL-era video interface.
 */
void video_on_win_resize(void)
{
}

void reinit_fullscreen(int new_display)
{
    fullscreen_display = new_display;
}

void toggle_fullscreen(void)
{
}

bool init_scaler(unsigned int new_scaler)
{
    (void)new_scaler;
    return true;
}

bool set_scaling_mode_by_name(const char* name)
{
    for (int i = 0; i < ScalingMode_MAX; ++i)
    {
        if (strcmp(name, scaling_mode_names[i]) == 0)
        {
            scaling_mode = static_cast<ScalingMode>(i);
            return true;
        }
    }

    return false;
}

/* The console display has no separate window coordinate space. */
void mapScreenPointToWindow(int32_t* inout_x, int32_t* inout_y)
{
    (void)inout_x;
    (void)inout_y;
}

void mapWindowPointToScreen(int32_t* inout_x, int32_t* inout_y)
{
    (void)inout_x;
    (void)inout_y;
}

void scaleWindowDistanceToScreen(int32_t* inout_x, int32_t* inout_y)
{
    (void)inout_x;
    (void)inout_y;
}

void scale_and_render_screen(VideoSurface* srcSurface)
{
    /* The game framebuffer already aliases the display backbuffer. */
    (void)srcSurface;
}

void present_screen(void)
{
    if (Display != NULL)
    {
        Display->Present();
    }
}