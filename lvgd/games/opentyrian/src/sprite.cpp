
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
#include "sprite.h"

#include "file.h"
#include "logging.h"
#include "opentyr.h"

#include <assert.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

Sprite_array sprite_table[SPRITE_TABLES_MAX];

Sprite2_array shopSpriteSheet;
Sprite2_array explosionSpriteSheet;
Sprite2_array enemySpriteSheets[4];
Uint8 enemySpriteSheetIds[4];
Sprite2_array destructSpriteSheet;

Sprite2_array spriteSheet8;
Sprite2_array spriteSheet9;
Sprite2_array spriteSheet10;
Sprite2_array spriteSheet11;
Sprite2_array spriteSheet12;

typedef enum
{
    SPRITE_DRAW_NORMAL,
    SPRITE_DRAW_BLEND,
    SPRITE_DRAW_HV_UNSAFE,
    SPRITE_DRAW_HV,
    SPRITE_DRAW_HV_BLEND,
    SPRITE_DRAW_DARK
} SpriteDrawMode;

typedef enum
{
    SPRITE2_DRAW_NORMAL,
    SPRITE2_DRAW_BLEND,
    SPRITE2_DRAW_DARKEN,
    SPRITE2_DRAW_FILTER
} Sprite2DrawMode;

static bool IsValidSurface(const VideoSurface* surface)
{
    return surface != NULL && surface->pixels != NULL &&
           surface->pitch > 0 && surface->w > 0 && surface->h > 0;
}

static bool IsValidSprite(unsigned int table, unsigned int index)
{
    return table < SPRITE_TABLES_MAX &&
           index < sprite_table[table].count &&
           index < SPRITES_PER_TABLE_MAX &&
           sprite_table[table].sprite[index].data != NULL;
}

void load_sprites_file(unsigned int table, const char* filename)
{
    if (table >= SPRITE_TABLES_MAX || filename == NULL)
    {
        assert(false);
        return;
    }

    free_sprites(table);

    File file = dataFileOpen(filename, "rb");
    if (file.error)
    {
        logFatal("Failed to open file '%s': %s", filename, fileGetError(&file));
        exit(EXIT_FAILURE);
    }

    load_sprites(table, &file);

    if (file.error)
    {
        logFatal("Failed to read from file '%s': %s", filename, fileGetError(&file));
        exit(EXIT_FAILURE);
    }

    fileClose(&file);
}

void load_sprites(unsigned int table, File* file)
{
    if (table >= SPRITE_TABLES_MAX || file == NULL)
    {
        assert(false);
        return;
    }

    free_sprites(table);

    Uint16 count = fileReadU16(file);
    if (file->error)
        return;

    assert(count <= SPRITES_PER_TABLE_MAX);
    if (count > SPRITES_PER_TABLE_MAX)
        count = SPRITES_PER_TABLE_MAX;

    sprite_table[table].count = count;

    for (size_t i = 0; i < count; ++i)
    {
        Sprite* sprite_ = sprite(table, (unsigned int)i);

        if (!fileReadBool(file))
        {
            sprite_->width = 0;
            sprite_->height = 0;
            sprite_->size = 0;
            sprite_->data = NULL;
            continue;
        }

        sprite_->width = fileReadU16(file);
        sprite_->height = fileReadU16(file);
        sprite_->size = fileReadU16(file);
        sprite_->data = NULL;

        if (file->error)
            return;

        if (sprite_->size != 0)
        {
            sprite_->data = (Uint8*)malloc(sprite_->size);
            if (sprite_->data == NULL)
            {
                file->error = true;
                return;
            }

            fileReadExactly(file, sprite_->data, sprite_->size);
            if (file->error)
                return;
        }
    }
}

void free_sprites(unsigned int table)
{
    if (table >= SPRITE_TABLES_MAX)
    {
        assert(false);
        return;
    }

    for (unsigned int i = 0; i < sprite_table[table].count; ++i)
    {
        Sprite* current = &sprite_table[table].sprite[i];

        free(current->data);
        current->data = NULL;
        current->width = 0;
        current->height = 0;
        current->size = 0;
    }

    sprite_table[table].count = 0;
}

