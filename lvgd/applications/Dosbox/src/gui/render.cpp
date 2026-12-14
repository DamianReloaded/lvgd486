/*
 *  Copyright (C) 2002-2010  The DOSBox Team
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111-1307, USA.
 */

/* $Id: render.cpp,v 1.60 2009-04-26 19:14:50 harekiet Exp $ */

#include <sys/types.h>
#include <assert.h>
#include <math.h>

#include "dosbox.h"
#include "video.h"
#include "render.h"
#include "setup.h"
#include "control.h"
#include "mapper.h"
#include "cross.h"
#include "hardware.h"
#include "support.h"

#include "render_scalers.h"

extern bool ForceMode13h;
bool ScaleToMode13h = true;

Render_t render;
ScalerLineHandler_t RENDER_DrawLine;

static bool DirectMode13h = false;
static bool DirectMode13hCapture = false;

static const Bit8u* DirectPendingSource = NULL;
static Bit8u* DirectPendingDestination = NULL;
static Bitu DirectPendingLines = 0;

static Bit8u* DirectBackBuffer = NULL;
static Bitu DirectBackBufferPitch = 0;
static Bitu Mode13hScaleOutputLine = 0;

static void RENDER_CallBack(GFX_CallBackFunctions_t function);

static void RENDER_DirectMode13hFlush(void)
{
    if (!DirectPendingLines)
        return;

    memcpy(
        DirectPendingDestination,
        DirectPendingSource,
        DirectPendingLines * 320);

    DirectPendingSource = NULL;
    DirectPendingDestination = NULL;
    DirectPendingLines = 0;
}

static void RENDER_DirectMode13hQueueCopy(
    const Bit8u* src,
    Bit8u* dst)
{
    if (DirectPendingLines &&
        src == DirectPendingSource + DirectPendingLines * 320 &&
        dst == DirectPendingDestination + DirectPendingLines * 320)
    {
        DirectPendingLines++;
        return;
    }

    RENDER_DirectMode13hFlush();

    DirectPendingSource = src;
    DirectPendingDestination = dst;
    DirectPendingLines = 1;
}

static void RENDER_DirectMode13hAdvanceLine(void)
{
    render.scale.cacheRead += render.scale.cachePitch;
    render.scale.inLine++;
    render.scale.outLine++;
}

static void RENDER_DirectMode13hCopyAllLineHandler(const void* s)
{
    Bit8u* dst =
        render.scale.outWrite +
        render.scale.outPitch * render.scale.outLine;

    if (s)
    {
        const Bit8u* src = (const Bit8u*)s;

        if (DirectMode13hCapture)
            memcpy(render.scale.cacheRead, src, 320);

        RENDER_DirectMode13hQueueCopy(src, dst);
    }
    else
    {
        RENDER_DirectMode13hFlush();
        memset(dst, 0, 320);

        if (DirectMode13hCapture)
            memset(render.scale.cacheRead, 0, 320);
    }

    RENDER_DirectMode13hAdvanceLine();
}

static void RENDER_DirectMode13hUpdateLineHandler(const void* s)
{
    if (s)
    {
        const Bit8u* src = (const Bit8u*)s;
        Bit8u* dst =
            render.scale.outWrite +
            render.scale.outPitch * render.scale.outLine;

        if (DirectMode13hCapture)
            memcpy(render.scale.cacheRead, src, 320);

        if (memcmp(src, dst, 320) != 0)
            RENDER_DirectMode13hQueueCopy(src, dst);
    }

    RENDER_DirectMode13hAdvanceLine();
}

static void RENDER_EmptyLineHandler(const void* src)
{
}

static void RENDER_DirectMode13hStartLineHandler(const void* s)
{
    if (!s)
    {
        RENDER_DirectMode13hAdvanceLine();
        return;
    }

    const Bit8u* src = (const Bit8u*)s;

    if (DirectMode13hCapture)
        memcpy(render.scale.cacheRead, src, 320);

    if (!DirectBackBuffer)
    {
        RENDER_DrawLine = RENDER_EmptyLineHandler;
        return;
    }

    Bit8u* dst =
        DirectBackBuffer +
        DirectBackBufferPitch * render.scale.outLine;

    if (memcmp(src, dst, 320) == 0)
    {
        RENDER_DirectMode13hAdvanceLine();
        return;
    }

    if (!GFX_StartUpdate(render.scale.outWrite, render.scale.outPitch))
    {
        RENDER_DirectMode13hAdvanceLine();
        RENDER_DrawLine = RENDER_EmptyLineHandler;
        return;
    }

    DirectBackBuffer = render.scale.outWrite;
    DirectBackBufferPitch = render.scale.outPitch;

    dst =
        render.scale.outWrite +
        render.scale.outPitch * render.scale.outLine;

    RENDER_DrawLine = RENDER_DirectMode13hUpdateLineHandler;
    RENDER_DirectMode13hQueueCopy(src, dst);
    RENDER_DirectMode13hAdvanceLine();
}

