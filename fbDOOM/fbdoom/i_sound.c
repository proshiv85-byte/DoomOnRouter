//
// Copyright(C) 1993-1996 Id Software, Inc.
// Copyright(C) 2005-2014 Simon Howard
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// DESCRIPTION:  none
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef ORIGCODE
#include "SDL_mixer.h"
#endif

#include "config.h"
#include "doomfeatures.h"
#include "doomtype.h"

#ifdef ORIGCODE
#include "gusconf.h"
#endif
#include "i_sound.h"
#include "i_video.h"
#include "m_argv.h"
#include "m_config.h"

int snd_samplerate = 44100;
int snd_cachesize = 64 * 1024 * 1024;
int snd_maxslicetime_ms = 28;
char *snd_musiccmd = "";

static sound_module_t *sound_module;
static music_module_t *music_module;

int snd_musicdevice = SNDDEVICE_SB;
int snd_sfxdevice = SNDDEVICE_SB;

extern void I_InitTimidityConfig(void);
extern sound_module_t sound_sdl_module;
extern sound_module_t sound_pcsound_module;
extern music_module_t music_sdl_module;
extern music_module_t music_opl_module;
extern int opl_io_port;
extern char *timidity_cfg_path;

typedef struct {
    void *data;
    int len;
} net_music_t;

static sound_module_t *sound_modules[] = {
#ifdef FEATURE_SOUND
    &sound_sdl_module,
    &sound_pcsound_module,
#endif
    NULL,
};

static music_module_t *music_modules[] = {
#ifdef FEATURE_SOUND
    &music_sdl_module,
    &music_opl_module,
#endif
    NULL,
};

static boolean SndDeviceInList(snddevice_t device, snddevice_t *list, int len)
{
    int i;
    for (i=0; i<len; ++i) {
        if (device == list[i]) return true;
    }
    return false;
}

static void InitSfxModule(boolean use_sfx_prefix)
{
    int i;
    sound_module = NULL;
    for (i=0; sound_modules[i] != NULL; ++i) {
        if (SndDeviceInList(snd_sfxdevice, sound_modules[i]->sound_devices, sound_modules[i]->num_sound_devices)) {
            if (sound_modules[i]->Init(use_sfx_prefix)) {
                sound_module = sound_modules[i];
                return;
            }
        }
    }
}

static void InitMusicModule(void)
{
    int i;
    music_module = NULL;
    for (i=0; music_modules[i] != NULL; ++i) {
        if (SndDeviceInList(snd_musicdevice, music_modules[i]->sound_devices, music_modules[i]->num_sound_devices)) {
            if (music_modules[i]->Init()) {
                music_module = music_modules[i];
                return;
            }
        }
    }
}

void I_InitSound(boolean use_sfx_prefix)
{  
    boolean nosound = M_CheckParm("-nosound") > 0;
    boolean nosfx = M_CheckParm("-nosfx") > 0;
    boolean nomusic = M_CheckParm("-nomusic") > 0;

    if (!nosound && !screensaver_mode) {
        if (!nomusic && (snd_musicdevice == SNDDEVICE_GENMIDI || snd_musicdevice == SNDDEVICE_GUS)) {
            I_InitTimidityConfig();
        }
        if (!nosfx) InitSfxModule(use_sfx_prefix);
        if (!nomusic) InitMusicModule();
    }
}

void I_ShutdownSound(void)
{
    if (sound_module != NULL) sound_module->Shutdown();
    if (music_module != NULL) music_module->Shutdown();
}

int I_GetSfxLumpNum(sfxinfo_t *sfxinfo)
{
    if (sound_module != NULL) {
        return sound_module->GetSfxLumpNum(sfxinfo);
    } else {
        extern int W_CheckNumForName(const char *name);
        char lumpname[12];
        snprintf(lumpname, sizeof(lumpname), "DS%s", sfxinfo->name);
        for (int i = 0; lumpname[i]; i++) {
            if (lumpname[i] >= 'a' && lumpname[i] <= 'z') lumpname[i] -= 32;
        }
        int lump = W_CheckNumForName(lumpname);
        if (lump < 0) {
            snprintf(lumpname, sizeof(lumpname), "%s", sfxinfo->name);
            for (int i = 0; lumpname[i]; i++) {
                if (lumpname[i] >= 'a' && lumpname[i] <= 'z') lumpname[i] -= 32;
            }
            lump = W_CheckNumForName(lumpname);
        }
        return lump;
    }
}

