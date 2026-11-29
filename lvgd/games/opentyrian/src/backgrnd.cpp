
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
#include "backgrnd.h"

#include "config.h"
#include "mtrand.h"
#include "opentyr.h"
#include "swar.h"

#include <assert.h>

/* Special Background 2 and Background 3 */

/* Back Pos 3 */
JE_word backPos, backPos2, backPos3;
JE_word backMove, backMove2, backMove3;

/* Main Maps */
JE_word mapX, mapY, mapX2, mapX3, mapY2, mapY3;
JE_byte **mapYPos, **mapY2Pos, **mapY3Pos;
JE_word mapXPos, oldMapXOfs, mapXOfs, mapX2Ofs, mapX2Pos, mapX3Pos, oldMapX3Ofs, mapX3Ofs, tempMapXOfs;
intptr_t mapXbpPos, mapX2bpPos, mapX3bpPos;
JE_byte map1YDelay, map1YDelayMax, map2YDelay, map2YDelayMax;

JE_boolean anySmoothies;
JE_byte smoothie_data[9]; /* [1..9] */

void JE_darkenBackground(JE_word neat)
{
	Uint8 *s = VGAScreen->pixels;
	int x, y;

	s += 24;

	for (y = 184; y; y--)
	{
		for (x = 264; x; x--)
		{
			*s = ((((*s & 0x0f) << 4) - (*s & 0x0f) + ((((x - neat - y) >> 2) + *(s - 2) + (y == 184 ? 0 : *(s - (VGAScreen->pitch - 1)))) & 0x0f)) >> 4) | (*s & 0xf0);
			s++;
		}

		s += VGAScreen->pitch - 264;
	}
}

// Draw row of 12 tiles from map.
// Each tile is 24x28 and is opaque.
// Visible area is located at (24, 0) and is 264x184. Tiles are drawn beyond
// this area to avoid clipping the left and right edges and to support
// wavey smoothies.
static void blitBackground1Row(VideoSurface *dst, int_fast16_t x, int_fast16_t y, Uint8 **map)
{
	assert(dst != NULL);
	assert(dst->pixels != NULL);
	assert(x >= 0 && x < 24);
	assert(y >= -28 && y < vga_height);

	Uint8 *dstPixels = dst->pixels;
	int dstPitch = dst->pitch;

	int_fast16_t ty = 0;
	int_fast16_t th = 28;

	if (y < 0)
	{
		ty = -y;
		y = 0;
	}
	else if (y > 184 - th)
	{
		th = 184 - y;
	}

	size_t di = y * dstPitch + x;

	for (; ty < th; ++ty)
	{
		for (int ti = 0; ti < 12; ++ti)
		{
			Uint8 *data = map[ti];
			assert(data != NULL);

			data += ty * 24;
			memcpy(&dstPixels[di], data, 24);
			di += 24;
		}

		di += dstPitch - 12 * 24;
	}
}

// Draw row of 12 tiles from map.
// Each tile is 24x28 and can have transparent pixels.
static void blitBackgroundRow(VideoSurface *dst, int_fast16_t x, int_fast16_t y, Uint8 **map)
{
	assert(dst != NULL);
	assert(dst->pixels != NULL);
	assert(x >= 0 && x < 24);
	assert(y >= -28 && y < vga_height);

	Uint8 *dstPixels = dst->pixels;
	int dstPitch = dst->pitch;

	int_fast16_t ty = 0;
	int_fast16_t th = 28;

	if (y < 0)
	{
		ty = -y;
		y = 0;
	}
	else if (y > 184 - th)
	{
		th = 184 - y;
	}

	size_t di = y * dstPitch + x;

	for (; ty < th; ++ty)
	{
		for (int ti = 0; ti < 12; ++ti)
		{
			Uint8 *data = map[ti];

			if (data == NULL)
			{
				di += 24;
				continue;
			}

			data += ty * 24;

#if SWAR8_LANES > 2
			for (int tx = 24; tx > 0; tx -= sizeof(Swar8))
			{
				Swar8 dstPixelsBlock = swar8Read(&dstPixels[di]);
				Swar8 srcPixels = swar8Read(data);

				Swar8 bit7 = (srcPixels & SWAR8(0x7F)) + SWAR8(0x7F);
				Swar8 bit = (srcPixels | bit7) & SWAR8(0x80);
				Swar8 mask = bit | (bit - (bit >> 7));

				dstPixelsBlock ^= (dstPixelsBlock ^ srcPixels) & mask;

				swar8Write(&dstPixels[di], dstPixelsBlock);

				data += sizeof(Swar8);
				di += sizeof(Swar8);
			}
#else
			for (int tx = 24; tx > 0; --tx)
			{
				if (*data != 0)
					dstPixels[di] = *data;

				data++;
				di++;
			}
#endif
		}

		di += dstPitch - 12 * 24;
	}
}

