#!/usr/bin/env python3
"""The music of CityDrive (synth.py) for the one voice that Palm OS has: python3 models/song.py [preview.wav]
makes res/song.bin (resource 'song' 1000).

The Palm has one voice that knows only square waves. So drums, bass, chords and melody take turns, many times a second,
as in the games of that time. The resource is a list of tones, 4 bytes each: hertz (2; 0 = silence), length in ticks of
10 ms, loudness 0 to 64; a length of 0 ends it, and it begins anew. A softer tone is a narrower pulse, it sounds thinner."""
import math
import pathlib
import random
import struct
import sys
import wave

from synth import CHORUS, VERSE

HERE = pathlib.Path(__file__).resolve().parent
STEP = 15                                                     # ticks of a sixteenth: 100 beats a minute
NOTE = {n: i for i, n in enumerate('C C# D D# E F F# G G# A A# B'.split())}
CHORDS = {'Am': 'A C E', 'F': 'F A C', 'C': 'C E G', 'G': 'G B D', 'Dm': 'D F A', 'E': 'E G# B', 'Em': 'E G B'}
r = random.Random(1984)


def hertz(name, octave=0):
    """A4 = 440"""
    return 440 * 2 ** ((NOTE[name.rstrip('0123456789')] + 12 * (int(name[-1]) + octave - 4) - 9) / 12)


def tune(text):
    """"E5:6 -:2": notes with their lengths in sixteenths. One entry for every step: hertz, step of the note, its length."""
    out = []
    for word in text.split():
        name, n = word.split(':')
        out += [(0 if name == '-' else hertz(name), k, int(n)) for k in range(int(n))]
    return out


#           chords, melody, drums (0 none, 1 the bass drum alone, 2 all), bass
SONG = [('Am F C G', None, 0, False), ('Am F C G', None, 1, True), ('Am F C G Am F Dm E', VERSE, 2, True), ('F G Am C F G Am E', CHORUS, 2, True)]
SONG += SONG[1:]
BASS = 'r.rRr.rRr.rRr.Rr'                                     # r the root, R an octave higher
ARP = [0, 1, 2, 3, 2, 1, 2, 3, 4, 3, 2, 1, 2, 3, 2, 1]        # notes of the chord, going on into the next octave


def tones():
    out = []

    def add(f, ticks, loud):
        f, loud = int(f + .5), int(loud + .5)
        if out and out[-1][0] == f and out[-1][2] == loud and out[-1][1] + ticks < 250:
            out[-1][1] += ticks
        else:
            out.append([f, ticks, loud])
    for chords, melody, drums, bass in SONG:
        notes = tune(melody) if melody else None
        for bar, chord in enumerate(chords.split()):
            c = CHORDS[chord].split()
            low = [NOTE[n] for n in c]
            tone = [440 * 2 ** ((low[i % 3] + (12 if low[i % 3] < low[0] else 0) + 12 * (i // 3) - 9) / 12) for i in range(6)]      # from the root up
            for s in range(16):
                left = STEP
                # the beginning of the step: a drum or the bass
                if drums and s % 8 == 0:
                    for f in (330, 190, 120):
                        add(f, 1, 64)
                    left -= 3
                elif drums == 2 and s % 8 == 4:
                    for k in range(4):
                        add(r.randrange(1500, 3900), 1, 60 - 12 * k)
                    left -= 4
                elif bass and BASS[s] != '.':
                    f = tone[0] / (1 if BASS[s] == 'R' else 2)
                    add(f, 4, 52)
                    left -= 4
                elif drums == 2 and s % 4 == 2:               # hi-hat
                    add(r.randrange(3600, 3950), 1, 22)
                    left -= 1
                # the rest: the melody, or the chord note by note
                f, k, n = notes[bar * 16 + s] if notes else (0, 0, 0)
                if f:
                    fade = 64 - 26 * k / max(4, n)
                    if n >= 6 and k >= 2:                     # a long note begins to swing
                        a = left // 2
                        add(f * 1.006, a, fade)
                        add(f * .994, left - a, fade)
                    else:
                        add(f, left, fade)
                else:
                    g = tone[ARP[s]]
                    if not drums:                             # alone: a note a step that fades away
                        add(g, 5, 46)
                        add(g, 4, 30)
                        add(g, left - 9, 16)
                    else:
                        a = left // 2
                        add(g, a, 42)
                        add(tone[ARP[(s + 5) % 16]] * 2, left - a, 26)
    return out


def preview(song, name):
    """How the speaker may sound: pulses without the low notes that it cannot give."""
    rate, out, phase, low, last = 22050, bytearray(), 0.0, 0.0, 0.0
    for f, ticks, loud in song:
        for _ in range(rate * ticks // 100):
            phase = (phase + f / rate) % 1
            v = (1 if phase < .5 * loud / 64 else 0) - .5 * loud / 64 if f else 0
            low += (v - low) * .55                            # dull above 3 kHz
            last += (low - last) * .07                        # and thin below 250 Hz
            out += struct.pack('<h', int(max(-1, min(1, (low - last) * .8)) * 24000))
    with wave.open(name, 'wb') as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(bytes(out))


def main():
    song = tones()
    data = b''.join(struct.pack('>HBB', f, t, v) for f, t, v in song) + b'\0\0\0\0'
    (HERE.parent / 'res' / 'song.bin').write_bytes(data)
    seconds = sum(t for _, t, _ in song) / 100
    print('%d tones, %d bytes, %.0f seconds, %.1f tones a second, %d to %d hertz' % (len(song), len(data), seconds, len(song) / seconds, min(f for f, _, _ in song), max(f for f, _, _ in song)))
    if len(sys.argv) > 1:
        preview(song, sys.argv[1])


if __name__ == '__main__':
    main()