static Uint8 ApplySpritePixel(Uint8 destination, Uint8 source, SpriteDrawMode mode, Uint8 hue, Sint8 value, bool black)
{
    Uint8 sourceValue;
    Uint8 destinationValue;

    switch (mode)
    {
        case SPRITE_DRAW_NORMAL:
            return source;

        case SPRITE_DRAW_BLEND:
            return (source & 0xf0) | (((destination & 0x0f) + (source & 0x0f)) / 2);

        case SPRITE_DRAW_HV_UNSAFE:
            return (Uint8)((hue << 4) | ((source & 0x0f) + value));

        case SPRITE_DRAW_HV:
            sourceValue = (Uint8)((source & 0x0f) + value);
            if (sourceValue > 0x0f)
                sourceValue = sourceValue >= 0x1f ? 0x00 : 0x0f;
            return (Uint8)((hue << 4) | sourceValue);

        case SPRITE_DRAW_HV_BLEND:
            sourceValue = (Uint8)((source & 0x0f) + value);
            if (sourceValue > 0x0f)
                sourceValue = sourceValue >= 0x1f ? 0x00 : 0x0f;
            destinationValue = (Uint8)(((destination & 0x0f) + sourceValue) / 2);
            return (Uint8)((hue << 4) | destinationValue);

        case SPRITE_DRAW_DARK:
            return black ? 0x00 : (Uint8)((destination & 0xf0) | ((destination & 0x0f) / 2));

        default:
            return source;
    }
}

static void BlitSprite(VideoSurface* surface, int x, int y, unsigned int table, unsigned int index, SpriteDrawMode mode, Uint8 hue, Sint8 value, bool black)
{
    if (!IsValidSurface(surface) || !IsValidSprite(table, index))
    {
        assert(false);
        return;
    }

    const Sprite* current = sprite(table, index);
    if (current->data == NULL || current->size == 0 || current->width == 0)
        return;

    const Uint8* data = current->data;
    size_t position = 0;
    unsigned int xOffset = 0;
    int pixelX = x;
    int pixelY = y;
    const unsigned int width = current->width;

    while (position < current->size)
    {
        Uint8 command = data[position++];

        switch (command)
        {
            case 255:
                if (position >= current->size)
                    return;

                xOffset += data[position];
                pixelX += data[position++];
                break;

            case 254:
                pixelX += (int)(width - xOffset);
                xOffset = width;
                break;

            case 253:
                ++pixelX;
                ++xOffset;
                break;

            default:
                if (pixelX >= 0 && pixelX < surface->w &&
                    pixelY >= 0 && pixelY < surface->h)
                {
                    Uint8* pixel = surface->pixels + pixelY * surface->pitch + pixelX;
                    *pixel = ApplySpritePixel(*pixel, command, mode, hue, value, black);
                }

                ++pixelX;
                ++xOffset;
                break;
        }

        if (xOffset >= width)
        {
            pixelX = x + (int)(xOffset - width);
            ++pixelY;
            xOffset = 0;

            if (pixelY >= surface->h)
                return;
        }
    }
}

void blit_sprite(VideoSurface* surface, int x, int y, unsigned int table, unsigned int index)
{
    BlitSprite(surface, x, y, table, index, SPRITE_DRAW_NORMAL, 0, 0, false);
}

void blit_sprite_blend(VideoSurface* surface, int x, int y, unsigned int table, unsigned int index)
{
    BlitSprite(surface, x, y, table, index, SPRITE_DRAW_BLEND, 0, 0, false);
}

void blit_sprite_hv_unsafe(VideoSurface* surface, int x, int y, unsigned int table, unsigned int index, Uint8 hue, Sint8 value)
{
    BlitSprite(surface, x, y, table, index, SPRITE_DRAW_HV_UNSAFE, hue, value, false);
}

void blit_sprite_hv(VideoSurface* surface, int x, int y, unsigned int table, unsigned int index, Uint8 hue, Sint8 value)
{
    BlitSprite(surface, x, y, table, index, SPRITE_DRAW_HV, hue, value, false);
}

