#ifndef LOUDNESS_H
#define LOUDNESS_H

#include "opentyr.h"

#ifdef __cplusplus
namespace vgd { class AudioMixer; class MidiPlayer; }
extern "C" {
void loudness_set_audio(vgd::AudioMixer* mixer, int sampleRate);
void loudness_set_midi_player(vgd::MidiPlayer* player);
#endif

extern int audioSampleRate;
extern unsigned int song_playing;
extern bool audio_disabled, music_disabled, samples_disabled;

bool init_audio(void);
void deinit_audio(void);

void play_song(unsigned int song_num);
void restart_song(void);
void stop_song(void);
void fade_song(void);

void set_volume(Uint8 musicVolume, Uint8 sampleVolume);

void multiSamplePlay(const Sint16* samples, size_t sampleCount, Uint8 chan, Uint8 vol);

#ifdef __cplusplus
}
#endif

#endif