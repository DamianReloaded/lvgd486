#ifndef ZELDA3_AUDIO_H_
#define ZELDA3_AUDIO_H_

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ZeldaAudioCallbacks
{
    void *userData;
    void (*OnMusicCommand)(void *userData, uint8 track);
    void (*OnApuWrite)(void *userData, uint8 port, uint8 value);
} ZeldaAudioCallbacks;

// Backend registration
void ZeldaAudioSetCallbacks(const ZeldaAudioCallbacks *callbacks);

// Music interface
bool ZeldaIsPlayingMusicTrack(uint8 track);
bool ZeldaIsPlayingMusicTrackWithBug(uint8 track);
void ZeldaPlayMsuAudioTrack(uint8 track);
bool ZeldaIsMusicPlaying(void);
uint8 ZeldaGetEntranceMusicTrack(int i);
void ZeldaEnableMsu(uint8 enable);

// Legacy audio interface
void ZeldaRenderAudio(int16 *audio_buffer, int samples, int channels);
void ZeldaDiscardUnusedAudioFrames(void);
void ZeldaRestoreMusicAfterLoad_Locked(bool is_reset);
void ZeldaSaveMusicStateToRam_Locked(void);
void ZeldaPushApuState(void);

// APU interface
void zelda_apu_write(uint32_t adr, uint8_t val);
uint8_t zelda_apu_read(uint32_t adr);
uint8_t zelda_read_apui00(void);

// SPC compatibility
void LoadSongBank(const uint8 *p);

#ifdef __cplusplus
}
#endif

#endif // ZELDA3_AUDIO_H_