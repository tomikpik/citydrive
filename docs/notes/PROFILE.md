# Where the time of a CityDrive picture goes

*Working notes, kept as they were written while the game was made. Logs named `backups/...` and the earlier test programs
CityDemo and M130Bench are not in this repository. For a readable tour see [HOW-IT-WORKS](../HOW-IT-WORKS.md).*

Measured on the m130 at 66.3 MHz with CityDrive 1.6 "Profile", 2026-12-29. Log, emulator numbers and report:
`backups/citydrivelog-014826`. How to repeat: docs/HISTORY.md. ("Profile" was removed in 2.1, sources in `backups/citydrive-v2.0`.)

## Memory (clocks of 15.08 ns, on top of those of the 68000)

| Access | Extra clocks for a 16-bit word |
|---|---:|
| code, one word after the other | 2.9 |
| `movem` of 8 registers | 2.3 |
| single long read / written in RAM | 5.1 / 4.1 (average, with its code) |
| single word read in RAM | 6.6 |
| video memory read / written | 5.0 / 4.0, the same as RAM |
| chip register read | 5.6 |

A run of accesses to one place is cheap, a change between code and data dear: keep values in registers, load and
store in groups. Distance (same long or 4 KB apart) does not matter. In the scene an access costs 3.5 clocks (53 ns) on
average; with that the emulator explains 56 of the 64 places within 1 %.

## A picture: 30.7 ms scene, 1.5 ms the rest

Calculating 18.1 ms, waiting for memory 11.0, chip registers 0.4, not explained 1.1. The chip alone needs 2.6 ms for the
704 rectangles; the CPU never waits for it. A copy with a transparent colour takes about 0.11 us a pixel in the chip.

| Left out | saves ms | | Left out | saves ms |
|---|---:|---|---|---:|
| houses (windows 3.9, curtains and roofs 1.2 of it) | 8.3 | | trees, lamps | 1.6 |
| road marks | 4.0 | | shadows | 1.1 |
| cars | 3.3 | | people | 0.7 |
| ground | 2.8 | | sky | 0.5 |
| slabs | 2.5 | | soft shades | 0.4 |
| grains | 1.8 | | everything | 25.3 |

Hiding saves 0.8 ms. By kind of code (accesses): polygon filler 34 %, C code 35 %, projection 9 %, windows 8 %.

## Hiccups

In 8 of 192 pictures something takes 13 to 20 ms more, in any phase, about once in 0.8 s. The slowest pictures of all
versions show it too (1.0: 50 ms at 25.7 on average). Cause unknown. To check: the battery test of Palm OS, which
M130Bench runs at half speed on purpose. CityDrive 1.7 looks for it ("gaps" in the log of a profile).

## Since 1.9: every drive measures itself

`watch.c` and `tests/drive_report.py`, see docs/HISTORY.md. "Profile" is only needed for prices of memory and chip and for gaps.

## CityDrive 1.7 on the Palm (2026-12-29, `backups/citydrivelog-180809`)

Two long drives: 28.6 and 27.8 fps (seconds 24 to 36), detail 52 %. us a picture: move 1650, scene 31574 and 32515, join 985, signs 550, flip 180.
40 of 2500 pictures over 40 ms, slowest 45.6.

- **engine 2f, not 3f: `ArtTest` refused the line command**, so the joints between slabs were drawn as thin polygons, as in 1.6. Patterns, shadows, copies and road
  rows work. The first of the ten test lines is right (C000 3000 0E00 01C0 0030 000C: 14 pixels, 13 to the right, 5 down), so another direction or
  the clipping differs from the model. The log does not say which. Next version: log the number of the line that fails.
- **Gaps:** in 10 s without drawing nothing longer than 2.5 ms (battery test), 0.5 % lost in all. So neither the battery test nor another interrupt
  of an idle Palm explains the pictures that take 13 to 20 ms more. The slowest places of a 1.9 drive should tell.
- The profile was stopped by a tap in run 9 of 54, so there are no times by part. Since 1.9 a normal drive gives them.

## CityDrive 1.9 on the Palm (2026-12-29, `backups/citydrivelog-181953`, `report.txt` and `slowest.png` there)

The stored pictures of the own car work on the device: painted in 1 and 6 % of the pictures, 0.1 and 0.5 ms on average. Two drives: 32.6 fps
(5760 pictures, scene 27.0 ms, detail 92 %) and 28.1 fps (2080, scene 31.7, busier: other cars close by, on foot; detail 56 %). For the second the model with the flags of this chip (2f) says 30.5 ms, the Palm 32.1.

- **No interruptions:** all 12 slowest places (36 to 46 ms) are explained by the model within 5 ms, so they are heavy pictures, not hiccups. Five have
  other cars close by (4.8 to 7.8 ms for these alone), six many windows (5.0 to 7.3).