static void Check_Palette(void) {
	/* Clean up any previous changed palette data */
	if (render.pal.changed) {
		memset(render.pal.modified, 0, sizeof(render.pal.modified));
		render.pal.changed = false;
	}
	if (render.pal.first>render.pal.last) 
		return;
	Bitu i;
	switch (render.scale.outMode) {
	case scalerMode8:
		GFX_SetPalette(render.pal.first,render.pal.last-render.pal.first+1,(GFX_PalEntry *)&render.pal.rgb[render.pal.first]);
		break;
	case scalerMode15:
	case scalerMode16:
		for (i=render.pal.first;i<=render.pal.last;i++) {
			Bit8u r=render.pal.rgb[i].red;
			Bit8u g=render.pal.rgb[i].green;
			Bit8u b=render.pal.rgb[i].blue;
			Bit16u newPal = GFX_GetRGB(r,g,b);
			if (newPal != render.pal.lut.b16[i]) {
				render.pal.changed = true;
				render.pal.modified[i] = 1;
				render.pal.lut.b16[i] = newPal;
			}
		}
		break;
	case scalerMode32:
	default:
		for (i=render.pal.first;i<=render.pal.last;i++) {
			Bit8u r=render.pal.rgb[i].red;
			Bit8u g=render.pal.rgb[i].green;
			Bit8u b=render.pal.rgb[i].blue;
			Bit32u newPal = GFX_GetRGB(r,g,b);
			if (newPal != render.pal.lut.b32[i]) {
				render.pal.changed = true;
				render.pal.modified[i] = 1;
				render.pal.lut.b32[i] = newPal;
			}
		}
		break;
	}
	/* Setup pal index to startup values */
	render.pal.first=256;
	render.pal.last=0;
}

void RENDER_SetPal(Bit8u entry,Bit8u red,Bit8u green,Bit8u blue) {
	render.pal.rgb[entry].red=red;
	render.pal.rgb[entry].green=green;
	render.pal.rgb[entry].blue=blue;
	if (render.pal.first>entry) render.pal.first=entry;
	if (render.pal.last<entry) render.pal.last=entry;
}

static Bitu RENDER_Mode13hCropTop(void)
{
    return render.src.height > 200 ? render.src.height - 200 : 0;
}

static void RENDER_Mode13hAddLines(Bitu changed, Bitu count)
{
    if (!count)
        return;

    if ((Scaler_ChangedLineIndex & 1) == changed)
        Scaler_ChangedLines[Scaler_ChangedLineIndex] += count;
    else
        Scaler_ChangedLines[++Scaler_ChangedLineIndex] = count;

    render.scale.outWrite += render.scale.outPitch * count;
}

static void RENDER_Mode13hLineHandlerInternal(const void* s, bool redraw)
{
    const Bitu sourceY = render.scale.outLine;
    const Bitu cropTop = RENDER_Mode13hCropTop();
    Bit8u* cache = render.scale.cacheRead;
    const Bit8u* src = (const Bit8u*)s;

    render.scale.cacheRead += render.scale.cachePitch;

    if (sourceY < cropTop)
    {
        if (src)
        {
            for (Bitu x = 0; x < render.src.width; x++)
                cache[x] = src[x];
        }

        render.scale.outLine++;
        return;
    }

    if (!src)
    {
        Bitu scaleLines = Scaler_Aspect[render.scale.outLine++];
        RENDER_Mode13hAddLines(0, scaleLines);
        return;
    }

    Bit8u* dst = render.scale.outWrite;
    const Bitu visibleWidth = render.src.width < 320 ? render.src.width : 320;
    Bitu changed = 0;

    for (Bitu x = 0; x < render.src.width; x++)
    {
        const Bit8u pixel = src[x];
        const bool pixelChanged = pixel != cache[x];

        if (x < visibleWidth && (redraw || pixelChanged))
        {
            dst[x] = pixel;
            changed = 1;
        }

        cache[x] = pixel;
    }

    Bitu scaleLines = Scaler_Aspect[render.scale.outLine++];
    RENDER_Mode13hAddLines(changed, scaleLines);
}

static void RENDER_Mode13hLineHandler(const void* s)
{
    RENDER_Mode13hLineHandlerInternal(s, false);
}

static void RENDER_Mode13hRedrawLineHandler(const void* s)
{
    RENDER_Mode13hLineHandlerInternal(s, true);
}