void blit_sprite_hv_blend(VideoSurface* surface, int x, int y, unsigned int table, unsigned int index, Uint8 hue, Sint8 value)
{
    BlitSprite(surface, x, y, table, index, SPRITE_DRAW_HV_BLEND, hue, value, false);
}

void blit_sprite_dark(VideoSurface* surface, int x, int y, unsigned int table, unsigned int index, bool black)
{
    BlitSprite(surface, x, y, table, index, SPRITE_DRAW_DARK, 0, 0, black);
}

void JE_loadCompShapes(Sprite2_array* sprite2s, char s)
{
    if (sprite2s == NULL)
    {
        assert(false);
        return;
    }

    free_sprite2s(sprite2s);

    char filename[11];
    snprintf(filename, sizeof filename, "newsh%c.shp", tolower((unsigned char)s));

    File file = dataFileOpen(filename, "rb");
    if (file.error)
    {
        logFatal("Failed to open file '%s': %s", filename, fileGetError(&file));
        exit(EXIT_FAILURE);
    }

    long fileLength = fileGetLength(&file);
    if (fileLength < 0)
    {
        fileClose(&file);
        logFatal("Invalid file length for '%s'", filename);
        exit(EXIT_FAILURE);
    }

    sprite2s->size = (size_t)fileLength;
    JE_loadCompShapesB(sprite2s, &file);

    if (file.error)
    {
        logFatal("Failed to read from file '%s': %s", filename, fileGetError(&file));
        exit(EXIT_FAILURE);
    }

    fileClose(&file);
}

void JE_loadCompShapesB(Sprite2_array* sprite2s, File* file)
{
    if (sprite2s == NULL || file == NULL)
    {
        assert(false);
        return;
    }

    assert(sprite2s->data == NULL);
    if (sprite2s->data != NULL)
        return;

    if (sprite2s->size == 0)
        return;

    sprite2s->data = (Uint8*)malloc(sprite2s->size);
    if (sprite2s->data == NULL)
    {
        file->error = true;
        return;
    }

    fileReadExactly(file, sprite2s->data, sprite2s->size);
}

void free_sprite2s(Sprite2_array* sprite2s)
{
    if (sprite2s == NULL)
        return;

    free(sprite2s->data);
    sprite2s->data = NULL;
    sprite2s->size = 0;
}

static Uint16 ReadLE16(const Uint8* data)
{
    return (Uint16)(data[0] | ((Uint16)data[1] << 8));
}

static const Uint8* GetSprite2Data(Sprite2_array sprite2s, unsigned int index, size_t* remaining)
{
    if (sprite2s.data == NULL || index == 0 || sprite2s.size < 2)
        return NULL;

    size_t offsetEntry = ((size_t)index - 1) * 2;
    if (offsetEntry + 2 > sprite2s.size)
        return NULL;

    size_t offset = ReadLE16(sprite2s.data + offsetEntry);
    if (offset >= sprite2s.size)
        return NULL;

    *remaining = sprite2s.size - offset;
    return sprite2s.data + offset;
}

static void ApplySprite2Pixel(Uint8* pixel, Uint8 source, Sprite2DrawMode mode, Uint8 filter)
{
    switch (mode)
    {
        case SPRITE2_DRAW_NORMAL:
            *pixel = source;
            break;

        case SPRITE2_DRAW_BLEND:
            *pixel = (Uint8)((((source & 0x0f) + (*pixel & 0x0f)) / 2) | (source & 0xf0));
            break;

        case SPRITE2_DRAW_DARKEN:
            *pixel = (Uint8)((*pixel & 0xf0) | ((*pixel & 0x0f) / 2));
            break;

        case SPRITE2_DRAW_FILTER:
            *pixel = (Uint8)(filter | (source & 0x0f));
            break;
    }
}

