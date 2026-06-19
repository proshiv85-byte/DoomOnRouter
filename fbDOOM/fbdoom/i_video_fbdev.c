// Emacs style mode select   -*- C++ -*- 
//-----------------------------------------------------------------------------
//
// Copyright (C) 1993-1996 by id Software, Inc.
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
//
//-----------------------------------------------------------------------------

#include "config.h"
#include "v_video.h"
#include "m_argv.h"
#include "d_event.h"
#include "d_main.h"
#include "i_video.h"
#include "z_zone.h"

#include "tables.h"
#include "doomkeys.h"


#include "i_net_stream.h"

#include <stdbool.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>

#include <stdarg.h>
#include <sys/time.h>
#include <sys/types.h>

int fb_scaling = 1;
int usemouse = 0;

struct color {
    uint32_t b:8;
    uint32_t g:8;
    uint32_t r:8;
    uint32_t a:8;
};

static struct color colors[256];

byte *I_VideoBuffer = NULL;
byte *I_VideoBuffer_FB = NULL;

int fd_fb = -1;
int X_width;
int X_height;

boolean screensaver_mode = false;
boolean screenvisible;

float mouse_acceleration = 2.0;
int mouse_threshold = 10;
int usegamma = 0;

typedef struct {
    byte r;
    byte g;
    byte b;
} col_t;

static uint16_t rgb565_palette[256];

void I_InitGraphics (void)
{
    printf("\033[2J\033[H"); 
    printf("I_InitGraphics: Initializing Headless Network Doom Stream Mode...\n");
    printf("I_InitGraphics: DOOM screen size: w x h: %d x %d\n", SCREENWIDTH, SCREENHEIGHT);

    I_VideoBuffer = (byte*)Z_Malloc (SCREENWIDTH * SCREENHEIGHT, PU_STATIC, NULL);
    screenvisible = true;


    I_InitNetStream();
}

void I_ShutdownGraphics (void)
{

    I_ShutdownNetStream();
    
    if (I_VideoBuffer) {
        Z_Free (I_VideoBuffer);
    }
    printf("Doom Network Shutdown.\n");
}

void I_StartFrame (void) {}

__attribute__ ((weak)) void I_GetEvent (void) {}

__attribute__ ((weak)) void I_StartTic (void)
{
    I_GetEvent();
}

void I_UpdateNoBlit (void) {}


void I_FinishUpdate (void)
{
    if (I_VideoBuffer) {
        I_SendNetFrame(I_VideoBuffer, SCREENWIDTH, SCREENHEIGHT);
    }

    usleep(2000); 
}

void I_ReadScreen (byte* scr)
{
    memcpy (scr, I_VideoBuffer, SCREENWIDTH * SCREENHEIGHT);
}

void I_SetPalette (byte* palette)
{
    int i;
    byte* pal_copy = palette; 
    for (i=0; i<256; ++i ) {
        colors[i].a = 0;
        colors[i].r = gammatable[usegamma][*palette++];
        colors[i].g = gammatable[usegamma][*palette++];
        colors[i].b = gammatable[usegamma][*palette++];
    }

    extern void I_UpdateNetPalette(const byte* palette);
    I_UpdateNetPalette(pal_copy);
}

int I_GetPaletteIndex (int r, int g, int b)
{
    return 0;
}

void I_BeginRead (void) {}
void I_EndRead (void) {}
void I_SetWindowTitle (char *title) {}
void I_GraphicsCheckCommandLine (void) {}
void I_SetGrabMouseCallback (grabmouse_callback_t func) {}
void I_EnableLoadingDisk(void) {}
void I_BindVideoVariables (void) {}
void I_DisplayFPSDots (boolean dots_on) {}
void I_CheckIsScreensaver (void) {}