- Polygon filler 8.4 ms (28 %, assembly, about 90 polygons): marks and joints 2.3, patterned walls and roofs 2.1, ground 2.0, slanting windows 1.1, walls 0.7.
- C: `StreetDraw` 2.6 (1.1 of it in "what is seen"), `Windows` 1.1, `Faces` 1.0, `Hidden` 0.6, `Joints` 0.6, `Traffic` 0.5, `Line` 0.5, `Cover` 0.4.
- Chip lines would save 0.8 ms of the 2.5 for slabs. Driving ("move") takes 2.1 ms; the model of `CarMove` says 1.3, 0.7 of it traffic.

## CityDrive 2.0, model only (2026-12-29)

78 places of the real 1.9 drives, flags 2f, ms a picture: 28.37 -> 25.76; the 24 slowest 36.26 -> 33.19; worst 43.9 -> 40.2.

| Part | 1.9 | 2.0 |
|---|---:|---:|
| what is seen | 4.37 | 3.54 |
| windows | 3.53 | 2.99 |
| trees, people | 1.49 | 1.08 |
| other cars | 2.12 | 1.89 |
| sort cars | 0.77 | 0.63 |

Not changed much: houses 3.64, marks 2.71, ground 2.32, slabs 2.08 (1.71 with chip lines), curtains and roofs 1.02.
Largest item left: setting up polygons in `TrapPoly`, 4.9 ms for about 206 edges a picture.

## CityDrive 2.1, model only (2026-12-29)

New measure: 16 short drives, on foot and by car, straight and in curves, picture after picture, so that the pictures of cars and people made on
the way count too (about 2 a picture, 0.7 ms each). Standing places hid that. ms a picture: 31.26 -> 29.83, slowest tenth 46.1 -> 44.8.

| Part | ms |
|---|---:|
| ground (hills: 9) | 5.5 |
| what is seen | 5.0 |
| houses, windows, roofs | 5.3 |
| trees, people | 2.4 |
| marks | 2.4 |
| cars, own car | 3.1 |
| find blocks | 1.6 |

- Divisions for long edges in `TrapPoly` cost 0.02 ms: a table for them is not worth it. Its set-up (about 3 ms) is spread evenly.
- The automatic detail saves only 0.4 ms now; only 2 of 15 blocks are hidden as a whole. No single large item is left.

## CityDrive 2.0 on the Palm (2026-12-29, `backups/citydrivelog-204116`)

Two drives: 30.6 and 31.6 fps, detail 88 and 99 %, 22 of 1024 and 4 of 4368 pictures over 40 ms. Beside the scene 3.4 to 3.7 ms a picture (move 1.7 to 1.9,
join 1.0, signs 0.6, flip 0.2). **The model is right:** scene measured 28.3 ms, model 27.9 (1.4 % less), every phase within 0.2 ms.
Chip lines: all eight directions work; cutting off on the right does not, such a line goes on in the next row ("wrong line 8"). `Line` avoids that.

## CityDrive 2.1.2 on the Palm (2026-12-29, `citydrivelog-210635`)

7000 pictures in 247 s: 28.3 fps, seconds from 18 to 50, 1062 pictures (15 %) over 40 ms, slowest 54.5 ms, detail 64 %. Beside the scene 5.1 ms a picture:
move 3.3 (2.0: 1.7), join 1.0, signs 0.6, flip 0.2. Scene measured 29.5 ms, model 29.4. Engine 7f, lines 2ff as before; menu 21 fps.
Slow is the hilly downtown (x 1000 to 1250, z 1250 to 3300): scene 35 to 44 ms at detail 0, 53 at worst. Against the fast half of the samples the heavy ones spend
more on houses (+3.5 ms), ground (+2.9), windows (+2.6), slabs (+1.9), marks (+1.8), curtains and roofs (+1.6), other cars (+1.2), what is seen (+1.2).
Until this version the report called every picture "on foot" from 2.1 on: it read the wrong byte of `Car` (now 104).

## CityDrive 2.2 and 2.2.1, model only (2026-12-29)

16 short drives of 19 pictures on the new map: 34.19 ms a picture, slowest tenth 44.1, worst 47.3; before the new houses and things 32.83. Right names of the functions since
`drv.fun` (the second part of the program also begins at address 0 and its names got mixed in):

| Phase | ms | mostly |
|---|---:|---|
| what is seen | 6.2 | `Plot` 1.5 (14.7 blocks), `StreetDraw` itself 1.4, `StreetUpright` 0.6, `Point` 0.6, `StreetSquare` 0.5 |
| ground | 4.7 | `TrapPoly` 2.4 |
| houses | 4.3 | `TrapPoly` 2.8 |
| all | 34.2 | `TrapPoly` 9.1, `StreetDraw` 3.1, stored pictures 2.6 (`StreetRun`, `StreetRunBack`, `Paste`), `StreetWindows` 1.5, `Plot` 1.5 |

