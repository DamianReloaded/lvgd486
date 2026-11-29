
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
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 */

#include "nortsong.h"

#include "file.h"
#include "logging.h"
#include "loudness.h"
#include "vgd/Util/Clock.hpp"

#include <assert.h>
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

JE_word frameCountMax;

Sint16 *soundSamples[SOUND_COUNT] = { NULL };
size_t soundSampleCount[SOUND_COUNT] = { 0 };

JE_word tyrMusicVolume;
JE_word fxVolume;
const JE_word fxPlayVol = 4;
JE_word tempVolume;

static const uint32_t SourceSampleRate = 11025;
static const uint64_t FixedPointOne = 1ULL << 10;

static Uint16 frameSpeed = 0x4300;
static uint64_t framePeriod = ((uint64_t)0x4300 << 10) * 1000 * 88 * 3 / 315000000;
static uint64_t frameCountEnd = 0;
static uint64_t frameCount2End = 0;

static uint64_t GetClockTimeFixed(void)
{
    return vgd::Clock::GetTimeMilliseconds() << 10;
}

static void AdjustFrameEnd(uint64_t& frameEnd, JE_word frameCount)
{
    uint64_t now = GetClockTimeFixed();

    if (framePeriod == 0)
        framePeriod = 1;

    int64_t diff = (int64_t)(now - frameEnd);

    if (diff >= (int64_t)framePeriod)
        frameEnd = now - (uint64_t)diff % framePeriod;
    else if (diff <= -(int64_t)framePeriod)
        frameEnd = now + (uint64_t)(-diff) % framePeriod;

    frameEnd += (uint64_t)frameCount * framePeriod;
}

static Uint32 GetFrameTicks(uint64_t frameEnd)
{
    uint64_t now = GetClockTimeFixed();

    if (frameEnd <= now)
        return 0;

    uint64_t remaining = frameEnd - now;
    uint64_t ticks = (remaining + FixedPointOne / 2) >> 10;

    return ticks > UINT32_MAX ? UINT32_MAX : (Uint32)ticks;
}

void setFrameSpeed(Uint16 speed)
{
    frameSpeed = speed;
    framePeriod = ((uint64_t)speed << 10) * 1000 * 88 * 3 / 315000000;

    if (framePeriod == 0)
        framePeriod = 1;

    frameCountEnd = GetClockTimeFixed();
}

void setFrameCount(JE_word frameCount)
{
    AdjustFrameEnd(frameCountEnd, frameCount);
}

void setFrameCount2(JE_word frameCount2)
{
    AdjustFrameEnd(frameCount2End, frameCount2);
}

Uint32 getFrameCountTicks(void)
{
    return GetFrameTicks(frameCountEnd);
}

Uint32 getFrameCount2Ticks(void)
{
    return GetFrameTicks(frameCount2End);
}

void delayUntilElapsed(void)
{
    Uint32 milliseconds = getFrameCountTicks();

    if (milliseconds == 0)
        return;

    struct timespec delay;
    delay.tv_sec = milliseconds / 1000;
    delay.tv_nsec = (long)(milliseconds % 1000) * 1000000L;

    while (nanosleep(&delay, &delay) != 0 && errno == EINTR)
    {
    }
}

static bool ConvertSamples(const uint8_t *source, size_t sourceCount, Sint16 **destination, size_t *destinationCount)
{
    *destination = NULL;
    *destinationCount = 0;

    if (sourceCount == 0 || audioSampleRate <= 0)
        return false;

    uint64_t outputCount64 = ((uint64_t)sourceCount * (uint32_t)audioSampleRate + SourceSampleRate - 1) / SourceSampleRate;

    if (outputCount64 == 0 || outputCount64 > SIZE_MAX / sizeof(Sint16))
        return false;

    size_t outputCount = (size_t)outputCount64;
    Sint16 *output = (Sint16 *)malloc(outputCount * sizeof(Sint16));

    if (!output)
        return false;

    for (size_t i = 0; i < outputCount; ++i)
    {
        uint64_t position = (uint64_t)i * SourceSampleRate;
        size_t sourceIndex = (size_t)(position / (uint32_t)audioSampleRate);
        uint32_t fraction = (uint32_t)(position % (uint32_t)audioSampleRate);

        if (sourceIndex >= sourceCount)
            sourceIndex = sourceCount - 1;

        size_t nextIndex = sourceIndex + 1;

        if (nextIndex >= sourceCount)
            nextIndex = sourceIndex;

        int32_t sampleA = (int8_t)source[sourceIndex];
        int32_t sampleB = (int8_t)source[nextIndex];

        int64_t interpolated = (int64_t)sampleA * ((uint32_t)audioSampleRate - fraction) +
                               (int64_t)sampleB * fraction;

        output[i] = (Sint16)((interpolated / audioSampleRate) * 256);
    }

    *destination = output;
    *destinationCount = outputCount;

    return true;
}

