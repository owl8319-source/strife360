// Strife 360: the Veteran Edition soundtrack from a music pack (xenon/i_musicpack.c), and what it needs of the sound
// mixer (xenon/i_sound.c).

#ifndef I_MUSICPACK360_H
#define I_MUSICPACK360_H

#include <stdint.h>

#include "doomtype.h"

// 1 for the soundtrack, 0 for the OPL; Options > 360 Settings, kept in crispy-strife.cfg as strife360_music_pack.
extern int music_pack_on;

// Reads strife-music.cfg beside the .xex; false if there's none.
boolean MP_Init(void);
// Whether there's a pack to play from.
boolean MP_Available(void);
// The pack's song for a music lump, or NULL if it has none (or the soundtrack is off).
void *MP_RegisterSong(void *data, int len);
boolean MP_PlaySong(void *handle, boolean looping);
void MP_StopSong(void);
boolean MP_IsPlaying(void);
void MP_SetPaused(boolean paused);
void MP_SetVolume(int volume);
// Adds the song into the mixer's 32-bit stereo mix; on the mixer's thread, its lock held.
void MP_Mix(int32_t *mix, int frames);

// The sound mixer's lock and rate (xenon/i_sound.c).
void I_LockSoundMixer(void);
void I_UnlockSoundMixer(void);
int I_SoundMixRate(void);

#endif
