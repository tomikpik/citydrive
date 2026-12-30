# Rendering tricks for the Palm m130

*Working notes, kept as they were written while the game was made. Logs named `backups/...` and the earlier test programs
CityDemo and M130Bench are not in this repository. For a readable tour see [HOW-IT-WORKS](../HOW-IT-WORKS.md).*

Our own scene was measured on the computer over the 64 orbit views (averages per
frame). Speed on the Palm is in the next section.

| Measured | Value |
|---|---:|
| Polygons facing the camera | 58 |
| of them completely hidden | 26 (45 %) |
| Pixels filled / pixels on the screen | 2.05 |
| Rectangles sent to the GPU | 403 |
| Polygons / rectangles left by our hidden-polygon test | 42 / 352 |
| Pixels that change from frame to frame | 29 %, in 109 of 160 rows |

What matters depends on who fills the pixels. For the GPU a pixel is nearly free
and a polygon edge costs CPU time; for the CPU both count.

## Measured on the Palm (CityDemo 2.2, 2026-12-28)

Raw log: `backups/citylog-231902`. Frames per second and, at 66.3 MHz, milliseconds
per frame:

| Mode | 33 MHz | 66.3 MHz | geometry | drawing |
|---|---:|---:|---:|---:|
| Old: CPU, OS draw | 4.2 | 8.6 | in drawing | 110.6 |
| Fast CPU, OS draw | 13.0 | 26.1 | 5.3 | 28.4 |
| Fast CPU, copy+flip | 12.9 | 25.9 | 5.3 | 28.3 |
| Fast CPU in video | 14.9 | 29.4 | 5.3 | 28.3 |
| GPU + flip | 25.8 | **50.2** | 5.3 | 13.2 |
| GPU, skip hidden | 24.5 | 48.8 | 8.7 | 10.9 |

- The CPU waits only 0.3 ms per frame for the GPU, so the GPU is not the limit.
- Skipping hidden polygons costs 3.3 ms of geometry and saves 2.3 ms of drawing: a
  small loss in this form.
- The raw test sends a small rectangle in about 4 us, so 403 rectangles need about
  1.6 ms. Most of the 13.2 ms is therefore the CPU computing polygon edges.
- GPU fill 136 MB/s, copy 75 MB/s, the same at both clocks; burst 8 brings at most 2 %.
  CPU to video 6.1 MB/s at 66.3 MHz. No wrong pixels.
- Refresh measured 129-134 Hz (calculated 124.7).
- Above 50 fps `GfxFlip` must be reworked: it waits for a refresh whenever two flips
  are less than two 10 ms ticks apart.

## Version 2.3 on the Palm

Raw log: `backups/citylog-233656`. No wrong pixels.

| | 33 MHz | 66.3 MHz | geometry | drawing |
|---|---:|---:|---:|---:|
| GPU + flip | 37.5 | **75.3** | 4.6 ms | 7.9 ms |
| GPU, skip hidden | 36.6 | 73.6 | 6.0 ms | 6.9 ms |

Two starts were refused with check 3: the bitmap of the Palm OS screen was not at
C800 in video memory. The likely reason is WinScreenLock, which moves the screen;
2.4 accepts any place, logs it and holds the chip only while drawing.

Confirmed with 2.4 (`backups/citylog-234119`): the screen lay at 00000 instead of 0C800,
both runs finished, 75.4 fps at 66.3 MHz and 37.4 at 33 MHz over one whole turn, no wrong
pixels. That WinScreenLock is what moves it is still an assumption.

## What changed in 2.3

Thousands of 68000 cycles per frame in the emulator, which has no memory wait states;
the Palm needed about 1.6 times as many for 2.2:

| | 2.2 | 2.3 | 2.3, skip hidden |
|---|---:|---:|---:|
| geometry | 228 | 181 | 231 |
| drawing | 530 | 308 | 272 |
| together | 758 | 489 | 503 |

- The whole polygon filler is assembly (`trap.c`), slopes come from a table of 65536/n.
- Corners are projected with a table of 125*32768/z instead of divisions.
- Hidden test per building (rectangle around it, 8-pixel columns) instead of per
  polygon: 47 polygons left instead of 42, but much cheaper. Still no gain in this scene.
