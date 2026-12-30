#!/usr/bin/env python3
"""The synthesizer behind the music of CityDrive, an own piece in the manner of the 1980s:
python3 models/synth.py [preview.wav [speaker.wav]]
makes res/wave*.bin (a bar each), res/order.bin, res/effects.bin and src/song.h.

Sections of whole bars, 8 bits without a sign, RATE samples a second: what the sound unit of the DragonBall takes."""
import math
import pathlib
import random
import struct
import sys
import wave

RATE = 8096                                                   # 33.16 MHz / 2 / 256 / 8
FINE = 2 * RATE                                               # everything is made at twice the rate
STEP = 1214 * 2                                               # a sixteenth: 100 beats a minute
BAR = 16 * STEP
NOTE = {n: i for i, n in enumerate('C C# D D# E F F# G G# A A# B'.split())}
#         bass, pad (close to the chord before), arpeggio
CHORD = {'Am': ('A2', 'A3 C4 E4', 'A4 C5 E5 A5'), 'F': ('F2', 'A3 C4 F4', 'F4 A4 C5 F5'), 'C': ('C3', 'G3 C4 E4', 'G4 C5 E5 G5'),
         'G': ('G2', 'G3 B3 D4', 'G4 B4 D5 G5'), 'Dm': ('D3', 'A3 D4 F4', 'A4 D5 F5 A5'), 'E': ('E2', 'G#3 B3 E4', 'G#4 B4 E5 G#5')}
VERSE = """A4:2 C5:2 E5:6 D5:2 C5:4   C5:3 A4:3 C5:2 F5:4 E5:4   G5:6 E5:2 D5:4 C5:4   D5:8 B4:4 D5:4
           A4:2 C5:2 E5:6 G5:2 A5:4   A5:3 G5:3 F5:2 E5:4 C5:4   D5:6 F5:2 A5:4 F5:4   E5:8 G#5:4 B5:4"""
CHORUS = """C6:6 A5:2 G5:4 A5:4   B5:6 G5:2 D5:4 G5:4   C6:3 B5:3 A5:2 E5:8   G5:6 E5:2 G5:8
            A5:3 C6:3 D6:2 C6:4 A5:4   D6:6 B5:2 G5:4 B5:4   C6:4 B5:4 A5:8   B5:4 G#5:4 E5:8"""
#           name, chords, melody, drums, bass
SECTIONS = [('intro', 'Am F C G', None, 0, 0), ('groove', 'Am F C G', None, 1, 1),
            ('verse', 'Am F C G Am F Dm E', VERSE, 1, 1), ('chorus', 'F G Am C F G Am E', CHORUS, 2, 1)]
ORDER = 'intro groove verse chorus groove verse chorus'.split()
LOUD = 84                                                     # of 127; effects come on top
r = random.Random(1984)


def hertz(name):
    return 440 * 2 ** ((NOTE[name[:-1]] + 12 * (int(name[-1]) - 4) - 9) / 12)


def saws(out, at, n, f, loud, cents, cut, attack, release, vibrato=0, old=None, hold=None):
    """Two saws a little out of tune through a low pass of 12 dB. cut(t): its hertz; old: glide from there."""
    p, q, a, b = r.random(), r.random(), 0.0, 0.0
    up, down = 2 ** (cents / 1200), 2 ** (-cents / 1200)
    tail = int(release * FINE)
    k = 0.0
    for i in range(min(n + tail, len(out) - at)):
        t = i / FINE
        if i & 15 == 0:
            k = 1 - math.exp(-2 * math.pi * min(cut(t), 6500) / FINE)
            g = f * (1 + vibrato * min(1, max(0, t - .18) * 5) * math.sin(2 * math.pi * 5.3 * t))
            if old:
                g += (old - f) * math.exp(-t / .018)
            e = loud * min(1, t / attack) * (1 if i < n else 1 - (i - n) / tail) * (math.exp(-t / hold) if hold else 1)
            s1, s2 = g * up / FINE, g * down / FINE
        v = 0.0
        p += s1
        if p >= 1:
            p -= 1
        v += 2 * p - 1
        if p < s1:                                            # rounds the edge, no false tones
            x = p / s1
            v -= x + x - x * x - 1
        elif p > 1 - s1:
            x = (p - 1) / s1
            v -= x * x + x + x + 1
        q += s2
        if q >= 1:
            q -= 1
        v += 2 * q - 1
        if q < s2:
            x = q / s2
            v -= x + x - x * x - 1
        elif q > 1 - s2:
            x = (q - 1) / s2
            v -= x * x + x + x + 1
        a += (v - a) * k
        b += (a - b) * k
        out[at + i] += b * e


