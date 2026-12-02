
#include "loudness.h"

#include "file.h"
#include "logging.h"

#include "vgd/Sound/AudioMixer.hpp"
#include "vgd/Sound/MidiPlayer.hpp"
#include "vgd/Sound/MidiSong.hpp"
#include "vgd/Sound/LdsFile.hpp"

#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define OUTPUT_QUALITY 4
#define CHANNEL_COUNT 8
#define CHANNEL_VOLUME_LEVELS 8
#define PCM_CALLBACK_MAX_FRAMES 512

static const int ldsUpdate2Rate = 139;
static const float volumeRange = 30.0f;

static vgd::MidiSong currentSong;
static bool songLoaded = false;

int audioSampleRate = 0;
unsigned int song_playing = 0;

bool audio_disabled = false;
bool music_disabled = false;
bool samples_disabled = false;

static bool music_stopped = true;
static vgd::AudioMixer* audioMixer = NULL;
static vgd::MidiPlayer* midiPlayer = NULL;

static Uint8 musicVolume = 255;
static Uint8 sampleVolume = 255;

static Sint32 volumeFactorTable[256];

static int samplesPerLdsUpdate = 0;
static int samplesPerLdsUpdateFrac = 0;
static int samplesUntilLdsUpdate = 0;
static int samplesUntilLdsUpdateFrac = 0;

static long* songPositions = NULL;
static Uint16 songsCount = 0;

static bool load_song(unsigned int songNum);
static bool load_song_positions(File* file);
static void initialize_volume_table(void);
static void reset_lds_timing(void);
static void setMusicVolume(Uint8 volume);

#define TO_FIXED(x) ((Sint32)((x) * (1 << 12)))
#define FIXED_TO_INT(x) ((Sint32)((x) >> 12))

void loudness_set_audio(vgd::AudioMixer* mixer, int sampleRate)
{
    audioMixer = mixer;
    audioSampleRate = sampleRate;
}

void loudness_set_midi_player(vgd::MidiPlayer* player)
{
    midiPlayer = player;
    setMusicVolume(musicVolume);
}

void setMusicVolume(Uint8 volume)
{
    musicVolume = volume;

    if (midiPlayer != NULL && midiPlayer->GetMidi() != NULL)
    {
        const int midiVolume =
            (static_cast<unsigned int>(volume) * 127U) / 255U;

        midiPlayer->GetMidi()->SetMasterVolume(midiVolume);
    }
}

static void initialize_volume_table(void)
{
    volumeFactorTable[0] = 0;

    for (size_t i = 1; i < 256; ++i)
    {
        volumeFactorTable[i] =
            TO_FIXED(powf(10.0f,
                (255 - static_cast<int>(i)) *
                (-volumeRange / (20.0f * 255.0f))));
    }
}

static void reset_lds_timing(void)
{
    samplesUntilLdsUpdate = 0;
    samplesUntilLdsUpdateFrac = 0;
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

    samplesPerLdsUpdate = 2 * (audioSampleRate / ldsUpdate2Rate);
    samplesPerLdsUpdateFrac = 2 * (audioSampleRate % ldsUpdate2Rate);

    reset_lds_timing();
    initialize_volume_table();

    //opl_init();

    music_stopped = true;
    audioMixer->Play();

    return true;
}

void deinit_audio(void)
{
    /*
     * The Sound worker must already have been stopped by main before
     * deinit_audio() is called.
     */

    if (audioMixer != NULL)
        audioMixer->Pause();

    music_stopped = true;

    if (midiPlayer != NULL)
        midiPlayer->Stop();

    reset_lds_timing();

    //lds_free();

    currentSong.Clear();
    songLoaded = false;

    free(songPositions);
    songPositions = NULL;
    songsCount = 0;

    audioMixer = NULL;
}