- The picture differs from the reference by 4.5 pixels of 25600 on average (worst 11) on
  the orbit. From arbitrary places about 1 % of views differ by more than 60 pixels:
  walls seen exactly edge-on from very near.
- `GfxFlip` waits only if no refresh has begun since the last flip.
- The demo turns once in 10 s at any frame rate. Before, it turned one 64th per frame:
  at 50 fps once in 1.3 s, which the slow LCD smears.
- The CPU drawing modes are gone from the application (they remain in the host tests).

## Not drawing what cannot be seen

| Trick | State | Remark |
|---|---|---|
| Back faces | done | comparing the camera with the wall position |
| Outside the screen | done | bounding box |
| Hidden by nearer buildings | **new in 2.1** | near to far; each 4-pixel column remembers the rows surely covered |
| Exact coverage (c-buffer, s-buffer, Quake's sorted spans) | not planned | draws each pixel once, but all edges are still computed and the picture needs about 930 spans instead of 350 rectangles; useful for CPU filling only |
| Precomputed visibility (PVS) | for a bigger city | list of visible blocks per street cell, computed on the computer |
| Drawing only changes | not for a moving camera | needs bookkeeping for three pages; good for a fixed view, HUD, menus |
| Static background in a spare page | for a fixed view | Another World kept backgrounds in extra framebuffers |

## Cheaper computation

- Done: 16-bit fixed point, sine table, shared corners by additions, one-instruction
  division, remembering last frame's depth order.
- Next: reciprocal table instead of three divisions per corner; assembly for the
  polygon edge loop; fewer details far away (lots without edges, joined blocks).

## Cheaper pixels

- Done: whole rectangles, 32-bit writes, page flipping without a copy.
- Free on this GPU: 8x8 two-colour patterns, so dithered shades cost the same as a
  flat colour (GE10-GE13).
- The display controller can double pixels in both directions (GC00 bits 14 and
  15): 80x80 drawing, a quarter of the pixels. Helps CPU filling, looks coarse.
- Interlacing (every other row per frame) suits the slow STN panel, but helps the GPU
  path little because its cost is per rectangle.

## Order of work after the first log

1. Geometry is the largest part: reciprocal table, less detail in the distance.
2. Drawing is the largest part: assembly edge loop, better hidden test.
3. Waiting for the GPU is large: memory burst and memory clock tests.

## Sources

- Abrash, Quake's hidden-surface removal: https://www.gamedev.net/tutorials/programming/graphics/quake-hidden-surface-removal-r656
- Nettle, s-buffer FAQ: https://www.gamedev.net/tutorials/programming/graphics/s-buffer-faq-r668/
- C-buffers and z-buffers: https://flipcode.com/archives/C-Buffers_And_Z-Buffers.shtml
- Sanglard, Another World polygons: https://fabiensanglard.net/another_world_polygons
- MQ1100 datasheet 12-00026 Rev D, chapters 4.9 and 4.11.

## Detailed city (CityDemo 2.8, `town.c`)

Goal: about 30 even pictures per second instead of the highest number. Emulator without wait
states, one picture on average: first version 2105 kcycles, now 1223 (slowest view 1420). The device
needed about 1.7 times the emulator's time for the simple city, and did so again: at 66.3 MHz 31.4
pictures/s free (31.3 ms a picture, slowest 37.0 ms), 25.3 with the even pace, which had to fall
back to five refreshes. Free looks better.

- A window is one GPU rectangle. Along a wall, view coordinates grow by constant steps; one
  table value per side of a column gives its place and all heights. On slanting walls a window is cut
  into up to four upright slices.
- Heights of corners are computed once and shared by walls, roofs and shadows.
- Walls first, then all windows: fewer changes of colour.
- Buildings beyond 340 units have fewer windows, no door, roof rim, roof box or shadow.
- Leaving out covered buildings gained nothing: from above almost all of them are visible.
- Assembly: projection of corners (`TownUpright`) and columns of windows (`TownPanes`);
  `make emu-test` compares 64 views with the C code, pixel by pixel.
- The orbit never comes closer than 32 units to anything, so there is no near clipping. A free
  camera would need it.

## Research for CityDrive 1.7 (2026-12-29)

Save the CPU, not the chip: the chip needs 2.6 ms of a 30.7 ms scene (docs/notes/PROFILE.md).

**Matrix multiplication on the chip: not possible and not worth it.** By the datasheet the engine
fills, copies, applies patterns and draws lines 1 pixel wide; no multiply, triangle or scaling is documented. A picture has 2095
multiplications and 77 divisions (emulator, 10 places), about 1.5 ms or 5 % at the measured prices.

Scene cost by distance (emulator shares of 30.7 ms, city units): houses 200 and farther 4.0 ms (280 and farther 2.1);
marks 120 and farther 0.8 ms, slabs 0.1. So simpler far marks and joints save at most 0.9 ms, not the 2 ms first guessed.

Four techniques were looked at. Two were dropped after measuring in the emulator (2026-12-29):

| Technique | Costs now | Result |
|---|---:|---|
| Far houses kept as pictures in video memory (impostors) | 4.0 | dropped: at full speed a picture is wrong by 0.6 pixels after 1 frame, 1.1 after 2, 2.2 after 3. At most 1.5 ms saved, with visible jumps |
| Table of what can be seen from each piece of street | 4.6 | dropped: of 10.2 blocks in view only 1.0 is hidden completely, and 1.3 houses more |
| Road surface as copies of stored lines, one for each row | 1.8 | in 1.7: 0.9 to 1.3 ms and much denser |
| Slab joints with the line command | 2.5 | in 1.7: 1.6 ms and farther; needs the self-test on the device |

A pattern of the chip as road surface was tried too: it repeats every 8 pixels and looks like stripes.

Sources: https://tomforsyth1000.github.io/papers/gem_imp_filt.html (impostors: 25 % in StarTopia, little for models that are simple
already), https://en.wikipedia.org/wiki/Potentially_visible_set, https://www.cg.tuwien.ac.at/research/vr/occfusion/wonka_EGWR2000.pdf,
https://extentofthejam.com/pseudo/ (distance table by row; made for a road ahead, free turning not covered).