static void RENDER_Mode13hClearCacheHandler(const void* s)
{
    RENDER_Mode13hLineHandlerInternal(s, true);
}

static void RENDER_StartLineHandler(const void* s)
{
    if (DirectMode13h)
    {
        RENDER_DirectMode13hStartLineHandler(s);
        return;
    }

    if (ForceMode13h && render.src.bpp == 8)
    {
        const Bitu sourceY = render.scale.outLine;
        const Bitu cropTop = RENDER_Mode13hCropTop();
        Bit8u* cache = render.scale.cacheRead;
        const Bit8u* src = (const Bit8u*)s;

        if (sourceY < cropTop)
        {
            if (src)
                memcpy(cache, src, render.src.width);

            render.scale.cacheRead += render.scale.cachePitch;
            render.scale.inLine++;
            render.scale.outLine++;
            return;
        }

        bool changed = false;
        const Bitu visibleWidth = render.src.width < 320 ? render.src.width : 320;

        if (src)
        {
            for (Bitu x = 0; x < visibleWidth; x++)
            {
                if (src[x] != cache[x])
                {
                    changed = true;
                    break;
                }
            }
        }

        if (changed)
        {
            if (!GFX_StartUpdate(render.scale.outWrite, render.scale.outPitch))
            {
                RENDER_DrawLine = RENDER_EmptyLineHandler;
                return;
            }

            render.scale.outWrite += render.scale.outPitch * Scaler_ChangedLines[0];
            RENDER_DrawLine = RENDER_Mode13hLineHandler;
            RENDER_DrawLine(s);
            return;
        }

        if (src)
            memcpy(cache, src, render.src.width);

        render.scale.cacheRead += render.scale.cachePitch;
        Scaler_ChangedLines[0] += Scaler_Aspect[sourceY];
        render.scale.inLine++;
        render.scale.outLine++;
        return;
    }

    if (s)
    {
        const Bitu* src = (const Bitu*)s;
        Bitu* cache = (Bitu*)render.scale.cacheRead;

        for (Bits x = render.src.start; x > 0;)
        {
            if (GCC_UNLIKELY(src[0] != cache[0]))
            {
                if (!GFX_StartUpdate(render.scale.outWrite, render.scale.outPitch))
                {
                    RENDER_DrawLine = RENDER_EmptyLineHandler;
                    return;
                }

                render.scale.outWrite += render.scale.outPitch * Scaler_ChangedLines[0];
                RENDER_DrawLine = render.scale.lineHandler;
                RENDER_DrawLine(s);
                return;
            }

            x--;
            src++;
            cache++;
        }
    }

    render.scale.cacheRead += render.scale.cachePitch;
    Scaler_ChangedLines[0] += Scaler_Aspect[render.scale.inLine];
    render.scale.inLine++;
    render.scale.outLine++;
}

static void RENDER_FinishLineHandler(const void * s) {
	if (s) {
		const Bitu *src = (Bitu*)s;
		Bitu *cache = (Bitu*)(render.scale.cacheRead);
		for (Bits x=render.src.start;x>0;) {
			cache[0] = src[0];
			x--; src++; cache++;
		}
	}
	render.scale.cacheRead += render.scale.cachePitch;
}

static void RENDER_Mode13hScaleLineHandlerInternal(const void* s, bool redraw);

static void RENDER_Mode13hScaleLineHandler(const void* s)
{
    RENDER_Mode13hScaleLineHandlerInternal(s, false);
}

static void RENDER_Mode13hScaleRedrawLineHandler(const void* s)
{
    RENDER_Mode13hScaleLineHandlerInternal(s, true);
}

static void RENDER_ClearCacheHandler(const void* s)
{
    if (DirectMode13h)
    {
        RENDER_DirectMode13hCopyAllLineHandler(s);
        return;
    }

    if (ForceMode13h && ScaleToMode13h && render.src.bpp == 8)
    {
        RENDER_Mode13hScaleRedrawLineHandler(s);
        return;
    }

    if (ForceMode13h && render.src.bpp == 8)
    {
        RENDER_Mode13hClearCacheHandler(s);
        return;
    }

    if (s)
    {
        const Bitu* src = (const Bitu*)s;
        Bitu* cache = (Bitu*)render.scale.cacheRead;

        for (Bits x = render.src.start; x > 0; x--)
        {
            cache[0] = ~src[0];
            src++;
            cache++;
        }
    }

    render.scale.lineHandler(s);
}