def kick(out, at):
    phase = 0.0
    for i in range(int(.19 * FINE)):
        t = i / FINE
        phase += (52 + 260 * math.exp(-t / .022)) / FINE
        out[at + i] += math.tanh(2.2 * math.sin(2 * math.pi * phase)) * math.exp(-t / .085) * .95 + (r.random() - .5) * .8 * math.exp(-t / .003)


def snare(out, at, loud=1.0):
    """With the big room of the time that is shut after 150 ms."""
    a, b, phase = 0.0, 0.0, 0.0
    for i in range(int(.21 * FINE)):
        t = i / FINE
        x = r.random() * 2 - 1
        a += (x - a) * .75
        b += (a - b) * .12
        phase += (185 + 90 * math.exp(-t / .015)) / FINE
        room = .42 if t < .15 else .42 * math.exp(-(t - .15) / .008)
        out[at + i] += loud * ((a - b) * (.75 * math.exp(-t / .045) + room) + .6 * math.sin(2 * math.pi * phase) * math.exp(-t / .06))


def hat(out, at, loud, length=.018):
    last = 0.0
    for i in range(int(length * 5 * FINE)):
        x = r.random() * 2 - 1
        out[at + i] += (x - last) * .8 * loud * math.exp(-i / FINE / length)
        last = x


def tom(out, at, f):
    phase = 0.0
    for i in range(int(.22 * FINE)):
        t = i / FINE
        phase += f * (1 + .7 * math.exp(-t / .03)) / FINE
        out[at + i] += (math.sin(2 * math.pi * phase) + .25 * (r.random() - .5)) * .85 * math.exp(-t / .1)


def echo(line, steps, back):
    n = steps * STEP
    low = 0.0
    for i in range(n, len(line)):
        low += (line[i - n] - low) * .5
        line[i] += low * back