## Research after CityDrive 1.8: stored pictures instead of models (2026-12-29)

Emulator with the prices of docs/notes/PROFILE.md, every second of the 64 places, 29.0 ms a picture:

| Left out | saves ms | | Left out | saves ms |
|---|---:|---|---|---:|
| houses (windows 3.1, extras 1.0 of it) | 7.4 | | trees, lamps | 1.3 |
| **cars** | **5.1** | | grains | 1.2 |
| marks | 3.2 | | shadows | 0.9 |
| ground | 2.6 | | **people** | **0.5** |
| slabs | 1.5 | | hiding: costs less than it saves | 1.1 |

One call: person 0.03 to 0.04 ms (1.9 a picture; most of the 0.5 ms is finding the 4.2 candidates), player on foot 0.28 ms,
own car 1.6 to 1.8 ms straight ahead and 3.5 to 4.0 ms turned, car at 90 units 1.35, at 130 units 1.2. A copy with a transparent
colour: 0.013 to 0.014 ms of CPU for 6x12 to 24x48 pixels.

- **Own car as stored pictures: the largest gain found.** Always the same distance, angle to the camera within -60..60 of 1024, in a
  random drive 51 % straight and 63 % unchanged since the last step. Paint each angle once into a hidden page when it is first
  needed, then copy. Estimate: 1.5 ms straight, over 3 ms in curves. **Done in 1.9**; in the emulated random drive 1.6 ms, in
  curves no more than that: 11 % of the pictures need a new angle, and real angles are smaller than those priced here.
- **People: no speed, but looks.** At most 0.05 ms for the walkers and 0.2 for the player. Details would cost nothing: the player needs
  one size from behind (four steps, about 4 KB). Walkers are 4 to 24 pixels high in most pictures: four directions, four steps, sizes
  up to 28 pixels are about 18 KB with one colour of coat. More colours: the coat as a rectangle under a hole in the picture, or