static Bitu RENDER_Mode13hScaleLineCount(Bitu sourceY)
{
    Bitu count = 0;

    while (Mode13hScaleOutputLine + count < 200 &&
           ((Mode13hScaleOutputLine + count) * render.src.height) / 200 == sourceY)
    {
        count++;
    }

    return count;
}

static bool RENDER_Mode13hScaleLineChanged(const Bit8u* src, const Bit8u* cache)
{
    const Bitu sourceWidth = render.src.width;

    for (Bitu x = 0; x < 320; x++)
    {
        const Bitu sourceX = (x * sourceWidth) / 320;
        const Bit8u pixel = src ? src[sourceX] : 0;

        if (pixel != cache[sourceX])
            return true;
    }

    return false;
}

static void RENDER_Mode13hScaleCacheLine(const Bit8u* src, Bit8u* cache)
{
    if (src)
        memcpy(cache, src, render.src.width);
    else
        memset(cache, 0, render.src.width);
}

static void RENDER_Mode13hScaleLineHandlerInternal(const void* s, bool redraw)
{
    const Bitu sourceY = render.scale.inLine;
    const Bitu outputCount = RENDER_Mode13hScaleLineCount(sourceY);
    const Bit8u* src = (const Bit8u*)s;
    Bit8u* cache = render.scale.cacheRead;

    if (outputCount)
    {
        const bool changed = redraw || RENDER_Mode13hScaleLineChanged(src, cache);

        if (changed)
        {
            for (Bitu row = 0; row < outputCount; row++)
            {
                Bit8u* dst = render.scale.outWrite;

                if (src)
                {
                    for (Bitu x = 0; x < 320; x++)
                    {
                        const Bitu sourceX = (x * render.src.width) / 320;
                        dst[x] = src[sourceX];
                    }
                }
                else
                {
                    memset(dst, 0, 320);
                }

                RENDER_Mode13hAddLines(1, 1);
                Mode13hScaleOutputLine++;
            }
        }
        else
        {
            RENDER_Mode13hAddLines(0, outputCount);
            Mode13hScaleOutputLine += outputCount;
        }
    }

    RENDER_Mode13hScaleCacheLine(src, cache);

    render.scale.cacheRead += render.scale.cachePitch;
    render.scale.inLine++;
    render.scale.outLine++;
}

static void RENDER_Mode13hScaleStartLineHandler(const void* s)
{
    const Bitu sourceY = render.scale.inLine;
    const Bitu outputCount = RENDER_Mode13hScaleLineCount(sourceY);
    const Bit8u* src = (const Bit8u*)s;
    Bit8u* cache = render.scale.cacheRead;

    if (outputCount && RENDER_Mode13hScaleLineChanged(src, cache))
    {
        if (!GFX_StartUpdate(render.scale.outWrite, render.scale.outPitch))
        {
            RENDER_DrawLine = RENDER_EmptyLineHandler;
            return;
        }

        /* All output rows processed so far were unchanged. */
        render.scale.outWrite += render.scale.outPitch * Mode13hScaleOutputLine;
        Scaler_ChangedLines[0] = Mode13hScaleOutputLine;

        RENDER_DrawLine = RENDER_Mode13hScaleLineHandler;
        RENDER_DrawLine(s);
        return;
    }

    RENDER_Mode13hScaleCacheLine(src, cache);

    if (outputCount)
    {
        Scaler_ChangedLines[0] += outputCount;
        Mode13hScaleOutputLine += outputCount;
    }

    render.scale.cacheRead += render.scale.cachePitch;
    render.scale.inLine++;
    render.scale.outLine++;
}