void I_UpdateSound(void)
{
    if (sound_module != NULL) sound_module->Update();
    if (music_module != NULL && music_module->Poll != NULL) music_module->Poll();
}

static void CheckVolumeSeparation(int *vol, int *sep)
{
    if (*sep < 0) *sep = 0; else if (*sep > 254) *sep = 254;
    if (*vol < 0) *vol = 0; else if (*vol > 127) *vol = 127;
}

void I_UpdateSoundParams(int channel, int vol, int sep)
{
    if (sound_module != NULL) {
        CheckVolumeSeparation(&vol, &sep);
        sound_module->UpdateSoundParams(channel, vol, sep);
    }
}

int I_StartSound(sfxinfo_t *sfxinfo, int channel, int vol, int sep)
{
    extern void I_SendNetSoundLump(int channel, int vol, int sep, int lumpnum);
    if (sfxinfo && sfxinfo->lumpnum > 0) {
        I_SendNetSoundLump(channel, vol, sep, sfxinfo->lumpnum);
    }
    if (sound_module != NULL) {
        CheckVolumeSeparation(&vol, &sep);
        return sound_module->StartSound(sfxinfo, channel, vol, sep);
    }
    return channel;
}

void I_StopSound(int channel)
{
    if (sound_module != NULL) sound_module->StopSound(channel);
}

boolean I_SoundIsPlaying(int channel)
{
    if (sound_module != NULL) return sound_module->SoundIsPlaying(channel);
    return false;
}

void I_PrecacheSounds(sfxinfo_t *sounds, int num_sounds)
{
    if (sound_module != NULL && sound_module->CacheSounds != NULL) {
	sound_module->CacheSounds(sounds, num_sounds);
    }
}

void I_InitMusic(void) {}
void I_ShutdownMusic(void) {}

void *I_RegisterSong(void *data, int len)
{
    if (music_module != NULL) return music_module->RegisterSong(data, len);

    net_music_t *handle = malloc(sizeof(net_music_t));
    if (handle) {
        handle->data = malloc(len);
        if (handle->data) memcpy(handle->data, data, len);
        handle->len = len;
    }
    return handle;
}

void I_UnRegisterSong(void *handle)
{
    if (music_module != NULL) {
        music_module->UnRegisterSong(handle);
        return;
    }
    if (handle) {
        net_music_t *h = (net_music_t *)handle;
        if (h->data) free(h->data);
        free(h);
    }
}

void I_PlaySong(void *handle, boolean looping)
{
    if (music_module != NULL) {
        music_module->PlaySong(handle, looping);
        return;
    }
    if (handle) {
        net_music_t *h = (net_music_t *)handle;
        extern void I_SendNetMusic(void *data, int len, int looping);
        I_SendNetMusic(h->data, h->len, looping ? 1 : 0);
    }
}

void I_StopSong(void)
{
    if (music_module != NULL) { music_module->StopSong(); return; }
    extern void I_SendNetMusicCommand(int cmd, int arg);
    I_SendNetMusicCommand(1, 0); 
}

void I_PauseSong(void)
{
    if (music_module != NULL) { music_module->PauseMusic(); return; }
    extern void I_SendNetMusicCommand(int cmd, int arg);
    I_SendNetMusicCommand(2, 0); 
}

void I_ResumeSong(void)
{
    if (music_module != NULL) { music_module->ResumeMusic(); return; }
    extern void I_SendNetMusicCommand(int cmd, int arg);
    I_SendNetMusicCommand(3, 0); 
}

void I_SetMusicVolume(int volume)
{
    if (music_module != NULL) { music_module->SetMusicVolume(volume); return; }
    extern void I_SendNetMusicCommand(int cmd, int arg);
    I_SendNetMusicCommand(4, volume); 
}

boolean I_MusicIsPlaying(void)
{
    if (music_module != NULL) return music_module->MusicIsPlaying();
    return false;
}

void I_BindSoundVariables(void) {}