- **one-bit sources**: GE00 bit 14 expands 1 bit a pixel to any two colours, bit 18 makes one transparent (datasheet, registers 4-83, 4-96).
  An eighth of the memory, one copy a colour. Not tried on an m130; needs a sample in `ArtTest`. The chip cannot mirror a
  picture: bit 11 only sets the order of copying.
- **Room:** `gfx.c` uses 9 pages of 25600 bytes; one more and 6144 bytes of the 256 KiB are free, if Palm OS leaves them alone (to be tested).
- **Distant traffic as pictures**: at most 0.7 ms, but needs many angles, types, colours and sizes. Later.
- **Newer compiler: dropped.** GCC 4.7 to 4.9 are reported to make worse 68000 code than 3.4; no sign that it was repaired.
- **Drawing only what changed: dropped.** ScummVM found it poor for 3D with much movement; here the camera always moves.

Sources: https://doomwiki.org/wiki/Sprite and https://www.zdoom.org/wiki/Creating_new_sprite_graphics (8 directions, mirrored frames),
https://ics-websites.science.uu.nl/docs/vakken/mcrws/papers_new/Dobbyn%20et%20al%20-%202005%20-%20Geopostors.pdf (memory grows with directions and steps),
https://opengameart.org/content/24-direction-rotating-cars, https://gcc.gnu.org/pipermail/gcc-bugs/2014-September/482016.html,
https://blogs.scummvm.org/subr3v/2014/08/

## Research after CityDrive 2.0: looking more like a photo, cheaply (2026-12-29)

What makes people call a picture real, by experiment (Rademacher 2002): **soft shadows and rough surfaces**. More objects, more kinds of shapes
and more lights had no significant effect. So more geometry is the wrong place to spend time.

Tried in the host program and priced with the model (2f, 78 places, 2.0 = 25.76 ms, 24 slowest 33.19):

| Trick | ms | slowest | Result |
|---|---:|---:|---|
| Other 16 colours: less saturated, warm sun and blue shadows, air in the colour of the horizon | 0 | 0 | largest change of all |
| Panes on the sides without sun in GLASS2 (reflected sky) | 0 (not priced alone: only another colour) | | good |
| Dark line at every storey of near flats | 0.34 | 0.61 | walls less flat |
| Dark foot of near walls (contact shadow, 4 units, half of the dots) | 0.65 | 0.72 | gives weight, but coarse |
| House shadow with a lighter edge (a quarter, then half of the dots) | 0.95 | 1.13 | hardly visible at 160x160 |
| Irregular 8x8 pattern instead of the chess board | 0 | 0 | worse: repeats visibly |

Not tried:
- Rough walls by a pattern: free in the chip, but the pattern is fixed to the screen, so it would slide over the wall while driving.
- More than 16 colours: 256 entries are 16 old x 16 new colours for the overdrive against ghosts. More base colours would give that up.
- Time of day: only new palette entries, paid once at the change, nothing for each picture.

Picture: `citydrive-colours.png` (rows: 2.0, day, sun, dusk; the last three with sky in the panes). Colours tried, in the order of `rgb` (sky haze road pave grass light brick brick2 stone stone2 glass glass2 dark leaf red shade):
- day: 126,158,194 196,206,212 94,94,97 160,155,146 100,112,74 234,230,218 156,106,86 104,74,66 188,179,160 130,124,115 116,138,150 68,86,100 38,42,50 56,74,48 160,42,38 62,64,70
- sun: 128,152,188 230,208,180 92,87,86 176,160,138 118,114,66 255,238,204 184,112,80 96,68,68 220,190,148 120,109,112 142,146,152 68,80,102 34,35,48 62,72,44 170,40,33 62,59,68
- dusk: 84,96,140 206,150,128 62,60,72 118,104,108 72,76,64 255,222,150 128,80,76 70,52,64 146,122,120 84,78,96 110,112,140 44,50,76 22,22,36 40,50,46 140,34,36 40,38,52

Order: colours (to be judged on the Palm), sky in the panes, storey lines; the foot of the walls after `TrapPoly` is faster; no soft edge.