bool RENDER_StartUpdate(void)
{
    if (GCC_UNLIKELY(render.updating))
        return false;

    if (GCC_UNLIKELY(!render.active))
        return false;

    if (GCC_UNLIKELY(render.frameskip.count < render.frameskip.max))
    {
        render.frameskip.count++;
        return false;
    }

    render.frameskip.count = 0;

    if (render.scale.inMode == scalerMode8)
        Check_Palette();

    render.scale.inLine = 0;
    render.scale.outLine = 0;
    render.scale.cacheRead = (Bit8u*)&scalerSourceCache;
    render.scale.outWrite = 0;
    render.scale.outPitch = 0;

    Mode13hScaleOutputLine = 0;

    Scaler_ChangedLines[0] = 0;
    Scaler_ChangedLineIndex = 0;

    if (DirectMode13h)
    {
        DirectPendingSource = NULL;
        DirectPendingDestination = NULL;
        DirectPendingLines = 0;

        DirectMode13hCapture =
            (CaptureState & (CAPTURE_IMAGE | CAPTURE_VIDEO)) != 0;

        if (render.scale.clearCache)
        {
            if (!GFX_StartUpdate(render.scale.outWrite, render.scale.outPitch))
                return false;

            DirectBackBuffer = render.scale.outWrite;
            DirectBackBufferPitch = render.scale.outPitch;

            render.fullFrame = true;
            render.scale.clearCache = false;
            RENDER_DrawLine = RENDER_DirectMode13hCopyAllLineHandler;
        }
        else
        {
            RENDER_DrawLine = RENDER_DirectMode13hStartLineHandler;
            render.fullFrame = DirectMode13hCapture;
        }

        render.updating = true;
        return true;
    }

    if (GCC_UNLIKELY(render.scale.clearCache))
    {
        if (GCC_UNLIKELY(!GFX_StartUpdate(render.scale.outWrite, render.scale.outPitch)))
            return false;

        render.fullFrame = true;
        render.scale.clearCache = false;

        if (ForceMode13h && render.src.bpp == 8)
        {
            if (ScaleToMode13h)
                RENDER_DrawLine = RENDER_Mode13hScaleRedrawLineHandler;
            else
                RENDER_DrawLine = RENDER_Mode13hClearCacheHandler;
        }
        else
        {
            RENDER_DrawLine = RENDER_ClearCacheHandler;
        }
    }
    else
    {
        if (render.pal.changed)
        {
            if (GCC_UNLIKELY(!GFX_StartUpdate(render.scale.outWrite, render.scale.outPitch)))
                return false;

            if (ForceMode13h && render.src.bpp == 8)
            {
                if (ScaleToMode13h)
                    RENDER_DrawLine = RENDER_Mode13hScaleRedrawLineHandler;
                else
                    RENDER_DrawLine = RENDER_Mode13hRedrawLineHandler;
            }
            else
            {
                RENDER_DrawLine = render.scale.linePalHandler;
            }

            render.fullFrame = true;
        }
        else
        {
            if (ForceMode13h && ScaleToMode13h && render.src.bpp == 8)
                RENDER_DrawLine = RENDER_Mode13hScaleStartLineHandler;
            else
                RENDER_DrawLine = RENDER_StartLineHandler;

            if (GCC_UNLIKELY(CaptureState & (CAPTURE_IMAGE | CAPTURE_VIDEO)))
                render.fullFrame = true;
            else
                render.fullFrame = false;
        }
    }

    render.updating = true;
    return true;
}

static void RENDER_Halt( void ) {
	RENDER_DrawLine = RENDER_EmptyLineHandler;
	GFX_EndUpdate( 0 );
	render.updating=false;
	render.active=false;
}

extern Bitu PIC_Ticks;
void RENDER_EndUpdate( bool abort ) 
{
	if (GCC_UNLIKELY(!render.updating))
		return;

    if (DirectMode13h)
        RENDER_DirectMode13hFlush();

	RENDER_DrawLine = RENDER_EmptyLineHandler;
	if (GCC_UNLIKELY(CaptureState & (CAPTURE_IMAGE|CAPTURE_VIDEO))) {
		Bitu pitch, flags;
		flags = 0;
		if (render.src.dblw != render.src.dblh) {
			if (render.src.dblw) flags|=CAPTURE_FLAG_DBLW;
			if (render.src.dblh) flags|=CAPTURE_FLAG_DBLH;
		}
		float fps = render.src.fps;
		pitch = render.scale.cachePitch;
		if (render.frameskip.max)
			fps /= 1+render.frameskip.max;
		CAPTURE_AddImage( render.src.width, render.src.height, render.src.bpp, pitch,
			flags, fps, (Bit8u *)&scalerSourceCache, (Bit8u*)&render.pal.rgb );
	}
	if ( render.scale.outWrite ) {
		GFX_EndUpdate( abort? NULL : Scaler_ChangedLines );
		render.frameskip.hadSkip[render.frameskip.index] = 0;
	} else {
#if 0
		Bitu total = 0, i;
		render.frameskip.hadSkip[render.frameskip.index] = 1;
		for (i = 0;i<RENDER_SKIP_CACHE;i++) 
			total += render.frameskip.hadSkip[i];
		LOG_MSG( "Skipped frame %d %d", PIC_Ticks, (total * 100) / RENDER_SKIP_CACHE );
#endif
	}
	render.frameskip.index = (render.frameskip.index + 1) & (RENDER_SKIP_CACHE - 1);

    if (DirectMode13h)
        DirectMode13hCapture = false;

	render.updating=false;
}