// Draw row of 12 tiles from map with blending.
static void blitBackgroundRowBlend(VideoSurface *dst, int_fast16_t x, int_fast16_t y, Uint8 **map)
{
	assert(dst != NULL);
	assert(dst->pixels != NULL);
	assert(x >= 0 && x < 24);
	assert(y >= -28 && y < vga_height);

	Uint8 *dstPixels = dst->pixels;
	int dstPitch = dst->pitch;

	int_fast16_t ty = 0;
	int_fast16_t th = 28;

	if (y < 0)
	{
		ty = -y;
		y = 0;
	}
	else if (y > 184 - th)
	{
		th = 184 - y;
	}

	size_t di = y * dstPitch + x;

	for (; ty < th; ++ty)
	{
		for (int ti = 0; ti < 12; ++ti)
		{
			Uint8 *data = map[ti];

			if (data == NULL)
			{
				di += 24;
				continue;
			}

			data += ty * 24;

#if SWAR8_LANES > 2
			for (int tx = 24; tx > 0; tx -= sizeof(Swar8))
			{
				Swar8 dstPixelsBlock = swar8Read(&dstPixels[di]);
				Swar8 srcPixels = swar8Read(data);

				Swar8 bit7 = (srcPixels & SWAR8(0x7F)) + SWAR8(0x7F);
				Swar8 bit = (srcPixels | bit7) & SWAR8(0x80);
				Swar8 mask = bit | (bit - (bit >> 7));

				const Swar8 huesMask = SWAR8(0xF0);
				Swar8 hues = srcPixels & huesMask;
				const Swar8 valuesMask = SWAR8(0x0F);
				Swar8 values = srcPixels & valuesMask;
				values += dstPixelsBlock & valuesMask;
				values = (values >> 1) & valuesMask;
				srcPixels = hues | values;

				dstPixelsBlock ^= (dstPixelsBlock ^ srcPixels) & mask;

				swar8Write(&dstPixels[di], dstPixelsBlock);

				data += sizeof(Swar8);
				di += sizeof(Swar8);
			}
#else
			for (int tx = 24; tx > 0; --tx)
			{
				if (*data != 0)
				{
					Uint8 hue = *data & 0xF0;
					Uint8 value = *data & 0x0F;
					value += dstPixels[di] & 0x0F;
					dstPixels[di] = hue | (value >> 1);
				}

				data++;
				di++;
			}
#endif
		}

		di += dstPitch - 12 * 24;
	}
}

void draw_background_1(VideoSurface *surface)
{
	assert(surface != NULL);
	assert(surface->pixels != NULL);
	assert(surface->w == vga_width && surface->h >= vga_height);

	Uint8 **map = (Uint8 **)mapYPos + mapXbpPos - 12;

	for (int i = -1; i < 7; ++i)
	{
		blitBackground1Row(surface, mapXPos, (i * 28) + backPos, map);
		map += 14;
	}
}

void draw_background_2(VideoSurface *surface)
{
	assert(surface != NULL);
	assert(surface->pixels != NULL);
	assert(surface->w == vga_width && surface->h >= vga_height);

	if (map2YDelayMax > 1 && backMove2 < 2)
		backMove2 = (map2YDelay == 1) ? 1 : 0;

	if (background2 != 0)
	{
		int x = smoothies[1] ? mapXPos : mapX2Pos;
		Uint8 **map = (Uint8 **)mapY2Pos + (smoothies[1] ? mapXbpPos : mapX2bpPos) - 12;

		for (int i = -1; i < 7; ++i)
		{
			blitBackgroundRow(surface, x, (i * 28) + backPos2, map);
			map += 14;
		}
	}

	if (--map2YDelay == 0)
	{
		map2YDelay = map2YDelayMax;
		backPos2 += backMove2;

		if (backPos2 > 27)
		{
			backPos2 -= 28;
			mapY2--;
			mapY2Pos -= 14;
		}
	}
}