- Only 2.8 of 14.7 blocks turn out to be hidden wholly: a quicker test before `Plot` would win next to nothing.
- 1.6 stored pictures are made a picture (4000 pictures of driving): own car 0.27 of 1152 pixels, cars 0.52 of 479, people 0.56 of 89, sunshades 0.21 of 339; most because the angle, the step or the distance changed.
- A step of the town: 2.2 ms, `TrafficMove` 1.0, the rest in small pieces.

## CityDrive 2.6, model only (2026-12-30)

The same 304 pictures, 32 colours, cars with 11 steps of paint (shorter runs in the stored pictures):

| | mean | slowest tenth | slowest |
|---|---|---|---|
| golden hour | 37.71 | 48.79 | 52.8 |
| night | 35.40 | 45.15 | 49.6 |

## CityDrive 2.5, model only (2026-12-30)

304 pictures as below, ms a picture, slowest tenth, slowest:

| | mean | slowest tenth | slowest |
|---|---|---|---|
| golden hour, 16 colours (= 2.4) | 36.31 | 46.51 | 50.0 |
| golden hour, 32 colours | 37.48 | 48.29 | 51.9 |
| night, 16 colours | 36.21 | 45.61 | 49.2 |
| night, 32 colours | 35.17 | 44.61 | 48.7 |

The soft edge of the shadows costs 0.6 to 0.8 ms by day; at night light without dots saves 0.9 (marks 3.66 -> 2.79). The music comes on top: about 1 % (330 clocks, 2024 times a second), counted, not measured.
Decision: no more work on speed for shades and sky.

## CityDrive 2.5 on the Palm (2026-12-30, `backups/citydrivelog-014907`)

- Sound: 7740 to 8180 samples a second (8096 wanted), stopped 0 times in every drive. The crackling did not come from long gaps.
- Drives had 20 to 37 fps on average. The last one, on foot in a traffic jam downtown, only **17.6 fps** (seconds from 13 to 20, slowest picture 88.5 ms): scene 51.0 ms,
  of it houses 8.0, what is seen 7.9, ground 6.7, windows 6.2, marks 4.5, other cars 3.7. 23 of its pictures drawn again: model 55.0 ms. FIFO waits 0.

2.6 was put on the Palm on 2026-12-30; no log yet.

## CityDrive 2.4 on the Palm (2026-12-30)

| light | pictures | fps | scene | seconds |
|---|---|---|---|---|
| golden hour | 6592 | 26.4 | 32.98 ms | 17 to 65 fps |
| noon | 484 | 31.9 | 27.19 | 18 to 58 |
| after dark | 1976 | 25.4 | 34.61 | 16 to 32 |

2.2 had 25.2 and 25.3 fps. Model and stopwatch agree after dark: 34.3 ms both. Pictures below 20 fps, after taking off the one false count a second: about 10, 6 and 7 %. The slowest one drawn again took 58.1 ms (3085, 2353, on foot: ground 10.5, houses 8.8). FIFO waits 0: the chip waits for the CPU, never the other way round. Played on the Palm it looks good, and the speed does not hurt the game.

## CityDrive 2.4, model only (2026-12-30)

304 pictures of recorded drives, golden hour, the chip as in the log of the device (all abilities, no lines cut off at the right):

| | average | slowest tenth | slowest |
|---|---|---|---|
| 2.3 | 35.86 ms | 46.76 | 50.4 |
| 2.4 with all new things, before making it faster | 38.94 | 50.49 | 54.2 |
| 2.4 | 36.31 | 46.53 | 50.1 |

About 4 to 5 ms a picture come beside the scene. **The limit of 20 fps (50 ms altogether) is not kept everywhere:** 34 of the 304 pictures take more than 45 ms, 8 more than 47. Two of these eight take 50 ms, with a car close by that is painted anew for every picture. The work on speed was stopped here on purpose. Next would be: large cars that are cut off at the side of the picture, `see`, `ground`. After dark it was measured only before the last steps (37.88 / 48.11 / 52.4).

The 35.20 ms for 2.3 below were measured with the abilities of the chip set wrongly (no lines); 35.86 is right.

## CityDrive 2.3, model only (2026-12-29)

The same 16 drives, with ten cars instead of twelve: 35.20 ms at the golden hour, 34.89 at noon, 33.75 at night; slowest tenth 45.7, worst 49.3. The step of the town 1.88 ms (2.22).

| Phase | first try, ms | now, ms | what was saved |
|---|---:|---:|---|
| all | 37.01 | 35.20 | |
| houses | 5.75 | 4.73 | bands on a wall only where the house across the street really shades it |
| windows | 3.81 | 3.52 | deeper panes only near, and farther away only on the sides in the sun |
| sky | 0.60 | 0.51 | patterns stored as the chip takes them |
| other cars | 1.64 | 1.36 | ten instead of twelve |

Bumps, sliding cars and people run over are in none of these drives: their cost is not measured yet.
