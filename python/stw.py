import socket
import pygame
import sys
import numpy as np
import io
import struct

# modify this to your router's IP address if needed

ROUTER_IP = '192.168.1.1' 
PORT = 8888
WIDTH, HEIGHT = 320, 200

pygame.mixer.pre_init(frequency=44100, size=-16, channels=2, buffer=512)
pygame.init()
pygame.mixer.set_num_channels(8)

internal_surface = pygame.Surface((WIDTH, HEIGHT))
screen = pygame.display.set_mode((WIDTH * 2, HEIGHT * 2))
pygame.display.set_caption("DOOM on Router")

dynamic_palette = np.array([(i, i, i) for i in range(256)], dtype=np.uint8)

print(f"Connecting to router at {ROUTER_IP}:{PORT}...")
client = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
try:
    client.connect((ROUTER_IP, PORT))
except Exception as e:
    print(f"Connection failed: {e}")
    sys.exit()

print("Connection Successful!")

def recvall(sock, count):
    buf = b''
    while count:
        newbuf = sock.recv(count)
        if not newbuf: return None
        buf += newbuf
        count -= len(newbuf)
    return buf

def send_key_event(sock, pressed, key_char):
    packet = bytes([pressed, ord(key_char)])
    try: sock.sendall(packet)
    except socket.error: pass

def mus_to_midi(mus):
    if mus[:4] == b'MThd': return mus 
    if mus[:4] != b'MUS\x1a': return None
    
    score_len, score_start, channels, sec_channels, instr_cnt = struct.unpack('<HHHHH', mus[4:14])
    
    midi_header = b'MThd\x00\x00\x00\x06\x00\x00\x00\x01\x00\x46'
    track_data = bytearray()
    

    track_data.extend([0x00, 0xFF, 0x51, 0x03, 0x07, 0xA1, 0x20])
    
    mus_p = score_start
    current_delta = 0
    
    def write_vlq(t):
        buf = bytearray()
        buf.append(t & 0x7f)
        t >>= 7
        while t > 0:
            buf.append((t & 0x7f) | 0x80)
            t >>= 7
        buf.reverse()
        return buf

    def map_chan(c):
        if c == 15: return 9 
        if c == 9: return 10
        return c

    while mus_p < len(mus) and mus_p < score_start + score_len:
        b = mus[mus_p]
        mus_p += 1
        
        last = (b & 0x80) != 0
        evt_type = (b >> 4) & 7
        chan = map_chan(b & 15)
        
        if evt_type == 0:
            note = mus[mus_p] & 0x7f
            mus_p += 1
            track_data.extend(write_vlq(current_delta))
            track_data.append(0x80 | chan)
            track_data.append(note)
            track_data.append(0)
            current_delta = 0
        elif evt_type == 1:
            b2 = mus[mus_p]
            mus_p += 1
            note = b2 & 0x7f
            vol = mus[mus_p] & 0x7f if (b2 & 0x80) else 64
            if b2 & 0x80: mus_p += 1
            track_data.extend(write_vlq(current_delta))
            track_data.append(0x90 | chan)
            track_data.append(note)
            track_data.append(vol)
            current_delta = 0
        elif evt_type == 2:
            val = mus[mus_p]
            mus_p += 1
            midi_val = val << 6
            track_data.extend(write_vlq(current_delta))
            track_data.append(0xE0 | chan)
            track_data.append(midi_val & 0x7F)
            track_data.append((midi_val >> 7) & 0x7F)
            current_delta = 0
        elif evt_type == 3:
            ctrl = mus[mus_p]
            mus_p += 1
            sys_map = {10:120, 11:123, 12:126, 13:127, 14:121}
            if ctrl in sys_map:
                track_data.extend(write_vlq(current_delta))
                track_data.append(0xB0 | chan)
                track_data.append(sys_map[ctrl])
                track_data.append(0)
                current_delta = 0
        elif evt_type == 4:
            ctrl = mus[mus_p]
            mus_p += 1
            val = mus[mus_p]
            mus_p += 1
            if ctrl == 0:
                track_data.extend(write_vlq(current_delta))
                track_data.append(0xC0 | chan)
                track_data.append(val & 0x7F)
                current_delta = 0
            else:
                ctrl_map = {1:0, 2:1, 3:7, 4:10, 5:11, 6:91, 7:93, 8:64, 9:67}
                if ctrl in ctrl_map:
                    track_data.extend(write_vlq(current_delta))
                    track_data.append(0xB0 | chan)
                    track_data.append(ctrl_map[ctrl])
                    track_data.append(val & 0x7F)
                    current_delta = 0
        elif evt_type == 6:
            break
        
        if last:
            ticks = 0
            while True:
                b_t = mus[mus_p]
                mus_p += 1
                ticks = (ticks << 7) | (b_t & 0x7F)
                if not (b_t & 0x80): break
            current_delta += ticks

    track_data.extend(write_vlq(current_delta))
    track_data.extend([0xFF, 0x2F, 0x00])
    
    return midi_header + b'MTrk' + struct.pack('>I', len(track_data)) + track_data