Sources: https://techreports.cs.unc.edu/papers/03-031.pdf (realism study), https://iquilezles.org/articles/outdoorslighting (yellowish sun, blue light
from the sky, muted materials, no fog of one constant colour), https://blog.runevision.com/2025/06/notes-on-atmospheric-perspective-and.html (far things turn blue, then pale),
https://users.cs.northwestern.edu/~bgooch/PDFs/ColorTransfer.pdf (colours of a photo for a computed picture),
https://gdcvault.com/play/1023586/8-Bit-8-Bitish-Graphics (moods by changing the palette)

## What else for 2.1 (2026-12-29)

Room, estimated: 1.9 needed 30.7 and 35.6 ms a picture on the Palm (32.6 and 28.1 fps); 2.0 should save about 2.6, so the busier drive
gets to about 33 ms = 30 fps. Down to 28 fps that leaves about 2.7 ms. The first log of 2.0 decides. More room also raises "detail" by itself.

| Idea | ms | How sure |
|---|---:|---|
| Headlights of the own car on the road (evening colours only) | 0.29 | model |
| Light under the lamps (evening colours only) | 0.19 | model |
| Faster set-up of polygons in `TrapPoly` (4.9 ms, about 660 clocks an edge; much of it reads and writes of the `Trap` in memory) | -1 to -1.5 | guess, not tried |
| Engine sound: `SndDoCmd(sndCmdFrqOn)` returns at once; a new tone only when the speed changes | small | not measured |
| Camera: slight bob with speed, nose down when braking | about 0 | not measured |
| Nicer people as stored pictures | about 0 | from the 1.8 research |
| Taxi: passenger, arrow, clock | about 0.1 | guess |
| Minimap | 0.1 to 0.3 | guess |

- Light on the road: STONE with the chess board (`GE_DIM`) looks like a soft glow; LIGHT with a quarter of the dots looks like lines or snow.
  Picture `citydrive-evening.png`: above without, below with lights.
- Sound: with a PLL speed (66 MHz) the resident part of M130Bench leaves sound calls alone, so they do not change the clock.
- Code: 61552 of 64720 bytes, 3168 free. Sound, lights and colours fit; the taxi and new figures need room, so not everything at once.

Order: 2.1 = colours, sky in panes, storey lines, evening lights, faster polygons, engine sound. 2.2 = taxi with arrow and clock, figures.

Sources: https://fuw.edu.pl/~michalj/palmos/SoundManager.html (sound calls that return at once),
https://www.ncbi.nlm.nih.gov/pmc/articles/PMC3961335/ (bobbing strengthens the feeling of moving),
https://en.wikipedia.org/wiki/Crazy_Taxi and https://segaretro.org/images/6/67/CrazyTaxi_DC_US_DigitalManual.pdf (clock and arrow instead of a map)

## Research for CityDrive 2.2: streets and houses (2026-12-29)

Only the summaries of a web search were read, not the pages.

| Idea | Source | In 2.2 | ms |
|---|---|---|---:|
| Art Deco: fins with neon, stepped roofs, stripes, "eyebrows" | https://www.pbs.org/wgbh/americanexperience/features/miami-beach-deco/ , https://mdpl.org/?p=388 | hotels | 0.5 |
| Houses of foot, middle and top, with changing ground floors | https://80.lv/articles/modular-buildings-tips-and-tricks | shops in every second block of flats | 0.2 |
| Darker towards the ground (ambient occlusion) | https://cesium.com/blog/2016/08/08/ambient-occlusion | darker foot of the walls | 0.2 |
| Small things at the roadside raise the felt speed | https://www.ncbi.nlm.nih.gov/pmc/articles/PMC10499724/ | hydrant, bench, phone booth, ... | about 0.4 with pools |
| Landmarks and edges help to find the way | https://en.wikipedia.org/wiki/The_Image_of_the_City | names in the viewer; landmarks open | |

Open after 2.2: a lighthouse or another landmark for every quarter, stop lines and manholes, light edges on the corners of houses, more things on roofs, yachts.

## Research for CityDrive 2.3: ground, sky and houses more like a photo; bumps (2026-12-29)

Only the summaries of a web search were read, not the pages.