void draw_background_2_blend(VideoSurface *surface)
{
	assert(surface != NULL);
	assert(surface->pixels != NULL);
	assert(surface->w == vga_width && surface->h >= vga_height);

	if (map2YDelayMax > 1 && backMove2 < 2)
		backMove2 = (map2YDelay == 1) ? 1 : 0;

	Uint8 **map = (Uint8 **)mapY2Pos + mapX2bpPos - 12;

	for (int i = -1; i < 7; ++i)
	{
		blitBackgroundRowBlend(surface, mapX2Pos, (i * 28) + backPos2, map);
		map += 14;
	}

	if (--map2YDelay == 0)
	{
		map2YDelay = map2YDelayMax;
		backPos2 += backMove2;

		if (backPos2 > 27)
		{
			backPos2 -= 28;
			mapY2--;
			mapY2Pos -= 14;
		}
	}
}

void draw_background_3(VideoSurface *surface)
{
	assert(surface != NULL);
	assert(surface->pixels != NULL);
	assert(surface->w == vga_width && surface->h >= vga_height);

	backPos3 += backMove3;

	if (backPos3 > 27)
	{
		backPos3 -= 28;
		mapY3--;
		mapY3Pos -= 15;
	}

	Uint8 **map = (Uint8 **)mapY3Pos + mapX3bpPos - 12;

	for (int i = -1; i < 7; ++i)
	{
		blitBackgroundRow(surface, mapX3Pos, (i * 28) + backPos3, map);
		map += 15;
	}
}

static void filterScreenHue(VideoSurface *screen, Uint8 hue)
{
	Uint8 *screenPixels = screen->pixels;
	int screenPitch = screen->pitch;

	hue <<= 4;
	Swar8 hues = SWAR8(hue);

	size_t i = 24;

	for (int y = 184; y > 0; --y)
	{
		for (int x = 264; x > 0; x -= sizeof(Swar8))
		{
			const Swar8 valuesMask = SWAR8(0x0F);
			Swar8 values = swar8Read(&screenPixels[i]) & valuesMask;
			swar8Write(&screenPixels[i], hues | values);
			i += sizeof(Swar8);
		}

		i += screenPitch - 264;
	}
}

static void filterScreenValue(VideoSurface *screen, Sint8 brightness)
{
	Uint8 *screenPixels = screen->pixels;
	int screenPitch = screen->pitch;

	if (brightness == 0)
		return;

	size_t i = 24;

	if (brightness <= -0xF || brightness > 0x1E)
	{
		for (int y = 184; y > 0; --y)
		{
			for (int x = 264; x > 0; x -= sizeof(Swar8))
			{
				Swar8 pixels = swar8Read(&screenPixels[i]);
				const Swar8 huesMask = SWAR8(0xF0);
				Swar8 hues = pixels & huesMask;
				swar8Write(&screenPixels[i], hues);
				i += sizeof(Swar8);
			}

			i += screenPitch - 264;
		}
	}
	else if (brightness <= 0)
	{
		Swar8 addend = SWAR8((Uint8)(brightness + 0x10));

		for (int y = 184; y > 0; --y)
		{
			for (int x = 264; x > 0; x -= sizeof(Swar8))
			{
				Swar8 pixels = swar8Read(&screenPixels[i]);
				const Swar8 huesMask = SWAR8(0xF0);
				Swar8 hues = pixels & huesMask;
				const Swar8 valuesMask = SWAR8(0x0F);
				Swar8 values = pixels & valuesMask;

				Swar8 sum = values + addend;
				Swar8 bit = sum & SWAR8(0x10);
				Swar8 mask = bit - (bit >> 4);
				values = sum & mask;

				swar8Write(&screenPixels[i], hues | values);
				i += sizeof(Swar8);
			}

			i += screenPitch - 264;
		}
	}
	else if (brightness <= 0xF)
	{
		Swar8 addend = SWAR8((Uint8)brightness);

		for (int y = 184; y > 0; --y)
		{
			for (int x = 264; x > 0; x -= sizeof(Swar8))
			{
				Swar8 pixels = swar8Read(&screenPixels[i]);
				const Swar8 huesMask = SWAR8(0xF0);
				Swar8 hues = pixels & huesMask;
				const Swar8 valuesMask = SWAR8(0x0F);
				Swar8 values = pixels & valuesMask;

				Swar8 sum = values + addend;
				Swar8 bit = sum & SWAR8(0x10);
				Swar8 mask = bit - (bit >> 4);
				values = (sum & SWAR8(0x0F)) | mask;

				swar8Write(&screenPixels[i], hues | values);
				i += sizeof(Swar8);
			}

			i += screenPitch - 264;
		}
	}
	else
	{
		Swar8 addend = SWAR8((Uint8)(brightness - 0xF));

		for (int y = 184; y > 0; --y)
		{
			for (int x = 264; x > 0; x -= sizeof(Swar8))
			{
				Swar8 pixels = swar8Read(&screenPixels[i]);
				const Swar8 huesMask = SWAR8(0xF0);
				Swar8 hues = pixels & huesMask;
				const Swar8 valuesMask = SWAR8(0x0F);
				Swar8 values = pixels & valuesMask;

				Swar8 sum = values + addend;
				Swar8 bit = sum & SWAR8(0x10);
				Swar8 mask = bit - (bit >> 4);
				values = SWAR8(0x0F) & ~mask;

				swar8Write(&screenPixels[i], hues | values);
				i += sizeof(Swar8);
			}

			i += screenPitch - 264;
		}
	}
}

