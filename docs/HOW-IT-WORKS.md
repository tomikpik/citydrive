# How CityDrive works

How a 3D town runs on a 2002 handheld that was made for calendars. No knowledge of the Palm is needed. More detail is in the [working notes](notes), what changed from version to version in the [history](HISTORY.md).

**Contents:** [The machine](#the-machine) · [One picture](#one-picture) · [Twice the clock](#twice-the-clock) · [3D from rectangles](#3d-from-rectangles) · [Light is two bits](#light-is-two-bits) · [Overdrive for a slow display](#overdrive-for-a-slow-display) · [Photographed cars and people](#photographed-cars-and-people) · [Ground that is noise](#ground-that-is-noise) · [A town in 3 KB](#a-town-in-3-kb) · [From the street to the whole town](#from-the-street-to-the-whole-town) · [Music through a beeper](#music-through-a-beeper) · [Living inside Palm OS](#living-inside-palm-os) · [Where the time goes](#where-the-time-goes) · [Measuring without slowing down](#measuring-without-slowing-down) · [Why not simply…](#why-not-simply) · [Sources](#sources)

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

It pays off almost completely: a test scene runs at 37.5 pictures a second with 33 MHz and at 75.3 with 66 MHz. The processor is the bottleneck, the chip is not.

Real drives average **24 pictures a second**. An open road reaches 37, a walk through a downtown traffic jam 17.6 (12 drives on a real m130, version 2.5). The game never leaves things out to gain speed.

## 3D from rectangles

The chip cannot draw a triangle, but it fills rectangles very quickly. So the processor walks down both edges of a polygon and sends one rectangle for every stretch of rows where the edges do not move. Upright walls become a few large pieces, slanting ones become single rows. A picture needs about 700 rectangles, and 64 % of them are one row high.

- **One write starts a fill.** Size and position sit in neighbouring registers, and writing the position starts the chip. The loop in [`trap.c`](../src/trap.c) is hand-written assembly built around that write.
- **The chip is never the limit.** It needs 2.6 ms for the rectangles of a picture that keeps the processor busy for more than 30 ms. In the logs of real drives the processor never waits for room in the chip's queue, so every optimization is about the processor.
- **Divisions come from tables.** Edge slopes and perspective use tables of reciprocals.
- **Front to back, then back to front.** First the nearest walls enter what they cover into 20 columns across the screen, and whatever is hidden behind them is dropped. The rest is drawn from far to near.
- **Pages are flipped, not copied.** Drawing always happens in a hidden page of video memory.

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

Modern monitors solve this with *overdrive*: a changing pixel is briefly pushed further than it should go. The m130 has no such thing, but its palette can do the same:

1. Before a picture is shown, one copy inside the chip joins it with the picture from **three pictures ago**: six bits of the new one, and the two highest bits of the old one. Those two say which of four groups the old colour belonged to.
2. The byte now means "this colour, and something like that before".
3. The palette entry for each such pair is `new + 1.5 × (new − old)`, so the change is exaggerated until the pixel has caught up. Where nothing changed, the plain colour appears.

<p align="center"><img src="diagrams/overdrive.svg" width="960" alt="Diagram: two bits of the picture shown three pictures ago and six bits of the new one form the byte on the display, which the palette turns into an exaggerated colour. A chart shows that a pixel reaches the wanted brightness after about 100 ms with overdrive and takes more than 300 ms without."></p>

The whole trick is a single copy for each picture. The program that [chooses the four groups](../models/kinds.py) looks at recorded drives to see which colours really turn into each other.

There is a price: with those two bits gone, 64 states are left for colour and light. The menu offers the other compromise, too: 16 colours and eight groups, so coarser colours but a more exact overdrive.

The factor 1.5 comes from [side-by-side tests](notes/GHOSTING.md) on the device, with one pair of eyes.

## Photographed cars and people

<p align="center"><img src="media/cars.png" width="768" alt="All seven vehicles seen from four sides"></p>

A car made of polygons is expensive and still looks like a box. So [`models/cars.c`](../models/cars.c) renders detailed 3D models on a computer, from many angles and in six sizes for traffic. The paint even reflects the sky above and the ground below.

- A picture does not store colours but *"paint, step 7 of 11"*. The Palm puts in the real paint, so one model serves every colour.
- Only half a turn is stored. The other half is mirrored.
- Finished pictures stay in spare video memory, where the chip can copy them with a transparent colour. When it is full, old ones make room.
- Pedestrians, palms and sunshades work the same way. Walkers have eight poses for a step.

Everything has its real dimensions. One unit of the town is 21 cm, and cars, doors, storeys and people are all measured in it. That does more for realism than detail.

## Ground that is noise

Texture mapping is out of reach, yet flat asphalt looks dead. The ground has a grain made from strips of [precomputed noise](../models/ground.py):

- Each row of the screen shows a strip of ground at a known distance, so the noise is averaged over exactly the area that one pixel covers there. Far away, that is much deeper than wide.
- Which strips are shown depends on the place in the town, so the grain lies still on the road and rolls by at exactly the speed of the car. The chip copies them, one row at a time.
- The copy uses *exclusive or*, and the colours are numbered so that the same flip turns asphalt into darker asphalt, grass into darker grass and sand into darker sand. One texture serves every surface.

The sky is nine shades in eight bands, mixed at the seams by a dither pattern that the chip draws for free.

## A town in 3 KB

The town has 32 × 32 blocks, and all of it fits in 3 KB: two bytes for a block, plus a small table. They say what stands there, which streets run beside it and how high the ground is. The rest follows from the type and the number of the block: windows, colours, shops, lamps, palms.

- **People are not stored at all.** Where a walker is follows from the number of the block and the clock, so a street can be left and found again with everybody in the right place.
- **Traffic lives around the player.** Ten cars exist, all within about 110 m. They run on rails from crossing to crossing, give way and wait for each other.
- **Bumps leave the rails.** For a crash, two cars become rigid bodies with mass and moment of inertia. They exchange momentum at the point where they touch, spin, and are slowed by their tyres. Afterwards the driver steers back to the lane.

The town itself is drawn with letters in [`make_map.py`](../tests/make_map.py): `H` is a hotel, `T` a tower, `~` the sea.

## From the street to the whole town

<p align="center"><img src="media/flight.png" width="976" alt="Six pictures of one flight: behind the car, looking north down the street, just above the road, over the roofs, high above downtown, and the tilted map with names and buttons"></p>

<p align="center"><i>The first two pictures come from the street view, the other four from the map.</i></p>

A tap on the small map lifts the camera from behind the car to a view of the whole town, in one movement. Two different renderers share this flight:

- **The street view** looks in any direction and knows windows, shadows and people, but it only sees a few blocks.
- **The map** draws houses as boxes with stripes for windows, but as many of the 1024 blocks as fit in the picture. It can tilt by 62°, but it never turns: north is always up.

Not turning is what makes the map affordable. All streets run north to south or east to west, so everything along one east-west line is equally far away. One division gives the scale of the whole line, and each further crossing on it costs one addition. Rows are drawn from far to near, and each row from both sides towards the middle. That is always the right order, without sorting and without a depth buffer.

The change between the two takes place in mid-air. For the first 0.6 seconds the street view backs away from the car and swings round until it looks north. At that moment the map, tilted until it is nearly horizontal, shows the same street in the same size from nearly the same height, and takes over. From there the distance is doubled again and again, not increased in equal steps, and the pull gets gentler towards the end. The way back is the same function with time running backwards.

## Music through a beeper

To Palm OS, the m130 can beep. The sound unit of the processor can do more: it accepts samples, with room for five of them.

- [`models/synth.py`](../models/synth.py) is a small synthesizer with detuned saws, a filter, bass, arpeggio, lead and drums with a gated snare. It renders 24 bars, and the Palm plays them as a song of 44.
- The game plays 8096 samples a second. An interrupt in [`sound.c`](../src/sound.c) delivers four at a time, about 2000 times a second. Counting instructions gives about 1 % of the processor.
- Palm OS has a clock interrupt of its own that can take longer than two samples last. The game sees it first, fills up the sound unit, and only then passes it on.
- Bumps and crashes are mixed into the music, sample by sample.
- The tones end at about 2.5 kHz and start at 170 Hz: above, the low sample rate would add false tones, and below, the tiny speaker only rattles.

## Living inside Palm OS

The game takes over the graphics chip, the palette and the sound unit, but Palm OS keeps running underneath.

- **Everything is borrowed.** The game notes what the chip was set to. When Palm OS wants to show something, it gets its own page, colours and registers back, and the game goes on afterwards.
- **Calls without variables.** Palm OS calls every program after a HotSync or a reset, just to inform it, and does not prepare its variables for that. So [`start.c`](../src/start.c) looks at the reason for the call before anything else is touched.
- **Code in two halves.** A piece of a program can have 64 KB, and a short call of this processor reaches 32 KB. The game has about 100 KB of code. One [script](../scripts/link_order.py) looks for an order of the files that keeps callers near, and [another one](../scripts/far_calls.py) rewrites the calls that remain.
- **An interrupt on its own.** Programs run directly from write-protected storage, and during an interrupt the registers belong to anybody. So the sound interrupt is copied into ordinary memory together with its variables, and finds them by its own address.

## Where the time goes

The hardest case, measured on the Palm with version 2.5: on foot downtown in a traffic jam, 17.6 pictures a second. Averages for one picture:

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

Moving the town, the overdrive and flipping the page add another 5.4 ms.

Counting processor clocks alone explains little more than half of this time. The rest is memory: every access costs extra. The fastest code here is the code that keeps its values in registers, not the one with the fewest instructions.

## Measuring without slowing down

A profiler that slows the game down measures the wrong game. So the Palm records very little: a stopwatch for every 16th picture, and the exact state of the town for a few dozen moments, including the slowest ones.

The computer does the rest:

1. A HotSync brings the log over.
2. [`drive_report.py`](../tests/drive_report.py) runs the same compiled 68000 code in an emulator and draws the same pictures again.
3. The emulator counts clocks and memory accesses with prices that were measured on the real device.

The prediction is good. For recorded night drives, both the emulator and the stopwatch on the Palm say 34.3 ms a picture. So the cost of an idea is known before it ever runs on the Palm.

Most tests need no Palm either. A [small model of the graphics chip](../tests/mq_model.h) lets the whole game run on a computer: thousands of pictures of random drives must look the same with and without hiding, and the compiled code must draw what the C code draws.

The [browser version](https://tomikpik.github.io/citydrive/) stands on the same model. The game's C code is compiled to WebAssembly as it is; only the main program is different ([`web/demo.c`](../web/demo.c)). A computer display is fast, so the page shows every pixel in its final colour and leaves the overdrive out.

## Why not simply…

| The obvious idea | Why the game does without it |
|---|---|
| let the graphics chip multiply matrices | it has nothing that multiplies, and all multiplications of a picture take only 1.5 ms |
| keep distant houses as pictures | at full speed they are 2.2 pixels off after three pictures, and would jump |
| store what is visible from each street | only 1 of 10 blocks in view is hidden completely |
| put photos on the walls | copying the pixels alone takes 28 ms |
| test every polygon for being hidden | finding them costs 3.3 ms and saves 2.3 |
| draw only what has changed | the camera always moves, so everything changes |
| use the chip's own patterns for asphalt | they repeat every 8 pixels and look like stripes |
| use two bytes for a pixel | twice the memory to move, and no palette: no overdrive and no light by a single OR |

## Sources

- [Outdoor lighting](https://iquilezles.org/articles/outdoorslighting) by Inigo Quilez: warm sun, blue shadows
- [Measuring the perceived visual realism of images](https://techreports.cs.unc.edu/papers/03-031.pdf) by Paul Rademacher: soft shadows and rough surfaces count more than detail
- [The Another World polygon renderer](https://fabiensanglard.net/another_world_polygons) by Fabien Sanglard
- [Quake's hidden surface removal](https://www.gamedev.net/tutorials/programming/graphics/quake-hidden-surface-removal-r656) by Michael Abrash
- [Display overdrive explained](https://testufo.com/overdrive) by Blur Busters
- MediaQ MQ1100/MQ1132 datasheet and the Motorola MC68VZ328 user's manual

More links are in the [working notes](notes/RENDERING.md).
