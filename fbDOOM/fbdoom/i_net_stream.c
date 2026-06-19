#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/socket.h>
#include <netinet/in.h>

#include "doomdef.h"     // IMPORTANT: Include Doom types (including byte)
#include "i_net_stream.h"

static int server_fd = -1;
static int client_fd = -1;

static unsigned char current_palette[768];
static int palette_updated = 0;

void I_InitNetStream(void)
{
    struct sockaddr_in address;
    int opt = 1;

    printf("NET_STREAM: Initializing network stream...\n");

    // Create TCP Socket
    if ((server_fd = socket(AF_INET, SOCK_STREAM, 0)) == 0) {
        perror("NET_STREAM: socket failed");
        exit(EXIT_FAILURE);
    }

    // Allow port reuse immediately after restart
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt))) {
        perror("NET_STREAM: setsockopt failed");
        exit(EXIT_FAILURE);
    }

    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(8888); // Stream port

    if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        perror("NET_STREAM: bind failed");
        exit(EXIT_FAILURE);
    }

    if (listen(server_fd, 1) < 0) {
        perror("NET_STREAM: listen failed");
        exit(EXIT_FAILURE);
    }

    printf("NET_STREAM: Waiting for client connection on port 8888...\n");

    // Blocks the game until Python script connects from PC
    if ((client_fd = accept(server_fd, NULL, NULL)) < 0) {
        perror("NET_STREAM: accept failed");
        exit(EXIT_FAILURE);
    }

    // Set non-blocking mode for client socket so reads do not freeze the engine
    int flags = fcntl(client_fd, F_GETFL, 0);
    fcntl(client_fd, F_SETFL, flags | O_NONBLOCK);

    printf("NET_STREAM: PC client connected! Starting Doom...\n");
}

// Palette update function called from i_video_fbdev.c
void I_UpdateNetPalette(const byte* palette) {
    memcpy(current_palette, palette, 768);
    palette_updated = 1;
}

// New colored version of frame transmission
void I_SendNetFrame(const void* screen_buffer, int width, int height)
{
    if (client_fd == -1) return;

    // 1. Send frame marker
    if (send(client_fd, "DOOM", 4, 0) <= 0) return;
    
    // 2. Send 1-byte palette update flag
    if (send(client_fd, &palette_updated, 1, 0) <= 0) return;

    // If the palette changed, send it to the client (768 bytes)
    if (palette_updated) {
        if (send(client_fd, current_palette, 768, 0) <= 0) return;
        palette_updated = 0; // Reset flag until next change
    }

    // 3. Send raw pixel frame buffer
    int total_bytes = width * height;
    int bytes_sent = 0;
    const char* ptr = (const char*)screen_buffer;

    while (bytes_sent < total_bytes) {
        int n = send(client_fd, ptr + bytes_sent, total_bytes - bytes_sent, 0);
        if (n <= 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) continue;
            return; // Socket error or client disconnection
        }
        bytes_sent += n;
    }
}

// Two-byte input reading [state, key_code] to prevent sticky keys
int I_ReadNetInput(int *pressed, unsigned char *key)
{
    if (client_fd == -1) return 0;

    unsigned char packet[2];
    int n = recv(client_fd, packet, 2, MSG_DONTWAIT);

    if (n < 2) {
        return 0; // No new complete events
    }

    *pressed = (int)packet[0]; // 1 = pressed, 0 = released
    *key = packet[1];          // ASCII/character code

    return 1;
}

void I_ShutdownNetStream(void)
{
    printf("NET_STREAM: Shutting down sockets...\n");
    if (client_fd != -1) close(client_fd);
    if (server_fd != -1) close(server_fd);
}

// OUR NEW FUNCTION: Network transmission of audio lump to the client PC
void I_SendNetSoundLump(int channel, int vol, int sep, int lumpnum)
{
    if (client_fd == -1 || lumpnum <= 0) return;

    extern int W_LumpLength(int lump);
    extern void *W_CacheLumpNum(int lump, int tag);
    
    int lumplen = W_LumpLength(lumpnum);
    if (lumplen <= 8) return; // Too short

    // Extract data from WAD (tag 1 corresponds to PU_STATIC)
    unsigned char *data = (unsigned char *)W_CacheLumpNum(lumpnum, 1);
    if (!data) return;

    // Check classic Doom Sound header (must start with 0x03, 0x00)
    if (data[0] != 0x03 || data[1] != 0x00) return;

    // 1. Send audio packet signature "SOUN"
    if (send(client_fd, "SOUN", 4, 0) <= 0) return;
    
    // 2. Send metadata: channel, volume, separation (3 bytes)
    unsigned char meta[3];
    meta[0] = (unsigned char)channel;
    meta[1] = (unsigned char)vol;
    meta[2] = (unsigned char)sep;
    if (send(client_fd, meta, 3, 0) <= 0) return;
    
    // 3. Send audio data size (4 bytes)
    if (send(client_fd, &lumplen, 4, 0) <= 0) return;
    
    // 4. Transmit audio data in packets to the socket
    int total_sent = 0;
    while (total_sent < lumplen) {
        int n = send(client_fd, (const char*)data + total_sent, lumplen - total_sent, 0);
        if (n <= 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) continue;
            break;
        }
        total_sent += n;
    }
}

// OUR CODE: Sending MUS music file to PC
void I_SendNetMusic(void *data, int len, int looping)
{
    if (client_fd == -1 || !data || len <= 0) return;

    // 1. Music packet signature "MUSI"
    if (send(client_fd, "MUSI", 4, 0) <= 0) return;

    // 2. Looping flag (1 byte)
    unsigned char loop_flag = (unsigned char)looping;
    if (send(client_fd, &loop_flag, 1, 0) <= 0) return;

    // 3. Music data size (4 bytes)
    if (send(client_fd, &len, 4, 0) <= 0) return;

    // 4. Transmit the MUS file array itself
    int total_sent = 0;
    while (total_sent < len) {
        int n = send(client_fd, (const char*)data + total_sent, len - total_sent, 0);
        if (n <= 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) continue;
            break;
        }
        total_sent += n;
    }
}

// OUR CODE: Sending track control commands (stop, pause, volume)
void I_SendNetMusicCommand(int cmd, int arg)
{
    if (client_fd == -1) return;

    // 1. Command signature "MCMD"
    if (send(client_fd, "MCMD", 4, 0) <= 0) return;

    // 2. Send 2 bytes: [command_number, value]
    unsigned char packet[2];
    packet[0] = (unsigned char)cmd;
    packet[1] = (unsigned char)arg;
    send(client_fd, packet, 2, 0);
}