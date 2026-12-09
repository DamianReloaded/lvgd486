#include <stdio.h>
#include <string.h>

#include "audio.h"
#include "zelda_rtl.h"
#include "variables.h"
#include "features.h"
#include "../snes/snes_regs.h"
#include "assets.h"

static ZeldaAudioCallbacks m_Callbacks;

// -----------------------------------------------------------------------------
// Backend registration
// -----------------------------------------------------------------------------

void ZeldaAudioSetCallbacks(const ZeldaAudioCallbacks *callbacks)
{
    if (callbacks)
        m_Callbacks = *callbacks;
    else
        memset(&m_Callbacks, 0, sizeof(m_Callbacks));
}

// -----------------------------------------------------------------------------
// Music queries
// -----------------------------------------------------------------------------

bool ZeldaIsPlayingMusicTrack(uint8 track)
{
    return track == music_unk1;
}

bool ZeldaIsPlayingMusicTrackWithBug(uint8 track)
{
    return track == ((enhanced_features0 & kFeatures0_MiscBugFixes) ? music_unk1 : last_music_control);
}

uint8 ZeldaGetEntranceMusicTrack(int i)
{
    return kEntranceData_musicTrack[i];
}

bool ZeldaIsMusicPlaying(void)
{
    return music_unk1 != 0;
}

// -----------------------------------------------------------------------------
// Music commands
// -----------------------------------------------------------------------------

void ZeldaPlayMsuAudioTrack(uint8 track)
{
    if (track < 0xF0)
    {
        fprintf(stderr, "[AUDIO] MUSIC track=%u (0x%02X)\n", track, track);
    }
    else
    {
        switch (track)
        {
        case 0xF0:
            fprintf(stderr, "[AUDIO] MUSIC pause\n");
            break;
        case 0xF1:
            fprintf(stderr, "[AUDIO] MUSIC volume transition: mute\n");
            break;
        case 0xF2:
            fprintf(stderr, "[AUDIO] MUSIC volume transition: 25%%\n");
            break;
        case 0xF3:
            fprintf(stderr, "[AUDIO] MUSIC volume transition: full\n");
            break;
        default:
            fprintf(stderr, "[AUDIO] MUSIC control=0x%02X\n", track);
            break;
        }
    }

    if (m_Callbacks.OnMusicCommand)
        m_Callbacks.OnMusicCommand(m_Callbacks.userData, track);
}

// -----------------------------------------------------------------------------
// APU command interception
// -----------------------------------------------------------------------------

void zelda_apu_write(uint32_t adr, uint8_t val)
{
    uint8 port = (uint8)(adr & 3);

    if (val) fprintf(stderr, "[AUDIO] APU write port=%u value=0x%02X (%u)\n", port, val, val);

    if (m_Callbacks.OnApuWrite)
        m_Callbacks.OnApuWrite(m_Callbacks.userData, port, val);
}

uint8_t zelda_apu_read(uint32_t adr)
{
    (void)adr;
    return 0;
}

uint8_t zelda_read_apui00(void)
{
    return g_ram[kRam_APUI00];
}

// -----------------------------------------------------------------------------
// Legacy audio frame interface
// -----------------------------------------------------------------------------

void ZeldaPushApuState(void)
{
}

void ZeldaDiscardUnusedAudioFrames(void)
{
}

void ZeldaRenderAudio(int16 *audio_buffer, int samples, int channels)
{
    if (audio_buffer && samples > 0 && channels > 0)
        memset(audio_buffer, 0, (size_t)samples * channels * sizeof(int16));
}

// -----------------------------------------------------------------------------
// Save/load compatibility
// -----------------------------------------------------------------------------

void ZeldaRestoreMusicAfterLoad_Locked(bool is_reset)
{
    (void)is_reset;
}

void ZeldaSaveMusicStateToRam_Locked(void)
{
}

// -----------------------------------------------------------------------------
// Audio initialization compatibility
// -----------------------------------------------------------------------------

void ZeldaEnableMsu(uint8 enable)
{
    fprintf(stderr, "[AUDIO] MSU audio disabled (requested flags=0x%02X)\n", enable);
}

void LoadSongBank(const uint8 *p)
{
    (void)p;
    fprintf(stderr, "[AUDIO] Ignoring SPC song bank upload\n");
}