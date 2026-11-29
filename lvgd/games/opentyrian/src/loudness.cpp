#include "loudness.h"

#include "file.h"
#include "lds_play.h"
#include "logging.h"
//#include "opl.h"

#include "vgd/Sound/AudioMixer.hpp"

#include <assert.h>
#include <math.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define OUTPUT_QUALITY 4
#define CHANNEL_COUNT 8
#define CHANNEL_VOLUME_LEVELS 8
#define PCM_CALLBACK_MAX_FRAMES 512

int audioSampleRate = 0;
unsigned int song_playing = 0;

bool audio_disabled = false;
bool music_disabled = false;
bool samples_disabled = false;

static bool music_stopped = true;
static vgd::AudioMixer* audioMixer = NULL;

static Uint8 musicVolume = 255;
static Uint8 sampleVolume = 255;

static const float volumeRange = 30.0f;
static Sint32 volumeFactorTable[256];

#define TO_FIXED(x) ((Sint32)((x) * (1 << 12)))
#define FIXED_TO_INT(x) ((Sint32)((x) >> 12))

static const int ldsUpdate2Rate = 139;

static int samplesPerLdsUpdate = 0;
static int samplesPerLdsUpdateFrac = 0;
static int samplesUntilLdsUpdate = 0;
static int samplesUntilLdsUpdateFrac = 0;

static long* songPositions = NULL;
static Uint16 songsCount = 0;

static pthread_mutex_t audioMutex;
static bool audioMutexInitialized = false;

static void load_song(unsigned int song_num);
static void ldsPcmCallback(void* context, int32_t* output, int frames, int channels);

void loudness_set_audio(vgd::AudioMixer* mixer, int sampleRate)
{
    audioMixer = mixer;
    audioSampleRate = sampleRate;
}

bool init_audio(void)
{
    if (audio_disabled)
        return false;

    if (audioMixer == NULL || audioSampleRate < 4000)
    {
        logError("Audio mixer or sample rate is not configured.");
        audio_disabled = true;
        return false;
    }

    if (pthread_mutex_init(&audioMutex, NULL) != 0)
    {
        logError("Failed to initialize audio mutex.");
        audio_disabled = true;
        return false;
    }

    audioMutexInitialized = true;

    samplesPerLdsUpdate = 2 * (audioSampleRate / ldsUpdate2Rate);
    samplesPerLdsUpdateFrac = 2 * (audioSampleRate % ldsUpdate2Rate);

    samplesUntilLdsUpdate = 0;
    samplesUntilLdsUpdateFrac = 0;

    volumeFactorTable[0] = 0;

    for (size_t i = 1; i < 256; ++i)
    {
        volumeFactorTable[i] =
            TO_FIXED(powf(10.0f,
                (255 - static_cast<int>(i)) *
                (-volumeRange / (20.0f * 255.0f))));
    }

    //opl_init();

    if (!audioMixer->SetPcmSourceCallback(ldsPcmCallback, NULL))
    {
        logError("Failed to attach OPL PCM source to audio mixer.");
        pthread_mutex_destroy(&audioMutex);
        audioMutexInitialized = false;
        audio_disabled = true;
        return false;
    }

    pthread_mutex_lock(&audioMutex);
    music_stopped = true;
    pthread_mutex_unlock(&audioMutex);

    audioMixer->Play();

    return true;
}

static void ldsPcmCallback(void* context, int32_t* output, int frames, int channels)
{
    (void)context;

    if (output == NULL || frames <= 0 || (channels != 1 && channels != 2))
        return;

    int16_t mono[PCM_CALLBACK_MAX_FRAMES];
    int remaining = frames;
    int outputOffset = 0;

    pthread_mutex_lock(&audioMutex);

    while (remaining > 0)
    {
        const int count = remaining > PCM_CALLBACK_MAX_FRAMES
            ? PCM_CALLBACK_MAX_FRAMES
            : remaining;

        if (!music_disabled && !music_stopped)
        {
            int generated = 0;

            while (generated < count)
            {
                if (samplesUntilLdsUpdate == 0)
                {
                    lds_update();

                    samplesUntilLdsUpdate += samplesPerLdsUpdate;
                    samplesUntilLdsUpdateFrac += samplesPerLdsUpdateFrac;

                    if (samplesUntilLdsUpdateFrac >= ldsUpdate2Rate)
                    {
                        ++samplesUntilLdsUpdate;
                        samplesUntilLdsUpdateFrac -= ldsUpdate2Rate;
                    }
                }

                int chunk = samplesUntilLdsUpdate;
                if (chunk > count - generated)
                    chunk = count - generated;

                //opl_update(mono + generated, chunk);

                generated += chunk;
                samplesUntilLdsUpdate -= chunk;
            }
        }
        else
        {
            memset(mono, 0, static_cast<size_t>(count) * sizeof(int16_t));
        }

        const Sint32 musicVolumeFactor = volumeFactorTable[musicVolume] * 2;

        for (int i = 0; i < count; ++i)
        {
            const int32_t sample =
                (static_cast<int32_t>(mono[i]) * musicVolumeFactor) >> 12;

            if (channels == 1)
            {
                output[outputOffset + i] = sample;
            }
            else
            {
                output[(outputOffset + i) * 2] = sample;
                output[(outputOffset + i) * 2 + 1] = sample;
            }
        }

        remaining -= count;
        outputOffset += count;
    }

    pthread_mutex_unlock(&audioMutex);
}