| Finding | Source | In 2.3 |
|---|---|---|
| People call a picture real because of soft shadows and rough surfaces, less because of many objects | https://www.microsoft.com/en-us/research/?p=154198 , https://www.arxiv.org/pdf/2407.01767 | soft edge of the shadow on walls, grains in the plaster |
| Ground seen flat needs noise filtered along the view | https://www.cs.umd.edu/~zwicker/publications/AnisotropicNoise-SIG08.pdf | every pixel averages its own piece of ground |
| A far texture that is not averaged shimmers | https://bugnet.io/blog/how-to-fix-mipmap-shimmer-on-distant-textures | the same; it fades out at 36 m |
| Golden hour: warm light, bluish shadows, sun nearly level | https://gurneyjourney.blogspot.com/2008/01/golden-hour.html | the house across the street shades the wall up to a height |
| Windows live from the shadow of their reveal | https://pixeljoint.com/forum/printer_friendly_posts.asp?TID=26095 | dark edge above and beside the pane |
| Cars out of sight are taken away at about 25 m (GTA III) | https://libertycity.net/news/8122-how-cars-appear-and-disappear-in-the.html | 110 units = 23 m behind the player |
| Bodies exchange an impulse, split into push and turn | https://www.euclideanspace.com/physics/dynamics/collision/twod/index.htm | `Impulse` of `crash.c` |

Not possible: walls as photos. A picture has about 7000 pixels of wall; copied with the CPU at 4 us each that is 28 ms. What the chip does by itself (rectangles of two colours with an 8 x 8 pattern)
costs next to nothing, so realism has to come from patterns, edges and light.

Next, cheapest first (guesses): light edges on the corners of houses (0.2 ms), the sky mirrored in the upper windows (0.1), the glow of street lamps at the foot of walls at night (0.2), soft edges of the
shadows on the ground (0.5), worn lanes and manholes (0.3), a landmark for every quarter.

## 32 colours in 8 bits, with overdrive (CityDrive 2.5)

A pixel has 8 bits. The overdrive needs some for what was there three pictures ago, so more colours mean fewer kinds:

| | 16 colours (2.4) | 32 colours (2.5) |
|---|---|---|
| bits of the pixel | 4 colour, 1 light or shade, 3 kind | 6 state, 2 kind |
| states | 32 | 64: 0-15 as before, 16-31 new, 32-47 half shade, 48-63 full shade of 0-15 |
| kinds of old colours | 8 | 4 |
| left of the old picture, model | 22.35 | 21.57 (53 to 55 without overdrive) |

- The chip sets shade as "what is there OR 0x20 (edge) or 0x30". At night the same bits are half and full light.
- `models/kinds.py` chooses the kinds from pictures of real drives: colours that change into each other often and lie close share one.
- Ties: colours of a pair that the ground grain swaps (exclusive or) have the same kind; so has a new colour and the one it is lit from; no byte may be 1, the transparent colour of stored pictures.
- Sky: nine shades, eight stripes of eight rows, neighbours mixed by a pattern of rows. Steps of 13 to 22 instead of 66.

Not used by the golden hour (below 0.05 of a thousand pixels in replayed drives, 2.6): 13 of the 32 shade states. Half shade of BRICK2 STONE LEAF DARK HAZE, full shade of SKY BRICK2 BRICK STONE LEAF GLASS DARK HAZE.
They could hold more colours for the evening. They would need a palette of their own for the golden hour, a kind that fits, and nothing may cast a shadow on them.

## Samples through the PWM (CityDrive 2.5)

MC68VZ328 manual, chapter 15 (https://www.manualsdir.com/manuals/124012/motorola-mc68vz328.html?page=286): unit 1 takes 8-bit samples into 5 places and asks at one or none left, interrupt level 6 like the
tick of Palm OS. PWMC1 = 0x015C at 66.3 MHz: clock / 2 / 2 / 256 = 64.8 kHz, each sample eight times = 8096 a second. Reading PWMC1 takes the question back.
The pitch of `SndDoCmd` an octave too high at 66 MHz is a conclusion from the same chapter (clock of the processor) and the 33 MHz during the call, not measured.
Ideas for the piece: https://www.edmprod.com/how-to-make-synthwave/, https://blog.native-instruments.com/synthwave/, https://musicproductionwiki.com/articles/how-to-make-synthwave