static void BlitSprite2(VideoSurface* surface, int x, int y, Sprite2_array sprite2s, unsigned int index, Sprite2DrawMode mode, Uint8 filter)
{
    if (!IsValidSurface(surface))
        return;

    size_t remaining = 0;
    const Uint8* data = GetSprite2Data(sprite2s, index, &remaining);
    if (data == NULL)
        return;

    size_t position = 0;

    while (position < remaining)
    {
        Uint8 command = data[position++];
        if (command == 0x0f)
            return;

        unsigned int skipCount = command & 0x0f;
        unsigned int fillCount = (command >> 4) & 0x0f;

        x += (int)skipCount;

        if (fillCount == 0)
        {
            ++y;
            x -= 12;

            if (y >= surface->h)
                return;

            continue;
        }

        if (position + fillCount > remaining)
            return;

        for (unsigned int i = 0; i < fillCount; ++i)
        {
            Uint8 source = data[position++];

            if (x >= 0 && x < surface->w && y >= 0 && y < surface->h)
            {
                Uint8* pixel = surface->pixels + y * surface->pitch + x;
                ApplySprite2Pixel(pixel, source, mode, filter);
            }

            ++x;
        }
    }
}

void blit_sprite2(VideoSurface* surface, int x, int y, Sprite2_array sprite2s, unsigned int index)
{
    BlitSprite2(surface, x, y, sprite2s, index, SPRITE2_DRAW_NORMAL, 0);
}

void blit_sprite2_clip(VideoSurface* surface, int x, int y, Sprite2_array sprite2s, unsigned int index)
{
    BlitSprite2(surface, x, y, sprite2s, index, SPRITE2_DRAW_NORMAL, 0);
}

void blit_sprite2_blend(VideoSurface* surface, int x, int y, Sprite2_array sprite2s, unsigned int index)
{
    BlitSprite2(surface, x, y, sprite2s, index, SPRITE2_DRAW_BLEND, 0);
}

void blit_sprite2_darken(VideoSurface* surface, int x, int y, Sprite2_array sprite2s, unsigned int index)
{
    BlitSprite2(surface, x, y, sprite2s, index, SPRITE2_DRAW_DARKEN, 0);
}

void blit_sprite2_filter(VideoSurface* surface, int x, int y, Sprite2_array sprite2s, unsigned int index, Uint8 filter)
{
    BlitSprite2(surface, x, y, sprite2s, index, SPRITE2_DRAW_FILTER, filter);
}

void blit_sprite2_filter_clip(VideoSurface* surface, int x, int y, Sprite2_array sprite2s, unsigned int index, Uint8 filter)
{
    BlitSprite2(surface, x, y, sprite2s, index, SPRITE2_DRAW_FILTER, filter);
}

void blit_sprite2x2(VideoSurface* surface, int x, int y, Sprite2_array sprite2s, unsigned int index)
{
    blit_sprite2(surface, x,      y,      sprite2s, index);
    blit_sprite2(surface, x + 12, y,      sprite2s, index + 1);
    blit_sprite2(surface, x,      y + 14, sprite2s, index + 19);
    blit_sprite2(surface, x + 12, y + 14, sprite2s, index + 20);
}

void blit_sprite2x2_clip(VideoSurface* surface, int x, int y, Sprite2_array sprite2s, unsigned int index)
{
    blit_sprite2_clip(surface, x,      y,      sprite2s, index);
    blit_sprite2_clip(surface, x + 12, y,      sprite2s, index + 1);
    blit_sprite2_clip(surface, x,      y + 14, sprite2s, index + 19);
    blit_sprite2_clip(surface, x + 12, y + 14, sprite2s, index + 20);
}

void blit_sprite2x2_blend(VideoSurface* surface, int x, int y, Sprite2_array sprite2s, unsigned int index)
{
    blit_sprite2_blend(surface, x,      y,      sprite2s, index);
    blit_sprite2_blend(surface, x + 12, y,      sprite2s, index + 1);
    blit_sprite2_blend(surface, x,      y + 14, sprite2s, index + 19);
    blit_sprite2_blend(surface, x + 12, y + 14, sprite2s, index + 20);
}

void blit_sprite2x2_darken(VideoSurface* surface, int x, int y, Sprite2_array sprite2s, unsigned int index)
{
    blit_sprite2_darken(surface, x,      y,      sprite2s, index);
    blit_sprite2_darken(surface, x + 12, y,      sprite2s, index + 1);
    blit_sprite2_darken(surface, x,      y + 14, sprite2s, index + 19);
    blit_sprite2_darken(surface, x + 12, y + 14, sprite2s, index + 20);
}