def create_wav_from_doom_lump(lump_bytes):
    if len(lump_bytes) < 24: return None
    samplerate = struct.unpack('<H', lump_bytes[2:4])[0]
    length = struct.unpack('<I', lump_bytes[4:8])[0]
    pcm_data = lump_bytes[24 : 24 + length]
    if not pcm_data: return None
    wav_header = struct.pack(
        '<4sI4s4sIHHIIHH4sI',
        b'RIFF', 36 + len(pcm_data), b'WAVE', b'fmt ',
        16, 1, 1, samplerate, samplerate, 1, 8, b'data', len(pcm_data)
    )
    return wav_header + pcm_data

running = True
while running:
    for event in pygame.event.get():
        if event.type == pygame.QUIT: running = False
        elif event.type in (pygame.KEYDOWN, pygame.KEYUP):
            is_pressed = 1 if event.type == pygame.KEYDOWN else 0
            if event.key == pygame.K_w: send_key_event(client, is_pressed, 'w')
            elif event.key == pygame.K_a: send_key_event(client, is_pressed, 'a')
            elif event.key == pygame.K_s: send_key_event(client, is_pressed, 's')
            elif event.key == pygame.K_d: send_key_event(client, is_pressed, 'd')
            elif event.key in (pygame.K_e, pygame.K_SPACE): send_key_event(client, is_pressed, 'e')
            elif event.key in (pygame.K_LCTRL, pygame.K_f): send_key_event(client, is_pressed, 'f')
            elif event.key in (pygame.K_LSHIFT, pygame.K_r): send_key_event(client, is_pressed, 'r')
            elif event.key == pygame.K_TAB: send_key_event(client, is_pressed, '\t')
            elif event.key == pygame.K_ESCAPE: send_key_event(client, is_pressed, chr(27))
            elif event.key == pygame.K_RETURN: send_key_event(client, is_pressed, chr(13))
            elif event.key in (pygame.K_1, pygame.K_2, pygame.K_3, pygame.K_4, pygame.K_5, pygame.K_6, pygame.K_7):
                send_key_event(client, is_pressed, event.unicode)

    header = recvall(client, 4)
    if not header:
        print("Router disconnected.")
        break
        
    if header == b'DOOM':
        palette_updated = recvall(client, 1)[0]
        if palette_updated == 1:
            raw_pal = recvall(client, 768)
            if raw_pal: dynamic_palette = np.frombuffer(raw_pal, dtype=np.uint8).reshape((256, 3))
        frame_data = recvall(client, WIDTH * HEIGHT)
        if frame_data:
            raw_array = np.frombuffer(frame_data, dtype=np.uint8)
            rgb_frame = dynamic_palette[raw_array].reshape((HEIGHT, WIDTH, 3)).swapaxes(0, 1)
            pygame.pixelcopy.array_to_surface(internal_surface, rgb_frame)
            pygame.transform.scale(internal_surface, (WIDTH * 2, HEIGHT * 2), screen)
            pygame.display.flip()

    elif header == b'SOUN':
        meta = recvall(client, 3)
        if meta:
            channel_id, vol, sep = meta[0], meta[1], meta[2]
            lumplen = struct.unpack('<I', recvall(client, 4))[0]
            lump_data = recvall(client, lumplen)
            if lump_data:
                wav_bytes = create_wav_from_doom_lump(lump_data)
                if wav_bytes:
                    sound_chunk = pygame.mixer.Sound(file=io.BytesIO(wav_bytes))
                    chan = pygame.mixer.Channel(channel_id % 8)
                    chan.set_volume((vol/127.0)*((254-sep)/254.0), (vol/127.0)*(sep/254.0))
                    chan.play(sound_chunk)

    elif header == b'MUSI':
        looping = recvall(client, 1)[0]
        mus_len = struct.unpack('<I', recvall(client, 4))[0]
        mus_data = recvall(client, mus_len)
        if mus_data:
            midi_bytes = mus_to_midi(mus_data)
            if midi_bytes:
                try:
                    pygame.mixer.music.load(io.BytesIO(midi_bytes))
                    pygame.mixer.music.play(-1 if looping else 0)
                except Exception as e:
                    print(f"Music Error: {e}")

    elif header == b'MCMD':
        cmd, arg = recvall(client, 2)
        if cmd == 1: pygame.mixer.music.stop()
        elif cmd == 2: pygame.mixer.music.pause()
        elif cmd == 3: pygame.mixer.music.unpause()
        elif cmd == 4: pygame.mixer.music.set_volume(arg / 127.0)

pygame.quit()
client.close()