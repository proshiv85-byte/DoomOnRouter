#include "i_net_stream.h"
#include "d_event.h"
#include "doomkeys.h"
#include "doomdef.h"  // For boolean type if needed by the engine

// 1. Return variable looked up by m_menu.c
int vanilla_keyboard_mapping = 0; 

// 2. Return shutdown function stub looked up by m_menu.c
void kbd_shutdown(void)
{
    // We don't need to reset kernel TTY settings since we work over the network
}

// Helper mapping of ASCII characters from PC to Doom key codes
static int MapAsciiToDoomKey(unsigned char ascii_key)
{
    switch (ascii_key)
    {
        // Movement and turning
        case 'w': case 'W': return KEY_UPARROW;
        case 's': case 'S': return KEY_DOWNARROW;
        case 'a': case 'A': return KEY_LEFTARROW;
        case 'd': case 'D': return KEY_RIGHTARROW;
        
        // Actions
        case ' ': case 'e': case 'E': return KEY_USE;       // Doors / Switches
        case 'f': case 'F':           return KEY_FIRE;      // Shooting on F (or make a separate code)
        case 'r': case 'R':           return KEY_RSHIFT;    // Running (mapped to R for convenience)
        case '\t':                    return KEY_TAB;       // Automap
        
        // System
        case 27:  return KEY_ESCAPE; // Esc
        case 13:  return KEY_ENTER;  // Enter
        
        // Weapons
        case '1': return '1';
        case '2': return '2';
        case '3': return '3';
        case '4': return '4';
        case '5': return '5';
        case '6': return '6';
        case '7': return '7';
        
        default:
            return ascii_key;
    }
}

// 3. My network implementation of input gathering instead of old tty logic
void I_GetEvent(void)
{
    int pressed;
    unsigned char key;

    // Read everything that arrived from the Python client into the socket
    while (I_ReadNetInput(&pressed, &key))
    {
        event_t event;

        event.type = pressed ? ev_keydown : ev_keyup;
        event.data1 = MapAsciiToDoomKey(key);
        event.data2 = 0;
        event.data3 = 0;

        D_PostEvent(&event);
    }
}