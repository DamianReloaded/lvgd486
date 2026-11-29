
/*
 * OpenTyrian: A modern cross-platform port of Tyrian
 * Copyright (C) The OpenTyrian Development Team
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
#ifndef SPRITE_H
#define SPRITE_H

#include "opentyr.h"
#include "file.h"
#include "video.hpp"

#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdint.h>

#define FONT_SHAPES       0
#define SMALL_FONT_SHAPES 1
#define TINY_FONT         2
#define PLANET_SHAPES     3
#define FACE_SHAPES       4
#define OPTION_SHAPES     5
#define WEAPON_SHAPES     6
#define EXTRA_SHAPES      7

#define SPRITE_TABLES_MAX        8
#define SPRITES_PER_TABLE_MAX  151

typedef struct
{
    Uint16 width, height;
    Uint16 size;
    Uint8* data;
} Sprite;

typedef struct
{
    size_t count;
    Sprite sprite[SPRITES_PER_TABLE_MAX];
} Sprite_array;

extern Sprite_array sprite_table[SPRITE_TABLES_MAX];

static inline Sprite* sprite(unsigned int table, unsigned int index)
{
    assert(table < SPRITE_TABLES_MAX);
    assert(index < SPRITES_PER_TABLE_MAX);
    return &sprite_table[table].sprite[index];
}

static inline bool sprite_exists(unsigned int table, unsigned int index)
{
    assert(table < SPRITE_TABLES_MAX);
    assert(index < SPRITES_PER_TABLE_MAX);
    return sprite_table[table].sprite[index].data != NULL;
}

static inline Uint16 get_sprite_width(unsigned int table, unsigned int index)
{
    return sprite_exists(table, index) ? sprite(table, index)->width : 0;
}

static inline Uint16 get_sprite_height(unsigned int table, unsigned int index)
{
    return sprite_exists(table, index) ? sprite(table, index)->height : 0;
}

void load_sprites_file(unsigned int table, const char* filename);
void load_sprites(unsigned int table, File* file);
void free_sprites(unsigned int table);

void blit_sprite(VideoSurface* surface, int x, int y, unsigned int table, unsigned int index);
void blit_sprite_blend(VideoSurface* surface, int x, int y, unsigned int table, unsigned int index);
void blit_sprite_hv_unsafe(VideoSurface* surface, int x, int y, unsigned int table, unsigned int index, Uint8 hue, Sint8 value);
void blit_sprite_hv(VideoSurface* surface, int x, int y, unsigned int table, unsigned int index, Uint8 hue, Sint8 value);
void blit_sprite_hv_blend(VideoSurface* surface, int x, int y, unsigned int table, unsigned int index, Uint8 hue, Sint8 value);
void blit_sprite_dark(VideoSurface* surface, int x, int y, unsigned int table, unsigned int index, bool black);

typedef struct
{
    size_t size;
    Uint8* data;
} Sprite2_array;

extern Sprite2_array shopSpriteSheet;
extern Sprite2_array explosionSpriteSheet;
extern Sprite2_array enemySpriteSheets[4];
extern Uint8 enemySpriteSheetIds[4];
extern Sprite2_array destructSpriteSheet;

extern Sprite2_array spriteSheet8;
extern Sprite2_array spriteSheet9;
extern Sprite2_array spriteSheet10;
extern Sprite2_array spriteSheet11;
extern Sprite2_array spriteSheet12;

void JE_loadCompShapes(Sprite2_array* sprite2s, char s);
void JE_loadCompShapesB(Sprite2_array* sprite2s, File* file);
void free_sprite2s(Sprite2_array* sprite2s);

void blit_sprite2(VideoSurface* surface, int x, int y, Sprite2_array sprite2s, unsigned int index);
void blit_sprite2_clip(VideoSurface* surface, int x, int y, Sprite2_array sprite2s, unsigned int index);
void blit_sprite2_blend(VideoSurface* surface, int x, int y, Sprite2_array sprite2s, unsigned int index);
void blit_sprite2_darken(VideoSurface* surface, int x, int y, Sprite2_array sprite2s, unsigned int index);
void blit_sprite2_filter(VideoSurface* surface, int x, int y, Sprite2_array sprite2s, unsigned int index, Uint8 filter);
void blit_sprite2_filter_clip(VideoSurface* surface, int x, int y, Sprite2_array sprite2s, unsigned int index, Uint8 filter);

void blit_sprite2x2(VideoSurface* surface, int x, int y, Sprite2_array sprite2s, unsigned int index);
void blit_sprite2x2_clip(VideoSurface* surface, int x, int y, Sprite2_array sprite2s, unsigned int index);
void blit_sprite2x2_blend(VideoSurface* surface, int x, int y, Sprite2_array sprite2s, unsigned int index);
void blit_sprite2x2_darken(VideoSurface* surface, int x, int y, Sprite2_array sprite2s, unsigned int index);
void blit_sprite2x2_filter(VideoSurface* surface, int x, int y, Sprite2_array sprite2s, unsigned int index, Uint8 filter);
void blit_sprite2x2_filter_clip(VideoSurface* surface, int x, int y, Sprite2_array sprite2s, unsigned int index, Uint8 filter);

void JE_loadMainShapeTables(const char* shpfile);
void free_main_shape_tables(void);

#endif
