#!/usr/bin/env python3
"""The music of the trailer: bars of the game's own piece (res/wave0.bin ... as the Palm plays them, 8096 samples a second).
music.py OUT.wav, started in the folder of the game. The drums begin with the car, bar 3, the chorus with the neon, bar 12."""
import struct
import sys
import wave

RATE = 8096
order = open('res/order.bin', 'rb').read()
BARS = [0, 1, 3, 4, 5, 6, 7, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20]       # places in the song: intro 0, groove 4, verse 8, chorus 16
data = b''.join(open('res/wave%d.bin' % order[b], 'rb').read() for b in BARS)
x = [(v - 128) / 128 for v in data]
n = len(x)
for i in range(400):                                                 # softly in, softly out
    x[i] *= i / 400
for i in range(int(1.6 * RATE)):
    x[n - 1 - i] *= (i / (1.6 * RATE)) ** 1.5
top = max(map(abs, x))
with wave.open(sys.argv[1], 'wb') as w:
    w.setnchannels(1)
    w.setsampwidth(2)
    w.setframerate(RATE)
    w.writeframes(b''.join(struct.pack('<h', int(v / top * 29000)) for v in x))
print('%d bars, %.2f s' % (len(BARS), n / RATE))