void blit_sprite2x2_filter(VideoSurface* surface, int x, int y, Sprite2_array sprite2s, unsigned int index, Uint8 filter)
{
    blit_sprite2_filter(surface, x,      y,      sprite2s, index, filter);
    blit_sprite2_filter(surface, x + 12, y,      sprite2s, index + 1, filter);
    blit_sprite2_filter(surface, x,      y + 14, sprite2s, index + 19, filter);
    blit_sprite2_filter(surface, x + 12, y + 14, sprite2s, index + 20, filter);
}

void blit_sprite2x2_filter_clip(VideoSurface* surface, int x, int y, Sprite2_array sprite2s, unsigned int index, Uint8 filter)
{
    blit_sprite2_filter_clip(surface, x,      y,      sprite2s, index, filter);
    blit_sprite2_filter_clip(surface, x + 12, y,      sprite2s, index + 1, filter);
    blit_sprite2_filter_clip(surface, x,      y + 14, sprite2s, index + 19, filter);
    blit_sprite2_filter_clip(surface, x + 12, y + 14, sprite2s, index + 20, filter);
}

void JE_loadMainShapeTables(const char* filename)
{
    enum { SHP_NUM = 12 };

    if (filename == NULL)
        return;

    File file = dataFileOpen(filename, "rb");
    if (file.error)
    {
        logFatal("Failed to open file '%s': %s", filename, fileGetError(&file));
        exit(EXIT_FAILURE);
    }

    long positions[SHP_NUM + 1];

    Uint16 count = fileReadU16(&file);
    if (file.error || count != SHP_NUM)
    {
        fileClose(&file);
        logFatal("Invalid shape table header in '%s'", filename);
        exit(EXIT_FAILURE);
    }

    for (size_t i = 0; i < count; ++i)
        positions[i] = (long)fileReadU32(&file);

    long fileLength = fileGetLength(&file);
    if (file.error || fileLength < 0)
    {
        fileClose(&file);
        logFatal("Failed to read shape table positions from '%s'", filename);
        exit(EXIT_FAILURE);
    }

    positions[SHP_NUM] = fileLength;

    for (size_t i = 0; i < SHP_NUM; ++i)
    {
        if (positions[i] < 0 || positions[i] > positions[i + 1] || positions[i + 1] > fileLength)
        {
            fileClose(&file);
            logFatal("Invalid shape table offsets in '%s'", filename);
            exit(EXIT_FAILURE);
        }
    }

    size_t i;

    /* Fonts, interface, and option sprites. */
    for (i = 0; i < 7; ++i)
    {
        fileSetPosition(&file, positions[i]);
        load_sprites((unsigned int)i, &file);
        if (file.error)
            break;
    }

    if (!file.error)
    {
        Sprite2_array* sheets[] =
        {
            &spriteSheet8,
            &spriteSheet9,
            &spriteSheet10,
            &spriteSheet11,
            &spriteSheet12
        };

        for (size_t j = 0; j < 5; ++j, ++i)
        {
            free_sprite2s(sheets[j]);
            sheets[j]->size = (size_t)(positions[i + 1] - positions[i]);
            fileSetPosition(&file, positions[i]);
            JE_loadCompShapesB(sheets[j], &file);

            if (file.error)
                break;
        }
    }

    if (file.error)
    {
        fileClose(&file);
        logFatal("Failed to read from file '%s': %s", filename, fileGetError(&file));
        exit(EXIT_FAILURE);
    }

    fileClose(&file);
}

void free_main_shape_tables(void)
{
    for (unsigned int i = 0; i < SPRITE_TABLES_MAX; ++i)
        free_sprites(i);

    free_sprite2s(&spriteSheet8);
    free_sprite2s(&spriteSheet9);
    free_sprite2s(&spriteSheet10);
    free_sprite2s(&spriteSheet11);
    free_sprite2s(&spriteSheet12);
}