void JE_filterScreen(JE_shortint col, JE_shortint brightness)
{
	assert(VGAScreen != NULL);
	assert(VGAScreen->pixels != NULL);
	assert(VGAScreen->w == vga_width && VGAScreen->h >= vga_height);

	if (filterFade)
	{
		levelBrightness += levelBrightnessChg;

		if ((filterFadeStart && levelBrightness < -14) || levelBrightness > 14)
		{
			levelBrightnessChg = -levelBrightnessChg;
			filterFadeStart = false;
			levelFilter = levelFilterNew;
		}

		if (!filterFadeStart && levelBrightness == 0)
		{
			filterFade = false;
			levelBrightness = -99;
		}
	}

	if (col != -99 && filtrationAvail)
		filterScreenHue(VGAScreen, col);

	if (brightness != -99 && explosionTransparent)
		filterScreenValue(VGAScreen, brightness);
}

void JE_checkSmoothies(void)
{
	anySmoothies = (processorType > 2 && (smoothies[0] || smoothies[1])) ||
	               (processorType > 1 && (smoothies[2] || smoothies[3] || smoothies[4]));
}

void lava_filter(VideoSurface *dst, VideoSurface *src)
{
	assert(src != NULL && src->pixels != NULL);
	assert(dst != NULL && dst->pixels != NULL);
	assert(src->w == vga_width && src->h >= vga_height);
	assert(dst->w == vga_width && dst->h >= vga_height);

	Uint8 *srcPixels = src->pixels;
	int srcPitch = src->pitch;
	Uint8 *dstPixels = dst->pixels;
	int dstPitch = dst->pitch;

	unsigned int diw = vga_width * 185;
	size_t di = dstPitch * 185;
	size_t si = srcPitch * 185;

	for (int y = 185; y > 1; --y)
	{
		di -= dstPitch - vga_width;
		si -= srcPitch - vga_width;

		for (int x = vga_width; x > 0; x -= 8, diw -= 8)
		{
			int wavey = abs((int)((diw >> 9) & 0xF) - 8) - 1;

			for (int i = 8; i > 0; i -= sizeof(Swar8))
			{
				di -= sizeof(Swar8);
				si -= sizeof(Swar8);

				const Swar8 valuesMask = SWAR8(0x0F);
				Swar8 values = (swar8Read(&srcPixels[si + wavey]) & valuesMask) << 1;
				values += swar8Read(&dstPixels[di + wavey + dstPitch]) & valuesMask;
				values += swar8Read(&dstPixels[di + wavey - dstPitch]) & valuesMask;
				values = (values >> 2) & valuesMask;

				const Swar8 redHues = SWAR8(0x70);
				swar8Write(&dstPixels[di], redHues | values);
			}
		}
	}

	di -= dstPitch - vga_width;
	si -= srcPitch - vga_width;

	for (int x = vga_width; x > 0; x -= 8, diw -= 8)
	{
		int wavey = abs((int)((diw >> 9) & 0xF) - 8) - 1;
		assert(wavey > 0);

		for (int i = 8; i > 0; i -= sizeof(Swar8))
		{
			di -= sizeof(Swar8);
			si -= sizeof(Swar8);

			const Swar8 valuesMask = SWAR8(0x0F);
			Swar8 values = (swar8Read(&srcPixels[si + wavey]) & valuesMask) << 1;
			values += swar8Read(&dstPixels[di + wavey + dstPitch]) & valuesMask;
			values = (values >> 2) & valuesMask;

			const Swar8 hues = SWAR8(0x70);
			swar8Write(&dstPixels[di], hues | values);
		}
	}

	assert(diw == 0);
	assert(di == 0);
	assert(si == 0);
}