static Bitu MakeAspectTable(Bitu skip,Bitu height,double scaley,Bitu miny) {
	Bitu i;
	double lines=0;
	Bitu linesadded=0;
	for (i=0;i<skip;i++)
		Scaler_Aspect[i] = 0;

	height += skip;
	for (i=skip;i<height;i++) {
		lines += scaley;
		if (lines >= miny) {
			Bitu templines = (Bitu)lines;
			lines -= templines;
			linesadded += templines;
			Scaler_Aspect[i] = templines;
		} else {
			Scaler_Aspect[i] = 0;
		}
	}
	return linesadded;
}

static void RENDER_Reset(void)
{
	DirectMode13h = false;
	DirectBackBuffer = NULL;
	DirectBackBufferPitch = 0;
	DirectPendingSource = NULL;
	DirectPendingDestination = NULL;
	DirectPendingLines = 0;
	DirectMode13hCapture = false;
	
    Bitu width = render.src.width;
    Bitu height = render.src.height;
    bool dblw = render.src.dblw;
    bool dblh = render.src.dblh;

    double gfx_scalew = 1.0;
    double gfx_scaleh = 1.0;

    Bitu gfx_flags, xscale, yscale;
    ScalerSimpleBlock_t* simpleBlock = &ScaleNormal1x;
    ScalerComplexBlock_t* complexBlock = 0;

    if (render.aspect && !ForceMode13h)
    {
        if (render.src.ratio > 1.0)
        {
            gfx_scalew = 1.0;
            gfx_scaleh = render.src.ratio;
        }
        else
        {
            gfx_scalew = 1.0 / render.src.ratio;
            gfx_scaleh = 1.0;
        }
    }

    /* Native 1x rendering is required for direct Mode 13h cropping. */
    gfx_flags = simpleBlock->gfxFlags;
    xscale = simpleBlock->xscale;
    yscale = simpleBlock->yscale;

    if (ForceMode13h && render.src.bpp != 8)
        E_Exit("VGD: Forced Mode 13h requires an 8-bit source");

    switch (render.src.bpp)
    {
        case 8:
            render.src.start = (render.src.width * 1) / sizeof(Bitu);

            if (gfx_flags & GFX_CAN_8)
                gfx_flags |= GFX_LOVE_8;
            else
                gfx_flags |= GFX_LOVE_32;
            break;

        case 15:
            render.src.start = (render.src.width * 2) / sizeof(Bitu);
            gfx_flags |= GFX_LOVE_15;
            gfx_flags = (gfx_flags & ~GFX_CAN_8) | GFX_RGBONLY;
            break;

        case 16:
            render.src.start = (render.src.width * 2) / sizeof(Bitu);
            gfx_flags |= GFX_LOVE_16;
            gfx_flags = (gfx_flags & ~GFX_CAN_8) | GFX_RGBONLY;
            break;

        case 32:
            render.src.start = (render.src.width * 4) / sizeof(Bitu);
            gfx_flags |= GFX_LOVE_32;
            gfx_flags = (gfx_flags & ~GFX_CAN_8) | GFX_RGBONLY;
            break;

        default:
            E_Exit("RENDER:Wrong source bpp %d", render.src.bpp);
    }

    gfx_flags = GFX_GetBestMode(gfx_flags);

    if (!gfx_flags)
        E_Exit("Failed to create a rendering output");

    width *= xscale;

    Bitu skip = 0;

    if (ForceMode13h && ScaleToMode13h && render.src.bpp == 8)
    {
        width = 320;
        height = 200;
    }
    else
    {
        width *= xscale;

        if (gfx_flags & GFX_SCALING)
        {
            height = MakeAspectTable(skip, render.src.height, yscale, yscale);
        }
        else
        {
            if ((gfx_flags & GFX_CAN_RANDOM) && gfx_scaleh > 1)
            {
                gfx_scaleh *= yscale;
                height = MakeAspectTable(skip, render.src.height, gfx_scaleh, yscale);
            }
            else
            {
                gfx_flags &= ~GFX_CAN_RANDOM;
                height = MakeAspectTable(skip, render.src.height, yscale, yscale);
            }
        }
    }

    LOG_MSG("RENDER: source=%lux%lu output=%lux%lu bpp=%lu dblw=%d dblh=%d",
        (unsigned long)render.src.width,
        (unsigned long)render.src.height,
        (unsigned long)width,
        (unsigned long)height,
        (unsigned long)render.src.bpp,
        dblw,
        dblh);

    gfx_flags = GFX_SetSize(width, height, gfx_flags, gfx_scalew, gfx_scaleh, &RENDER_CallBack);

    if (gfx_flags & GFX_CAN_8)
        render.scale.outMode = scalerMode8;
    else if (gfx_flags & GFX_CAN_15)
        render.scale.outMode = scalerMode15;
    else if (gfx_flags & GFX_CAN_16)
        render.scale.outMode = scalerMode16;
    else if (gfx_flags & GFX_CAN_32)
        render.scale.outMode = scalerMode32;
    else
        E_Exit("Failed to create a rendering output");

	if (render.scale.outMode == scalerMode8 &&
		render.src.width == 320 &&
		render.src.height == 200 &&
		render.src.bpp == 8 &&
		width == 320 &&
		height == 200)
	{
		DirectMode13h = true;

		LOG_MSG("RENDER: Using optimized direct Mode 13h renderer");
	}

    ScalerLineBlock_t* lineBlock;

    if (gfx_flags & GFX_HARDWARE)
    {
        render.scale.complexHandler = 0;
        lineBlock = &simpleBlock->Linear;
    }
    else
    {
        render.scale.complexHandler = 0;
        lineBlock = &simpleBlock->Random;
    }

    switch (render.src.bpp)
    {
        case 8:
            render.scale.lineHandler = (*lineBlock)[0][render.scale.outMode];
            render.scale.linePalHandler = (*lineBlock)[4][render.scale.outMode];
            render.scale.inMode = scalerMode8;
            render.scale.cachePitch = render.src.width;
            break;

        case 15:
            render.scale.lineHandler = (*lineBlock)[1][render.scale.outMode];
            render.scale.linePalHandler = 0;
            render.scale.inMode = scalerMode15;
            render.scale.cachePitch = render.src.width * 2;
            break;

        case 16:
            render.scale.lineHandler = (*lineBlock)[2][render.scale.outMode];
            render.scale.linePalHandler = 0;
            render.scale.inMode = scalerMode16;
            render.scale.cachePitch = render.src.width * 2;
            break;

        case 32:
            render.scale.lineHandler = (*lineBlock)[3][render.scale.outMode];
            render.scale.linePalHandler = 0;
            render.scale.inMode = scalerMode32;
            render.scale.cachePitch = render.src.width * 4;
            break;

        default:
            E_Exit("RENDER:Wrong source bpp %d", render.src.bpp);
    }

    render.scale.blocks = render.src.width / SCALER_BLOCKSIZE;
    render.scale.lastBlock = render.src.width % SCALER_BLOCKSIZE;
    render.scale.inHeight = render.src.height;

    render.pal.first = 0;
    render.pal.last = 255;
    render.pal.changed = false;
    memset(render.pal.modified, 0, sizeof(render.pal.modified));

    RENDER_DrawLine = RENDER_FinishLineHandler;
    render.scale.outWrite = 0;
    render.scale.clearCache = true;
    render.active = true;
}