static bool load_song_positions(File* file)
{
    songsCount = fileReadU16(file);

    if (file->error)
    {
        logError("Failed to read song count from music.mus.");
        return false;
    }

    const size_t count = static_cast<size_t>(songsCount) + 1;

    songPositions = static_cast<long*>(
        malloc(sizeof(*songPositions) * count));

    if (songPositions == NULL)
    {
        logFatal("Failed to allocate song position table.");
        return false;
    }

    for (size_t i = 0; i < songsCount; ++i)
        songPositions[i] = static_cast<long>(fileReadU32(file));

    songPositions[songsCount] = fileGetLength(file);

    if (file->error)
    {
        logError("Failed to read song position table from music.mus: %s",
            fileGetError(file));

        free(songPositions);
        songPositions = NULL;
        songsCount = 0;
        return false;
    }

    return true;
}

static bool load_song(unsigned int songNum)
{
    const char* filename = "music.mus";
    File file = dataFileOpen(filename, "rb");

    if (file.error)
    {
        logFatal("Failed to open file '%s': %s", filename, fileGetError(&file));
        return false;
    }

    if (songPositions == NULL && !load_song_positions(&file))
    {
        fileClose(&file);
        return false;
    }

    if (songNum >= songsCount)
    {
        logError("Attempted to load song %u, which does not exist.", songNum);
        fileClose(&file);
        return false;
    }

    const long position = songPositions[songNum];
    const long endPosition = songPositions[songNum + 1];
    const long fileLength = fileGetLength(&file);

    if (position < 0 || endPosition <= position || endPosition > fileLength)
    {
        logError("Invalid data range for song %u.", songNum);
        fileClose(&file);
        return false;
    }

    const size_t size = static_cast<size_t>(endPosition - position);

    fileSetPosition(&file, position);

    void* data = malloc(size);

    if (data == NULL)
    {
        logError("Failed to allocate memory for song %u.", songNum);
        fileClose(&file);
        return false;
    }

    fileReadExactly(&file, data, size);

    if (file.error)
    {
        logError("Failed to read song %u from '%s': %s",
            songNum, filename, fileGetError(&file));

        free(data);
        fileClose(&file);
        return false;
    }

    fileClose(&file);

    vgd::LdsFile converter;
    currentSong.Clear();

    const bool converted = converter.Load(
        data, static_cast<unsigned int>(size), currentSong);

    free(data);

    if (!converted)
    {
        logError("Failed to convert song %u: %s",
            songNum, converter.GetError());

        currentSong.Clear();
        return false;
    }

    currentSong.SetLooping(true);
    songLoaded = true;

    return true;
}

void play_song(unsigned int songNum)
{
    if (audio_disabled || midiPlayer == NULL)
        return;

    // The current song is already playing. Do not restart it.
    if (songLoaded && songNum == song_playing && !music_stopped)
        return;

    if (!songLoaded || songNum != song_playing)
    {
        music_stopped = true;
        midiPlayer->Stop();

        songLoaded = false;
        currentSong.Clear();

        if (!load_song(songNum))
            return;

        song_playing = songNum;
    }
    else
    {
        // The same song was stopped. MidiPlayer::Stop() may have
        // discarded its playback position, so this currently restarts it.
        midiPlayer->Stop();
    }

    setMusicVolume(musicVolume);

    if (!midiPlayer->Play(currentSong))
    {
        logError("Failed to start MIDI playback for song %u.", songNum);
        songLoaded = false;
        return;
    }

    music_stopped = false;
}

void restart_song(void)
{
    if (audio_disabled || music_disabled || midiPlayer == NULL)
        return;

    //lds_rewind();

    if (!songLoaded)
        return;

    music_stopped = true;
    midiPlayer->Stop();

    if (!midiPlayer->Play(currentSong))
    {
        logError("Failed to restart MIDI playback.");
        return;
    }

    music_stopped = false;
}

void stop_song(void)
{
    if (audio_disabled)
        return;

    music_stopped = true;

    if (midiPlayer != NULL)
        midiPlayer->Stop();
}

void fade_song(void)
{
    if (audio_disabled)
        return;

    //lds_fade(1);

    /*
     * MIDI playback currently has no equivalent tracker fade.
     * Leave playback running until a MIDI fade operation is added.
     */
}

void set_volume(Uint8 musicVolume_, Uint8 sampleVolume_)
{
    if (audio_disabled)
        return;

    setMusicVolume(musicVolume_);
    sampleVolume = sampleVolume_;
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

    const Sint32 sampleVolumeFactor = volumeFactorTable[sampleVolume];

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