void water_filter(VideoSurface *dst, VideoSurface *src)
{
	assert(src != NULL && src->pixels != NULL);
	assert(dst != NULL && dst->pixels != NULL);
	assert(src->w == vga_width && src->h >= vga_height);
	assert(dst->w == vga_width && dst->h >= vga_height);

	Uint8 *srcPixels = src->pixels;
	int srcPitch = src->pitch;
	Uint8 *dstPixels = dst->pixels;
	int dstPitch = dst->pitch;

	Uint8 hue = smoothie_data[1] << 4;

#if SWAR8_LANES > 2
	Swar8 hues = SWAR8(hue);
#endif

	unsigned int diw = vga_width * 185;
	size_t di = dstPitch * 185;
	size_t si = srcPitch * 185;

	for (int y = 185; y > 0; --y)
	{
		di -= dstPitch - vga_width;
		si -= srcPitch - vga_width;

		for (int x = vga_width; x > 0; x -= 8, diw -= 8)
		{
			int wavey = abs((int)((diw >> 10) & 0x7) - 4) - 1;

#if SWAR8_LANES > 2
			for (int i = 8; i > 0; i -= sizeof(Swar8))
			{
				di -= sizeof(Swar8);
				si -= sizeof(Swar8);

				Swar8 srcBlock = swar8Read(&srcPixels[si]);

				Swar8 waterMask = srcBlock & SWAR8(0x30);
				waterMask = ((waterMask >> 5) | (waterMask >> 4)) & SWAR8(0x01);
				waterMask = (waterMask << 8) - waterMask;

				const Swar8 valuesMask = SWAR8(0x0F);
				Swar8 values = srcBlock & valuesMask;
				values += swar8Read(&dstPixels[di + wavey + dstPitch]) & valuesMask;
				values = (values >> 1) & valuesMask;

				Swar8 waterPixels = hues | values;
				Swar8 dstBlock = srcBlock ^ ((srcBlock ^ waterPixels) & waterMask);

				swar8Write(&dstPixels[di], dstBlock);
			}
#else
			for (int i = 8; i > 0; --i)
			{
				di--;
				si--;

				Uint8 srcPixel = srcPixels[si];

				if ((srcPixel & 0x30) == 0)
				{
					dstPixels[di] = srcPixel;
				}
				else
				{
					Uint8 value = srcPixel & 0x0F;
					value += dstPixels[di + wavey + dstPitch] & 0x0F;
					dstPixels[di] = hue | (value >> 1);
				}
			}
#endif
		}
	}

	assert(diw == 0);
	assert(di == 0);
	assert(si == 0);
}

void iced_blur_filter(VideoSurface *dst, VideoSurface *src)
{
	assert(src != NULL && src->pixels != NULL);
	assert(dst != NULL && dst->pixels != NULL);
	assert(src->w == vga_width && src->h >= vga_height);
	assert(dst->w == vga_width && dst->h >= vga_height);

	Uint8 *srcPixels = src->pixels;
	int srcPitch = src->pitch;
	Uint8 *dstPixels = dst->pixels;
	int dstPitch = dst->pitch;

	size_t di = dstPitch * 184;
	size_t si = srcPitch * 184;

	for (int y = 184; y > 0; --y)
	{
		di -= dstPitch - vga_width;
		si -= srcPitch - vga_width;

		for (int x = vga_width; x > 0; x -= 8)
		{
			for (int i = 8; i > 0; i -= sizeof(Swar8))
			{
				di -= sizeof(Swar8);
				si -= sizeof(Swar8);

				const Swar8 valuesMask = SWAR8(0x0F);
				Swar8 values = swar8Read(&srcPixels[si]) & valuesMask;
				values += swar8Read(&dstPixels[di]) & valuesMask;
				values = (values >> 1) & valuesMask;

				const Swar8 hues = SWAR8(0x80);
				swar8Write(&dstPixels[di], hues | values);
			}
		}
	}

	assert(di == 0);
	assert(si == 0);
}