static void RENDER_CallBack( GFX_CallBackFunctions_t function ) {
	if (function == GFX_CallBackStop) {
		RENDER_Halt( );	
		return;
	} else if (function == GFX_CallBackRedraw) {
		render.scale.clearCache = true;
		return;
	} else if ( function == GFX_CallBackReset) {
		GFX_EndUpdate( 0 );	
		RENDER_Reset();
	} else {
		E_Exit("Unhandled GFX_CallBackReset %d", function );
	}
}

void RENDER_SetSize(Bitu width, Bitu height, Bitu bpp, float fps, double ratio, bool dblw, bool dblh)
{
    LOG_MSG("RENDER_SetSize: requested=%lux%lu bpp=%lu dblw=%d dblh=%d ratio=%.3f",
        (unsigned long)width,
        (unsigned long)height,
        (unsigned long)bpp,
        dblw,
        dblh,
        ratio);

    RENDER_Halt();

    if (!width || !height || width > SCALER_MAXWIDTH || height > SCALER_MAXHEIGHT)
        return;

    if (ratio > 1)
    {
        double target = height * ratio + 0.1;
        ratio = target / height;
    }

    render.src.width = width;
    render.src.height = height;
    render.src.bpp = bpp;
    render.src.dblw = dblw;
    render.src.dblh = dblh;
    render.src.fps = fps;
    render.src.ratio = ratio;

    RENDER_Reset();
}

extern void GFX_SetTitle(Bit32s cycles, Bits frameskip,bool paused);
static void IncreaseFrameSkip(bool pressed) {
	if (!pressed)
		return;
	if (render.frameskip.max<10) render.frameskip.max++;
	LOG_MSG("Frame Skip at %d",render.frameskip.max);
	GFX_SetTitle(-1,render.frameskip.max,false);
}