void deinit_audio(void)
{
    if (audio_disabled)
        return;

    /*
     * The Sound worker must already have been stopped by main before
     * deinit_audio() is called. This prevents a callback racing lds_free().
     */
    if (audioMixer != NULL)
        audioMixer->Pause();

    if (audioMutexInitialized)
    {
        pthread_mutex_lock(&audioMutex);
        music_stopped = true;
        pthread_mutex_unlock(&audioMutex);
    }

    memset(&samplesUntilLdsUpdate, 0, sizeof(samplesUntilLdsUpdate));
    memset(&samplesUntilLdsUpdateFrac, 0, sizeof(samplesUntilLdsUpdateFrac));

    lds_free();

    if (audioMutexInitialized)
    {
        pthread_mutex_destroy(&audioMutex);
        audioMutexInitialized = false;
    }

    audioMixer = NULL;
}

static void load_song(unsigned int song_num)
{
    const char* filename = "music.mus";

    File file = dataFileOpen(filename, "rb");

    if (file.error)
    {
        logFatal("Failed to open file '%s': %s", filename, fileGetError(&file));
        exit(EXIT_FAILURE);
    }

    static bool first = true;

    if (first)
    {
        first = false;

        songsCount = fileReadU16(&file);

        const size_t songPositionsCount = songsCount + 1;
        songPositions = static_cast<long*>(
            malloc(sizeof(*songPositions) * songPositionsCount));

        if (songPositions == NULL)
        {
            fileClose(&file);
            logFatal("Failed to allocate song position table.");
            exit(EXIT_FAILURE);
        }

        for (size_t i = 0; i < songsCount; ++i)
            songPositions[i] = fileReadU32(&file);

        songPositions[songsCount] = fileGetLength(&file);

        if (file.error)
            logError("Failed to read from file '%s': %s", filename, fileGetError(&file));
    }

    if (song_num >= songsCount)
    {
        logError("Attempted to load song %u, which does not exist.", song_num);
        fileClose(&file);
        return;
    }

    const long position = songPositions[song_num];
    const long endPosition = songPositions[song_num + 1];
    const size_t size = endPosition > position
        ? static_cast<size_t>(endPosition - position)
        : 0;

    fileSetPosition(&file, position);

    void* data = malloc(size);

    if (data == NULL && size != 0)
    {
        fileClose(&file);
        logError("Failed to allocate memory for song %u.", song_num);
        return;
    }

    fileReadExactly(&file, data, size);

    if (file.error)
        logError("Failed to read from file '%s': %s", filename, fileGetError(&file));

    fileClose(&file);

    if (!lds_load(data, size))
        logError("Failed to load song %u.", song_num);

    free(data);
}

void play_song(unsigned int song_num)
{
    if (audio_disabled || !audioMutexInitialized)
        return;

    pthread_mutex_lock(&audioMutex);
    music_stopped = true;
    pthread_mutex_unlock(&audioMutex);

    if (song_num != song_playing)
    {
        load_song(song_num);
        song_playing = song_num;
    }

    pthread_mutex_lock(&audioMutex);
    music_stopped = false;
    pthread_mutex_unlock(&audioMutex);
}

void restart_song(void)
{
    if (audio_disabled || !audioMutexInitialized)
        return;

    pthread_mutex_lock(&audioMutex);
    lds_rewind();
    music_stopped = false;
    pthread_mutex_unlock(&audioMutex);
}

void stop_song(void)
{
    if (audio_disabled || !audioMutexInitialized)
        return;

    pthread_mutex_lock(&audioMutex);
    music_stopped = true;
    pthread_mutex_unlock(&audioMutex);
}

void fade_song(void)
{
    if (audio_disabled || !audioMutexInitialized)
        return;

    pthread_mutex_lock(&audioMutex);
    lds_fade(1);
    pthread_mutex_unlock(&audioMutex);
}

void set_volume(Uint8 musicVolume_, Uint8 sampleVolume_)
{
    if (audio_disabled || !audioMutexInitialized)
        return;

    pthread_mutex_lock(&audioMutex);
    musicVolume = musicVolume_;
    sampleVolume = sampleVolume_;
    pthread_mutex_unlock(&audioMutex);
}

void multiSamplePlay(const Sint16* samples, size_t sampleCount, Uint8 chan, Uint8 vol)
{
    assert(chan < CHANNEL_COUNT);
    assert(vol < CHANNEL_VOLUME_LEVELS);

    if (audio_disabled || samples_disabled ||
        audioMixer == NULL || samples == NULL || sampleCount == 0)
    {
        return;
    }

    pthread_mutex_lock(&audioMutex);
    const Sint32 sampleVolumeFactor = volumeFactorTable[sampleVolume];
    pthread_mutex_unlock(&audioMutex);

    const Sint32 channelFactor =
        sampleVolumeFactor * (static_cast<Sint32>(vol) + 1) /
        CHANNEL_VOLUME_LEVELS;

    const int gain = static_cast<int>(
        (static_cast<int64_t>(channelFactor) * 32767) / 4096);

    audioMixer->PlaySample(
        chan,
        samples,
        sampleCount,
        audioSampleRate,
        gain,
        gain,
        false,
        false);
}