void blur_filter(VideoSurface *dst, VideoSurface *src)
{
	assert(src != NULL && src->pixels != NULL);
	assert(dst != NULL && dst->pixels != NULL);
	assert(src->w == vga_width && src->h >= vga_height);
	assert(dst->w == vga_width && dst->h >= vga_height);

	Uint8 *srcPixels = src->pixels;
	int srcPitch = src->pitch;
	Uint8 *dstPixels = dst->pixels;
	int dstPitch = dst->pitch;

	size_t di = dstPitch * 184;
	size_t si = srcPitch * 184;

	for (int y = 184; y > 0; --y)
	{
		di -= dstPitch - vga_width;
		si -= srcPitch - vga_width;

		for (int x = vga_width; x > 0; x -= 8)
		{
			for (int i = 8; i > 0; i -= sizeof(Swar8))
			{
				di -= sizeof(Swar8);
				si -= sizeof(Swar8);

				Swar8 srcBlock = swar8Read(&srcPixels[si]);
				const Swar8 huesMask = SWAR8(0xF0);
				Swar8 hues = srcBlock & huesMask;
				const Swar8 valuesMask = SWAR8(0x0F);
				Swar8 values = srcBlock & valuesMask;
				values += swar8Read(&dstPixels[di]) & valuesMask;
				values = (values >> 1) & valuesMask;

				swar8Write(&dstPixels[di], hues | values);
			}
		}
	}

	assert(di == 0);
	assert(si == 0);
}

// Smoothie #6
void showHeadlight(VideoSurface *dst, VideoSurface *src, Sint16 playerX, Sint16 playerY)
{
	assert(src != NULL && src->pixels != NULL);
	assert(dst != NULL && dst->pixels != NULL);
	assert(src->w == vga_width && src->h >= vga_height);
	assert(dst->w == vga_width && dst->h >= vga_height);

	Uint8 *srcPixels = src->pixels;
	int srcPitch = src->pitch;
	Uint8 *dstPixels = dst->pixels;
	int dstPitch = dst->pitch;

	int lx = (playerX - 17) - (playerY + 12) + 1;
	int rx = (playerX - 17) + (playerY + 12);

	size_t di = 0;
	size_t si = 24;

	for (int y = 184; y > 0; --y)
	{
		int x = 264;

		if (lx <= rx + 1)
		{
			const int x1 = 264 - MAX(0, lx - 5);
			const int x2 = 264 - MAX(0, lx);
			const int x3 = 264 - MIN(rx, 264);
			const int x4 = 264 - MIN(rx + 5, 264);

			assert(x1 >= x2);
			assert(x2 >= 0 && x2 >= x3 - 1);
			assert(x3 >= x4);
			assert(x4 >= 0);

			lx++;
			rx--;

			const int x1r = (x1 + sizeof(Swar8) - 1) - (x1 + sizeof(Swar8) - 1) % sizeof(Swar8);

			for (; x > x1r; x -= sizeof(Swar8))
			{
				Swar8 srcBlock = swar8Read(&srcPixels[si]);
				const Swar8 huesMask = SWAR8(0xF0);
				Swar8 hues = srcBlock & huesMask;
				const Swar8 valuesMask = SWAR8(0x0F);
				Swar8 values = srcBlock & valuesMask;
				values = (values >> 2) & valuesMask;

				swar8Write(&dstPixels[di], hues | values);

				di += sizeof(Swar8);
				si += sizeof(Swar8);
			}

			for (; x > x1; --x)
			{
				Uint8 pixel = srcPixels[si];
				dstPixels[di] = (pixel & 0xF0) | ((pixel & 0x0F) >> 2);

				di++;
				si++;
			}

			for (; x > x2; --x)
			{
				int light = 3 * (6 - (x - x2));

				Uint8 pixel = srcPixels[si];
				Uint8 value = ((pixel & 0x0F) + light) >> 2;
				dstPixels[di] = (pixel & 0xF0) | value;

				di++;
				si++;
			}

			if (x2 > x3)
			{
				int w = x2 - x3;

				memcpy(&dstPixels[di], &srcPixels[si], w);

				di += w;
				si += w;
				x -= w;
			}

			for (; x > x4; --x)
			{
				int light = 3 * (x - x4);

				Uint8 pixel = srcPixels[si];
				Uint8 value = ((pixel & 0x0F) + light) >> 2;
				dstPixels[di] = (pixel & 0xF0) | value;

				di++;
				si++;
			}

			const int x4r = x4 - x4 % sizeof(Swar8);

			for (; x > x4r; --x)
			{
				Uint8 pixel = srcPixels[si];
				dstPixels[di] = (pixel & 0xF0) | ((pixel & 0x0F) >> 2);

				di++;
				si++;
			}
		}

		for (; x > 0; x -= sizeof(Swar8))
		{
			Swar8 srcBlock = swar8Read(&srcPixels[si]);
			const Swar8 huesMask = SWAR8(0xF0);
			Swar8 hues = srcBlock & huesMask;
			const Swar8 valuesMask = SWAR8(0x0F);
			Swar8 values = srcBlock & valuesMask;
			values = (values >> 2) & valuesMask;

			swar8Write(&dstPixels[di], hues | values);

			di += sizeof(Swar8);
			si += sizeof(Swar8);
		}

		assert(di % dstPitch == 264);
		assert(si % srcPitch == 264 + 24);

		di += dstPitch - 264;
		si += srcPitch - 264;
	}
}