static void loadSounds(size_t soundsOffset, size_t soundsCount, const char *filename, bool trim)
{
    File file = dataFileOpen(filename, "rb");

    if (file.error)
    {
        logFatal("Failed to open file '%s': %s", filename, fileGetError(&file));
        exit(EXIT_FAILURE);
    }

    Uint16 count = fileReadU16(&file);
    assert(count == soundsCount);
    count = MIN(count, soundsCount);

    size_t positionsCount = (size_t)count + 1;
    long *positions = (long *)malloc(sizeof(long) * positionsCount);

    if (!positions)
    {
        fileClose(&file);
        logFatal("Failed to allocate sound positions.");
        return;
    }

    for (size_t i = 0; i < count; ++i)
        positions[i] = (long)fileReadU32(&file);

    positions[count] = fileGetLength(&file);

    for (size_t i = 0; i < count; ++i)
    {
        long position = positions[i];
        long endPosition = positions[i + 1];

        size_t size = endPosition > position ? (size_t)(endPosition - position) : 0;

        if (trim)
            size = size >= 100 ? size - 100 : 0;

        if (size == 0)
            continue;

        uint8_t *source = (uint8_t *)malloc(size);

        if (!source)
        {
            logError("Failed to allocate sound data for '%s'.", filename);
            continue;
        }

        fileSetPosition(&file, position);
        fileReadExactly(&file, source, size);

        if (file.error)
        {
            free(source);
            break;
        }

        Sint16 *samples = NULL;
        size_t sampleCount = 0;

        if (ConvertSamples(source, size, &samples, &sampleCount))
        {
            size_t index = soundsOffset + i;

            free(soundSamples[index]);
            soundSamples[index] = samples;
            soundSampleCount[index] = sampleCount;
        }
        else
        {
            logError("Failed to convert sound %zu from '%s'.", i, filename);
        }

        free(source);
    }

    free(positions);

    if (file.error)
        logError("Failed to read from file '%s': %s", filename, fileGetError(&file));

    fileClose(&file);
}

void loadSndFile(bool xmas)
{
    for (size_t i = 0; i < COUNTOF(soundSamples); ++i)
    {
        free(soundSamples[i]);
        soundSamples[i] = NULL;
        soundSampleCount[i] = 0;
    }

    if (audioSampleRate <= 0)
    {
        logError("Invalid audio sample rate.");
        return;
    }

    loadSounds(0, SFX_COUNT, "tyrian.snd", false);
    loadSounds(SFX_COUNT, VOICE_COUNT, xmas ? "voicesc.snd" : "voices.snd", true);
}

void JE_playSampleNum(JE_byte samplenum)
{
    if (samplenum == 0 || samplenum > SOUND_COUNT)
        return;

    size_t index = samplenum - 1;

    if (soundSamples[index] && soundSampleCount[index])
        multiSamplePlay(soundSamples[index], soundSampleCount[index], 0, fxPlayVol);
}

void JE_changeVolume(JE_word *music, int music_delta, JE_word *sample, int sample_delta)
{
    int music_temp = (int)*music + music_delta;
    int sample_temp = (int)*sample + sample_delta;

    if (music_delta)
    {
        if (music_temp > 255)
        {
            music_temp = 255;
            JE_playSampleNum(S_CLINK);
        }
        else if (music_temp < 0)
        {
            music_temp = 0;
            JE_playSampleNum(S_CLINK);
        }
    }

    if (sample_delta)
    {
        if (sample_temp > 255)
        {
            sample_temp = 255;
            JE_playSampleNum(S_CLINK);
        }
        else if (sample_temp < 0)
        {
            sample_temp = 0;
            JE_playSampleNum(S_CLINK);
        }
    }

    *music = (JE_word)music_temp;
    *sample = (JE_word)sample_temp;

    set_volume(*music, *sample);
}