static void DecreaseFrameSkip(bool pressed) {
	if (!pressed)
		return;
	if (render.frameskip.max>0) render.frameskip.max--;
	LOG_MSG("Frame Skip at %d",render.frameskip.max);
	GFX_SetTitle(-1,render.frameskip.max,false);
}
/* Disabled as I don't want to waste a keybind for that. Might be used in the future (Qbix)
static void ChangeScaler(bool pressed) {
	if (!pressed)
		return;
	render.scale.op = (scalerOperation)((int)render.scale.op+1);
	if((render.scale.op) >= scalerLast || render.scale.size == 1) {
		render.scale.op = (scalerOperation)0;
		if(++render.scale.size > 3)
			render.scale.size = 1;
	}
	RENDER_CallBack( GFX_CallBackReset );
} */

void RENDER_Init(Section * sec) {
	Section_prop * section=static_cast<Section_prop *>(sec);

	//For restarting the renderer.
	static bool running = false;
	bool aspect = render.aspect;
	Bitu scalersize = render.scale.size;
	bool scalerforced = render.scale.forced;
	scalerOperation_t scaleOp = render.scale.op;

	render.pal.first=256;
	render.pal.last=0;
	render.aspect=section->Get_bool("aspect");
	render.frameskip.max=section->Get_int("frameskip");
	render.frameskip.count=0;
	std::string cline;
	std::string scaler;
	//Check for commandline paramters and parse them through the configclass so they get checked against allowed values
	if (control->cmdline->FindString("-scaler",cline,false)) {
		section->HandleInputline(std::string("scaler=") + cline);
	} else if (control->cmdline->FindString("-forcescaler",cline,false)) {
		section->HandleInputline(std::string("scaler=") + cline + " forced");
	}
	   
	Prop_multival* prop = section->Get_multival("scaler");
	scaler = prop->GetSection()->Get_string("type");
	std::string f = prop->GetSection()->Get_string("force");
	render.scale.forced = false;
	if(f == "forced") render.scale.forced = true;
   
	if (scaler == "none") { render.scale.op = scalerOpNormal;render.scale.size = 1; }
	else if (scaler == "normal2x") { render.scale.op = scalerOpNormal;render.scale.size = 2; }
	else if (scaler == "normal3x") { render.scale.op = scalerOpNormal;render.scale.size = 3; }
#if RENDER_USE_ADVANCED_SCALERS>2
	else if (scaler == "advmame2x") { render.scale.op = scalerOpAdvMame;render.scale.size = 2; }
	else if (scaler == "advmame3x") { render.scale.op = scalerOpAdvMame;render.scale.size = 3; }
	else if (scaler == "advinterp2x") { render.scale.op = scalerOpAdvInterp;render.scale.size = 2; }
	else if (scaler == "advinterp3x") { render.scale.op = scalerOpAdvInterp;render.scale.size = 3; }
	else if (scaler == "hq2x") { render.scale.op = scalerOpHQ;render.scale.size = 2; }
	else if (scaler == "hq3x") { render.scale.op = scalerOpHQ;render.scale.size = 3; }
	else if (scaler == "2xsai") { render.scale.op = scalerOpSaI;render.scale.size = 2; }
	else if (scaler == "super2xsai") { render.scale.op = scalerOpSuperSaI;render.scale.size = 2; }
	else if (scaler == "supereagle") { render.scale.op = scalerOpSuperEagle;render.scale.size = 2; }
#endif
#if RENDER_USE_ADVANCED_SCALERS>0
	else if (scaler == "tv2x") { render.scale.op = scalerOpTV;render.scale.size = 2; }
	else if (scaler == "tv3x") { render.scale.op = scalerOpTV;render.scale.size = 3; }
	else if (scaler == "rgb2x"){ render.scale.op = scalerOpRGB;render.scale.size = 2; }
	else if (scaler == "rgb3x"){ render.scale.op = scalerOpRGB;render.scale.size = 3; }
	else if (scaler == "scan2x"){ render.scale.op = scalerOpScan;render.scale.size = 2; }
	else if (scaler == "scan3x"){ render.scale.op = scalerOpScan;render.scale.size = 3; }
#endif

	//If something changed that needs a ReInit
	// Only ReInit when there is a src.bpp (fixes crashes on startup and directly changing the scaler without a screen specified yet)
	if(running && render.src.bpp && ((render.aspect != aspect) || (render.scale.op != scaleOp) || 
				  (render.scale.size != scalersize) || (render.scale.forced != scalerforced) ||
				   render.scale.forced))
		RENDER_CallBack( GFX_CallBackReset );

	if(!running) render.updating=true;
	running = true;

	MAPPER_AddHandler(DecreaseFrameSkip,MK_f7,MMOD1,"decfskip","Dec Fskip");
	MAPPER_AddHandler(IncreaseFrameSkip,MK_f8,MMOD1,"incfskip","Inc Fskip");
	GFX_SetTitle(-1,render.frameskip.max,false);
}