// Smoothie #9
void showFlipped(VideoSurface *dst, VideoSurface *src)
{
	assert(src != NULL && src->pixels != NULL);
	assert(dst != NULL && dst->pixels != NULL);
	assert(src->w == vga_width && src->h >= vga_height);
	assert(dst->w == vga_width && dst->h >= vga_height);

	Uint8 *srcPixels = src->pixels;
	int srcPitch = src->pitch;
	Uint8 *dstPixels = dst->pixels;
	int dstPitch = dst->pitch;

	size_t di = dstPitch * 184;
	size_t si = 24;

	for (int y = 184; y > 0; --y)
	{
		di -= dstPitch;
		memcpy(&dstPixels[di], &srcPixels[si], 264);
		si += srcPitch;
	}
}

// Not smoothie #6 xor #9
void showNormal(VideoSurface *dst, VideoSurface *src)
{
	assert(src != NULL && src->pixels != NULL);
	assert(dst != NULL && dst->pixels != NULL);
	assert(src->w == vga_width && src->h >= vga_height);
	assert(dst->w == vga_width && dst->h >= vga_height);

	Uint8 *srcPixels = src->pixels;
	int srcPitch = src->pitch;
	Uint8 *dstPixels = dst->pixels;
	int dstPitch = dst->pitch;

	size_t di = 0;
	size_t si = 24;

	for (int y = 184; y > 0; --y)
	{
		memcpy(&dstPixels[di], &srcPixels[si], 264);
		di += dstPitch;
		si += srcPitch;
	}
}

/* Background Starfield */
#define STARFIELD_HUE 0x90

StarfieldStar starfield_stars[MAX_STARS];
int starfield_speed;

void initialize_starfield(void)
{
	for (int i = MAX_STARS - 1; i >= 0; --i)
	{
		starfield_stars[i].position = mt_rand() % 320 + mt_rand() % 200 * VGAScreen->pitch;
		starfield_stars[i].speed = mt_rand() % 3 + 2;
		starfield_stars[i].color = mt_rand() % 16 + STARFIELD_HUE;
	}
}

void update_and_draw_starfield(VideoSurface *surface, int move_speed)
{
	assert(surface != NULL);
	assert(surface->pixels != NULL);

	Uint8 *pixels = surface->pixels;

	for (int i = MAX_STARS - 1; i >= 0; --i)
	{
		StarfieldStar *star = &starfield_stars[i];

		star->position += (star->speed + move_speed) * surface->pitch;

		if (star->position < 177 * surface->pitch)
		{
			if (pixels[star->position] == 0)
				pixels[star->position] = star->color;

			if (star->color - 4 >= STARFIELD_HUE)
			{
				if (pixels[star->position + 1] == 0)
					pixels[star->position + 1] = star->color - 4;

				if (star->position > 0 && pixels[star->position - 1] == 0)
					pixels[star->position - 1] = star->color - 4;

				if (pixels[star->position + surface->pitch] == 0)
					pixels[star->position + surface->pitch] = star->color - 4;

				if (star->position >= surface->pitch && pixels[star->position - surface->pitch] == 0)
					pixels[star->position - surface->pitch] = star->color - 4;
			}
		}
	}
}
