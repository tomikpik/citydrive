# How CityDrive works

The tricks behind a 3D town on a 2002 handheld, with measurements and dead ends. No knowledge of the Palm is needed. The unpolished details are in the [working notes](notes) and the [history](HISTORY.md).

**Contents:** [The machine](#the-machine) · [One picture](#one-picture) · [Twice the clock](#twice-the-clock) · [3D from rectangles](#3d-from-rectangles) · [Light is two bits](#light-is-two-bits) · [Overdrive for a slow display](#overdrive-for-a-slow-display) · [Photographed cars and people](#photographed-cars-and-people) · [Ground that is noise](#ground-that-is-noise) · [Music through a beeper](#music-through-a-beeper) · [Where the time goes](#where-the-time-goes) · [Measuring without slowing down](#measuring-without-slowing-down) · [What did not work](#what-did-not-work) · [Bugs worth telling](#bugs-worth-telling) · [Sources](#sources)

## The machine

| Part | What it means for the game |
|---|---|
| DragonBall VZ, 68000 family, 33 MHz | no FPU, no cache; one multiplication takes dozens of clocks. Here it is [overclocked to 66 MHz](#twice-the-clock) |
| Main memory | every 16-bit access costs 3 to 7 clocks on top of what the processor itself needs |
| MediaQ MQ1100 | fills and copies rectangles, combines them bit by bit, draws thin lines. No triangles, no scaling, no texture mapping |
| 256 KB of video memory | ten pictures of 160 × 160 bytes |
| Passive display | slow: moving things leave ghosts |
| 256 palette entries | the most useful part of all |

At 20 pictures a second, one picture may take 50 ms. That is 3.3 million clocks for everything: traffic, collisions, geometry and drawing.

## One picture

<p align="center"><img src="diagrams/picture.svg" width="960" alt="Diagram: the processor moves the town, finds what is visible, cuts polygons into rectangles and prepares sprites; the graphics chip fills, copies, adds light, joins and flips; the palette turns bytes into colours. Below, the 256 KB of video memory: six pictures, trees and clouds, ground, sprites."></p>

The processor and the chip work at the same time. While the chip makes its last copy, the processor already moves the town for the next picture.

## Twice the clock

The processor is made for 33 MHz. Here it runs at **66.3 MHz**, set by a separate tool before the game starts. That is far outside its specification, so it is an experiment on one device and not a promise for others. The graphics chip has a clock of its own and stays as it is.

It pays off almost completely. A simple test scene went from 37.5 to 75.3 pictures a second, because the processor is the bottleneck and the chip is not.

Most of the gain was then spent on looks. These are averages from real drives at 66 MHz:

| Version | Pictures a second | What was new |
|---|---:|---|
| 1.0 | 38.9 | driving through a plain town |
| 1.4 | 27.2 | patterns, trees, clouds, traffic |
| 2.0 | 30.6 to 31.6 | the same with much more assembly |
| 2.1 | 28.3 | two islands, photographed cars, night |
| 2.2 | 25.2 | Art Deco hotels, shops, things on the pavement |
| 2.4 | 24.1 | headlights, real shadows, heavy bumps |
| 2.5 | 23.9 | 32 colours, music |

The goal is to stay above 20. Most places do, a jam downtown does not: the slowest drive had 17.6. Versions 2.6 and 2.7 have not been measured yet.

## 3D from rectangles

The chip cannot draw a triangle, but it fills rectangles very quickly. So the processor walks down both edges of a polygon and sends one rectangle for every stretch of rows where the edges do not move. Upright walls become a few large pieces, slanting ones become single rows. A picture needs about 700 rectangles, and 64 % of them are one row high.

- **One write starts a fill.** Size and position sit in neighbouring registers, and writing the position starts the chip. The loop in [`trap.c`](../src/trap.c) is hand-written assembly built around that write.
- **The chip is never the limit.** It needs 2.6 ms for all rectangles of a picture that takes the processor 30.7 ms. In the logs of real drives the processor never waited for room in the chip's queue, so every optimization is about the processor.
- **Divisions come from tables.** Edge slopes and perspective use tables of reciprocals.
- **Front to back, then back to front.** First the nearest walls enter what they cover into 20 columns across the screen. Whatever is hidden behind them is dropped. The rest is drawn from far to near.
- **Pages are flipped, not copied.** Drawing always happens in a hidden page of video memory.

The first version of this renderer, written for the simple rotating city that came before the game, drew 4.2 pictures a second. The same scene later reached 75, mainly by drawing with the chip, assembly for the polygon edges, and twice the clock.

## Light is two bits

<p align="center"><img src="media/light.png" width="976" alt="Three columns: the scene without light, only the light bits, and both together. Top row a night scene with headlights, bottom row a golden hour scene with shadows"></p>

<p align="center"><i>Left: the colours alone. Middle: only the two bits for light. Right: what the display shows.</i></p>

There is no time to calculate light for each pixel, but the chip can set bits in a whole rectangle at once. Every pixel is one byte:

```
 bit   7   6     5   4     3   2   1   0
      └──┬──┘   └──┬──┘   └──────┬──────┘
    old colour   light         colour
```

- By day, the shadow of a house is a polygon drawn with the operation *"OR what is already there"*. It falls over asphalt, kerbs, road markings and cars alike.
- At night, the same two bits mean light. The cone of the headlights turns with the car, slides up walls and catches whoever stands in it.
- The palette holds a hand-picked colour for each combination. Half a step at the edges makes them look soft.

The two bits have four values: `00` is plain, `10` half and `11` full light or shade. The fourth, `01`, is not needed for light, so it holds 16 more colours. That is how the game gets 32 of them. In a shadow, an extra colour falls back to the shade of the basic one it is related to.

## Overdrive for a slow display

A pixel of this display takes much longer to change than a picture lasts. Everything that moves smears, and drawing faster does not help.

Modern monitors solve this with *overdrive*: a changing pixel is briefly pushed further than it should go. The m130 has no such thing, so the game does it with the palette:

1. Before a picture is shown, one copy inside the chip joins it with the picture from **three pictures ago**: six bits of the new one, and the two highest bits of the old one. Those two say which of four groups the old colour belonged to.
2. The byte now means "this colour, and something like that before".
3. The palette entry for each such pair is `new + 1.5 × (new − old)`, so the change is exaggerated until the pixel has caught up. Where nothing changed, the plain colour appears.

<p align="center"><img src="diagrams/overdrive.svg" width="960" alt="Diagram: two bits of the picture shown three pictures ago and six bits of the new one form the byte on the display, which the palette turns into an exaggerated colour. A chart shows that a pixel reaches the wanted brightness after about 100 ms with overdrive and takes more than 300 ms without."></p>

The whole trick is a single copy for each picture. The program that [chooses the four groups](../models/kinds.py) looks at recorded drives to see which colours really turn into each other.

There is a price: with those two bits gone, 64 states are left for colour and light. An earlier version had 16 colours and eight groups. On the real display, 32 colours looked clearly better, although some ghosts can still be seen.

The strength was picked in [side-by-side tests](notes/GHOSTING.md) on the device. Those were small tests with one pair of eyes, so take them as a direction, not as proof.

## Photographed cars and people

<p align="center"><img src="media/cars.png" width="768" alt="All seven vehicles seen from four sides"></p>

Cars used to be boxes made of polygons, and they were expensive. Now [`models/cars.c`](../models/cars.c) renders proper 3D models on a computer, from many angles and in six sizes for traffic. The paint even reflects the sky above and the ground below.

- A picture does not store colours but *"paint, step 7 of 11"*. The Palm puts in the real paint, so one model serves every colour.
- Only half a turn is stored. The other half is mirrored.
- Finished pictures stay in spare video memory, where the chip can copy them with a transparent colour. When it is full, old ones make room.
- Pedestrians, palms and sunshades work the same way. Walkers have eight poses for a step.

Real dimensions helped more than detail. One unit of the town is 21 cm, and checking everything against it revealed that the player had been 2.42 m tall.

## Ground that is noise

Texture mapping is out of reach, yet flat asphalt looks dead. The ground has a grain made from strips of [precomputed noise](../models/ground.py):

- Each row of the screen shows a strip of ground at a known distance, so the noise is averaged over exactly the area that one pixel covers there. Far away, that is much deeper than wide.
- While you drive, the game only picks other strips. The chip copies them, one row at a time.
- The copy uses *exclusive or*, and the colours are numbered so that the same flip turns asphalt into darker asphalt, grass into darker grass and sand into darker sand. One texture serves every surface.

The sky is nine shades in eight bands, mixed at the seams by a dither pattern that the chip draws for free.

## Music through a beeper

To Palm OS, the m130 can beep. The sound unit of the processor can do more: it accepts samples, with room for five of them.

- [`models/synth.py`](../models/synth.py) is a small synthesizer with detuned saws, a filter, bass, arpeggio, lead and drums with a gated snare. It renders 24 bars, and the Palm plays them as a song of 44.
- The game plays 8096 samples a second. An interrupt in [`sound.c`](../src/sound.c) delivers four at a time, about 2000 times a second. Counting instructions gives about 1 % of the processor.
- Bumps and crashes are mixed into the music, sample by sample.

## Where the time goes

The slowest drive in the log of version 2.5, measured on the Palm: on foot downtown in a traffic jam, 17.6 pictures a second. Averages for one picture:

| Part | ms |
|---|---:|
| houses | 8.0 |
| finding out what is visible | 7.9 |
| ground | 6.7 |
| windows | 6.2 |
| road markings | 4.5 |
| other cars | 3.7 |
| everything else in the scene | 14.0 |
| **scene** | **51.0** |

Moving the town, the overdrive and flipping the page add another 5.4 ms. The game never leaves things out to gain speed.

One surprise was the memory. Counting processor clocks alone explained little more than half of the time. Every access to memory costs extra, so the winning code is the one that keeps its values in registers, not the one with the fewest instructions.

## Measuring without slowing down

A profiler that slows the game down measures the wrong game. So the Palm records very little: a stopwatch for every 16th picture, and the exact state of the town for a few dozen moments, including the slowest ones.

The computer does the rest:

1. A HotSync brings the log over.
2. [`drive_report.py`](../tests/drive_report.py) runs the same compiled 68000 code in an emulator and draws the same pictures again.
3. The emulator counts clocks and memory accesses with prices that were measured on the real device.

For the drives of version 2.0 it said 27.9 ms a picture. The Palm had needed 28.3. That makes it possible to try an idea in the evening and know what it costs without touching the Palm.

Most tests need no Palm either. A [small model of the graphics chip](../tests/mq_model.h) lets the whole game run on a computer: thousands of pictures of random drives must look the same with and without hiding, and the compiled code must draw what the C code draws.

## What did not work

| Idea | What happened |
|---|---|
| Matrix multiplication on the graphics chip | It has nothing that multiplies. All multiplications of a picture take only 1.5 ms anyway |
| Distant houses kept as pictures | At full speed they are 2.2 pixels off after three pictures, and would jump |
| A table of what is visible from each street | Only 1 of 10 blocks in view is hidden completely, so there is little to gain |
| Walls with photo textures | Copying the pixels alone would take 28 ms |
| Skipping hidden polygons one by one | Finding them cost 3.3 ms and saved 2.3 |
| Drawing only what changed | The camera always moves, so everything changes |
| The chip's own pattern as asphalt | It repeats every 8 pixels and looks like stripes |

## Bugs worth telling

- **The boot loop.** Palm OS also calls every program after a HotSync, without preparing its variables. An early version touched them anyway and crashed. The Palm restarted, called the program again, and crashed again. The way out was a reset with the upper scroll button held. The game now [checks the reason for the call](../src/start.c) before anything else.
- **The road that kept moving.** Pushing against a wall, the car stood still but the asphalt rolled on: the texture followed the wheels, not the car.
- **The stripe on the road.** Now and then a band of wrong colours travelled along with the ground. A memory test at the start wrote over the last row of the finished texture.
- **Calls that do not reach.** A short call of this processor reaches 32 KB, and the game is three times as long. A [script](../scripts/link_order.py) looks for an order of the files that keeps callers near, and [another one](../scripts/far_calls.py) rewrites the calls that remain.

## Sources

- [Outdoor lighting](https://iquilezles.org/articles/outdoorslighting) by Inigo Quilez: warm sun, blue shadows
- [Measuring the perceived visual realism of images](https://techreports.cs.unc.edu/papers/03-031.pdf) by Paul Rademacher: soft shadows and rough surfaces count more than detail
- [The Another World polygon renderer](https://fabiensanglard.net/another_world_polygons) by Fabien Sanglard
- [Quake's hidden surface removal](https://www.gamedev.net/tutorials/programming/graphics/quake-hidden-surface-removal-r656) by Michael Abrash
- [Display overdrive explained](https://testufo.com/overdrive) by Blur Busters
- MediaQ MQ1100/MQ1132 datasheet and the Motorola MC68VZ328 user's manual

More links are in the [working notes](notes/RENDERING.md).
