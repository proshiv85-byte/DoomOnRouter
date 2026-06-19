#ifndef __I_NET_STREAM_H__
#define __I_NET_STREAM_H__

#include "doomdef.h" 

void I_InitNetStream(void);
void I_SendNetFrame(const void* screen_buffer, int width, int height);
int I_ReadNetInput(int *pressed, unsigned char *key);
void I_ShutdownNetStream(void);
void I_UpdateNetPalette(const byte* palette);


void I_SendNetMusic(void *data, int len, int looping);
void I_SendNetMusicCommand(int cmd, int arg);

#endif