def song():
    """Every section once, one after the other: samples of about -1 to 1, FINE a second."""
    bars = sum(len(c.split()) for _, c, *_ in SECTIONS)
    n = bars * BAR + FINE // 2
    drums, bass, pad, arp, lead = ([0.0] * n for _ in range(5))
    beats, at = [], 0
    for name, chords, melody, beat, low in SECTIONS:
        chords = chords.split()
        for k, chord in enumerate(chords):
            root, close, high = CHORD[chord]
            open_ = (k + 1) / len(chords) if name == 'intro' else .6 if name != 'chorus' else 1
            for note in close.split():                        # the pad: slow, wide
                saws(pad, at, BAR - STEP // 2, hertz(note), .16, 9, lambda t: 500 + 900 * open_ + 250 * math.sin(t * 1.3), .16, .25)
            up = high.split()
            for s in range(16):                               # the arpeggio, up and over
                f = hertz(up[(0, 1, 2, 3, 1, 2, 3, 2, 0, 1, 2, 3, 2, 3, 1, 2)[s]])
                saws(arp, at + s * STEP, STEP, f, .3 if s % 4 else .4, 4, lambda t: 700 + 3200 * open_ * math.exp(-t / .07), .002, .05, hold=.11)
            if low:                                           # the bass: eighths and sixteenths, up and down an octave
                for s, o in enumerate('r.rRr.rRr.rRr.RR'):
                    if o != '.':
                        saws(bass, at + s * STEP, STEP * 3 // 4 if o == 'R' else STEP, hertz(root) * (2 if o == 'R' else 1), .62, 6, lambda t: 260 + 1700 * math.exp(-t / .06), .003, .02)
            if beat:
                fill = k == len(chords) - 1
                for s in range(16):
                    if s % 4 == 0 and not (fill and s == 12):
                        kick(drums, at + s * STEP)
                        beats.append(at + s * STEP)
                    if s in (4, 12) and not (fill and s == 12):
                        snare(drums, at + s * STEP)
                    if s % 4 == 2:                            # only off the beat and softly: more is a crackle on the little speaker
                        hat(drums, at + s * STEP, .1)
                    if beat == 2 and s % 4 == 2:              # an open one off the beat
                        hat(drums, at + s * STEP, .05, .045)
                if fill:
                    for s, f in zip((10, 11, 12, 13, 14, 15), (240, 240, 190, 190, 140, 110)):
                        tom(drums, at + s * STEP, f)
            at += BAR
        if melody:
            old, place = None, at - len(chords) * BAR
            for word in melody.split():
                note, length = word.split(':')
                f, length = hertz(note), int(length) * STEP
                saws(lead, place, length - STEP // 5, f, .44, 7, lambda t: 1500 + 2600 * math.exp(-t / .25), .012, .07, .006, old)
                if name == 'chorus':                          # with a second voice an octave below
                    saws(lead, place, length - STEP // 5, f / 2, .2, 5, lambda t: 1800, .02, .07, .006)
                old, place = f, place + length
            assert place == at, name
    echo(arp, 3, .42)
    echo(lead, 3, .3)
    duck, begin = [1.0] * n, [int(.03 * FINE), int(.2 * FINE)]
    for b in beats:                                           # everything makes room for the bass drum
        for i in range(begin[1]):
            duck[b + i] = min(duck[b + i], .35 + .65 * min(1, max(0, i - begin[0]) / (begin[1] - begin[0])))
    # 8 kHz held between the samples give every tone a false one at 8 kHz less its own: tones end at some 2.5 kHz.
    # Below 170 hertz the little speaker only rattles. Both filters: two times 12 dB, one time 12 dB.
    tones = [duck[i] * (bass[i] * .95 + pad[i] * .85 + arp[i] * .7) + lead[i] * (.55 + .45 * duck[i]) * .9 for i in range(n)]
    tones = biquad(biquad(tones, 2500, .54, False), 2500, 1.31, False)
    drums = biquad(drums, 2300, .7, False)
    x = biquad([a * .85 + b for a, b in zip(drums, tones)], 170, .75, True)
    return [math.tanh(v * .95) for v in x][:bars * BAR]


def biquad(x, f, q, high):
    w = 2 * math.pi * f / FINE
    c, a = math.cos(w), math.sin(w) / (2 * q)
    b1 = -(1 + c) if high else 1 - c
    b0, a0 = abs(b1) / 2 / (1 + a), 1 + a
    b1, a1, a2 = b1 / a0, -2 * c / a0, (1 - a) / a0
    x1 = x2 = y1 = y2 = 0.0
    out = []
    for v in x:
        y = b0 * v + b1 * x1 + b0 * x2 - a1 * y1 - a2 * y2
        x1, x2, y1, y2 = v, x1, y, y1
        out.append(y)
    return out


def low_rate(x):
    """Every second sample, without what 4 kHz cannot carry."""
    taps = [math.sin(math.pi * .46 * k) / (math.pi * k) * (.54 + .46 * math.cos(math.pi * k / 12)) if k else .46 for k in range(12)]
    n = len(x)
    return [taps[0] * x[i] + sum(taps[k] * (x[i - k] + x[(i + k) % n]) for k in range(1, 12)) for i in range(0, n, 2)]


def sections():
    x = low_rate(song())
    top = sorted(abs(v) for v in x)[int(len(x) * .9995)]
    data = bytes(max(0, min(255, int(128 + LOUD * v / top + r.random()))) for v in x)
    out, at = {}, 0
    for name, chords, *_ in SECTIONS:
        n = len(chords.split()) * BAR // 2
        out[name] = data[at:at + n]
        at += n
    return out


def effects():
    """Added to the music, bytes with a sign: a dull bump, a crash with glass, somebody hit, a click for the buttons."""
    out = []
    for length, thump, metal, click in ((.13, .9, .25, 0), (.42, 1, .75, 0), (.2, 1.1, .1, 0), (.035, 0, 0, .5)):
        x, phase, low, last = [], 0.0, 0.0, 0.0
        for i in range(int(length * RATE)):
            t = i / RATE
            phase += (150 + 220 * math.exp(-t / .03)) / RATE
            n = r.random() * 2 - 1
            low += (n - low) * .35
            ring = math.sin(2 * math.pi * 1730 * t) * math.sin(2 * math.pi * 2630 * t)
            v = thump * math.sin(2 * math.pi * phase) * math.exp(-t / .06) + metal * (1.4 * low + (.5 * (n - last) + .4 * ring) * (length > .3)) * math.exp(-t / (length / 4))
            v += click * (1 if t * 880 % 1 < .5 else -1) * math.exp(-t / .012)
            last = n
            x.append(int(96 * math.tanh(v * min(1, (length - t) / .01))) & 255)
        out.append(bytes(x))
    return out


def files(part):
    here = pathlib.Path(__file__).resolve().parent.parent
    bar, first, waves = BAR // 2, {}, []
    for name, *_ in SECTIONS:
        first[name] = len(waves)
        waves += [part[name][k:k + bar] for k in range(0, len(part[name]), bar)]
    order = bytes(first[name] + k for name in ORDER for k in range(len(part[name]) // bar))
    for old in (here / 'res').glob('wave*.bin'):
        old.unlink()
    for k, w in enumerate(waves):
        (here / 'res' / ('wave%d.bin' % k)).write_bytes(w)
    (here / 'res' / 'order.bin').write_bytes(order)
    fx = effects()
    (here / 'res' / 'effects.bin').write_bytes(b''.join(fx))
    a, b, c, d = map(len, fx)
    (here / 'src' / 'song.h').write_text('''/* Made by models/synth.py. */
#ifndef CITYDRIVE_SONG_H
#define CITYDRIVE_SONG_H
#define WAVES %d                   /* bars, resources 'wave' */
#define WAVE_BYTES %d
#define ORDER %d                   /* bars of the song, 'song' 1001 */
/* 'song' 1002: where the sounds begin and how long they are */
#define BUMP 0,%d
#define CRASH %d,%d
#define THUD %d,%d
#define CLICK %d,%d
#endif
''' % (len(waves), bar, len(order), a, a, b, a + b, c, a + b + c, d))


def save(name, x):
    with wave.open(name, 'wb') as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(b''.join(struct.pack('<h', max(-32767, min(32767, int(v * 32767)))) for v in x))


def main():
    part = sections()
    all_ = b''.join(part[name] for name in ORDER)
    print('%d bytes, %.0f seconds with repeats, %d of 256 levels' % (sum(map(len, part.values())), len(all_) / RATE, len(set(all_))))
    files(part)
    if len(sys.argv) < 2:
        return
    x = [(v - 128) / 128 for v in all_]
    save(sys.argv[1], x)
    if len(sys.argv) > 2:                                     # a little speaker: nothing below some 350 hertz
        a = b = 0.0
        for i, v in enumerate(x):
            a += (v - a) * .24
            w = v - a
            b += (w - b) * .12
            x[i] = (w - b * .5) * 1.3
        save(sys.argv[2], x)


if __name__ == '__main__':
    main()
