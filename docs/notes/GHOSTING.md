# Less ghosting on the Palm m130

*Working notes, kept as they were written while the game was made. Logs named `backups/...` and the earlier test programs
CityDemo and M130Bench are not in this repository. For a readable tour see [HOW-IT-WORKS](../HOW-IT-WORKS.md).*

Research of 28 December 2026. CityDemo 2.5 contains the switches (K = 4, gain 0.5, 1.5
and 3); on the device
mid or high looked best, there was no describable difference between soft/normal and free/even, and
ten seconds at 156 Hz looked normal. 156 Hz stays off except in that short test.
CityDemo 2.6 adds a blind side-by-side test.

The m130 has a passive STN panel: a pixel follows its average voltage slowly. Typical STN
response is quoted as about 150 ms, sometimes 200-500 ms. The value for the m130 is
not known. At 75 fps a picture lasts 13 ms, so ten or more pictures blend; more frames per second
cannot help.

## Blind test on the device, 28 December 2026

One run of CityDemo 2.6 at 66.3 MHz, stock refresh, two scenes per question. Overdrive costs 3 fps
(75.4 to 72.2 in the benchmark).

| Question | Answers |
|---|---|
| gain 1.5 against none | gain 1.5 twice |
| gain 3 against 1.5 | 1.5 twice |
| 6 pictures (about 140 ms) against 4 (about 95 ms) | 4 twice |
| 2 pictures against 4 | 4 in the city, 2 with boxes: undecided |
| double gain only for brighter / only for darker | neither, twice each |
| soft colours against normal | soft twice |
| about 21 pictures/s against 43 | 21 in the city, no difference with bars |

Two answers agree by chance in a quarter of all cases, so this shows a direction, no proof. The last
line is the weakest. CityDemo 2.7 starts with gain 1.5, 4 pictures and soft colours; the
picture rate was left alone.

## Picture rate and a side bias, 29 December 2026

CityDemo 2.7, 16 pairs, stock refresh, every rate really reached (62.2-63.2 or 41.8-42.2 flips/s).

| Pair | slower better | faster better | same |
|---|---:|---:|---:|
| 21 / 43 | 1 | 2 | 1 |
| 32 / 65 | 1 | 2 | 1 |
| 21 / 65 | 1 | 2 | 1 |
| 21 / 32 | 0 | 0 | 4 |

In the city alone, without 21 / 32: faster 4, slower 0, same 2. With bars and boxes: 2, 3, 1. So a
lower rate is no gain, and about 43 is enough: nothing shows that 65 is better than 43 (not compared directly).

The right half was chosen 12 of 15 times in the first test and 7 of 9 times in this one (19 of 24;
about 1 % by chance). Cause unknown: viewing angle, hand or habit. The first test drew sides
at random without balancing, so only questions answered on both sides hold:

- hold: overdrive against none; 4 pictures against 6; no double gain for brighter only
- open again, both answers were on the right: gain 1.5 against 3, soft against normal,
  double gain for darker only, 2 pictures against 4, 21 pictures/s in the city

Future tests must show every question with the sides both ways.

## Balanced test of colours and strength, 29 December 2026

CityDemo 2.8, 8 pairs at 32 pictures/s, every question with the sides both ways. Left 3, right 4,
same 1: no side bias this time.

| Question | first | second | same |
|---|---:|---:|---:|
| soft / normal colours | 1 | 3 | 0 |
| gain 1.5 / gain 3 | 2 | 1 | 1 |

In the detailed city mid (1.5), normal and free looked best, too. These are the defaults since 2.9.

## Overdrive (recommended experiment)

Show a pixel that has just changed with a stronger colour than wanted, until it catches up.
The colour depends on the old and the new picture. On the MQ1100 this is nearly free:

- The scene has 12 colours, so 4 bits per picture are enough. Every picture is
  drawn with byte = colour * 17 (both halves equal).
- One GPU copy joins two pictures: source = new, destination = the picture K frames
  ago, solid pattern 0F, raster operation CA (pattern ? source : destination). The
  result has the old colour in the high half and the new one in the low half. The
  engine supports all 256 three-operand operations (GE00 bits 7:0).
- The 256 palette entries hold new + gain * (new - old). Where nothing changed, old = new
  gives the plain colour. The palette must be restored afterwards.
- Cost: one copy of 25600 bytes at the measured 75 MB/s = 0.34 ms per frame.

A first-order model of a pixel (time until 90 % of a change is visible, 75 fps, best gain with less than
10 % overshoot; a model, not a measurement):

| Time constant, change | none | K = 1 | K = 4 | K = 6 |
|---|---:|---:|---:|---:|
| 80 ms, mid tones (0.35-0.65) | 185 ms | 165 | 43 | 73 |
| 80 ms, strong (0.2-0.8) | 185 ms | 179 | 154 | 117 |
| 150 ms, mid tones | 346 ms | 329 | 242 | 87 |
| 150 ms, strong | 346 ms | 341 | 323 | 305 |

So: one frame of history is not enough, about 4 to 6 are needed, and the colours must leave
room above and below (a softer palette). Too much gives inverse ghosts.
K frames need K + 3 pages (two may be on their way to the display). Drawing every second frame halves K. First find out what
else uses video memory above our three pages (USB buffers); save and restore it.

## Refresh rate

GC00 bits 27:24: 5 now (124.7 Hz calculated, 126-140 measured), 4 = 155.8 Hz,
3 = 207.8 Hz. It changes how often rows are driven, not how fast the crystal turns, so
little effect on ghosts is expected; it may reduce flicker of shades and change contrast.
The limits of the panel are unknown. Try 4 only, for a few seconds with automatic return.
Never stop the scan: direct voltage harms the crystal.

Faster addressing (several rows at once, active addressing) is what really shortened STN
response, but it is built into the row drivers and cannot be added by software.

## Free measures

- Contrast setting: it changes the panel voltage and so the response.
- Temperature: a warm panel reacts faster.
- Slower motion, less contrast between neighbouring surfaces, no thin bright lines.
- Even pacing: 75 fps on a refresh of about 130 Hz shows pictures for one or two refreshes in turn.
  A fixed two refreshes (about 65 fps) moves more evenly.

## Sources

- https://en.wikipedia.org/wiki/STN_display
- https://sid.onlinelibrary.wiley.com/doi/full/10.1002/j.2637-496X.1992.tb06185.x (active addressing)
- https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/5739803 (driving STN, frame response)
- https://testufo.com/overdrive and https://forums.blurbusters.com/viewtopic.php?t=4589 (overdrive)
- https://the-gadgeteer.com/2002/04/15/palm_m130_review/ (m130 panel)
- MQ1100 datasheet 12-00026 Rev D: GE00, CP00-CPFF, GC00, FP00.
