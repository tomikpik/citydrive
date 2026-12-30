# History of CityDrive

*Working notes, kept as they were written while the game was made. Logs named `backups/...` and the earlier test programs
CityDemo and M130Bench are not in this repository. For a readable tour see [HOW-IT-WORKS](HOW-IT-WORKS.md).*

## 2.7.1: the music a little louder

- 1.9 dB more than in 2.6 and 2.7, half of the way back to 2.5 (`LOUD` in `models/synth.py`). Peaks 111 of 127. Nothing else has changed.

## 2.7: from the street up to the map and down again

Built and tested on the computer only.

- **A button with a map** in the lower right corner of the street view. A tap: the camera goes back from the player, turns to the north, rises over the houses and ends in the tilted map (2 s). There everything works as in the map of the menu.
  The arrow flies the same way back, from wherever the map is. The town stands still meanwhile, the music goes on.
- `FlightDraw` (`world.c`): for the first 0.6 s the street view, its camera further and further behind the player; then the map view, which begins with the same direction and size at nearly the height of the eyes. For that the map view got the sky,
  ground up to the lower edge of the picture (`Floor`), and the player as a small car or walker (`Rider`). On hills the camera flies higher.
- Model: 43 ms a picture on average for 24 pictures of flights, the slowest 83; about 40 to 50 pictures for a flight. Driving costs only the button: a sticker of 19 x 17 pixels a picture.
- Tests: 1500 pictures of flights from random places (every pixel drawn, the end is the map itself), 24 of them on the compiled code, one flight in the run through the whole program.

## 2.6: cars with more shades, music that goes on

Built and tested on the computer only. What playing 2.5 showed: 32 colours are better than 16, but the cars look the same; the music stops at every bump, crackles now and then, and could be a little softer.

- **Cars:** 11 steps of paint instead of 5, 4 of glass, 6 of grey. Paint mirrors the sky above and the ground below. A byte of a stored picture is now 5 bits of colour and 3 of length (`models/cars.py`, `models/people.py`;
  the crowns of trees keep 4 and 4). With 16 colours `photo.c` joins the steps again: the twelve views compared are the same as in 2.4. The car in the menu is painted larger and by itself, so it still shows more.
- What does not fit into 60 KB lies in a second resource, `cars` 1010 + type. `scripts/verify_prc.py` now refuses resources that Palm OS could not hold.
- **Bumps are mixed into the music** and no longer take its place. One sound for each contact: glass only in a hard crash, a dull thud for people, a soft bump otherwise.
- **Crackling:** the five places of the sound unit are filled up before every tick of Palm OS, which may keep the processor for longer than two samples last. That this was the cause is a conclusion, not measured.
- **Softer music:** about 3.5 dB less in the middle, less below 200 Hz, which the speaker cannot play, and less above 4 kHz (`models/synth.py`).
- Model: golden hour 37.48 -> 37.71 ms a picture with 32 colours, night 35.17 -> 35.40.

## 2.5: 32 colours, music, no noon

Built and tested on the computer only; how the ghosts of 32 colours look and how the speaker sounds must be judged on the device.

- **32 colours** (`colors.c`, tables from `models/colors.py` and `models/kinds.py`), switched in the menu; 16 colours give the same pictures as 2.4 in the twelve views compared.
  Walls, haze and pools of light have colours of their own instead of dots of two. The sky goes over nine shades. Shadows and light have a soft edge: half a shade in a solid
  colour (`GE_SHADE`). A pixel holds a state of 6 bits and one of four kinds for the overdrive (eight with 16 colours), see docs/notes/RENDERING.md.
- **Noon is gone:** golden hour and night. Settings of 2.4 are taken over.
- **Music** instead of the engine, an own piece. `models/synth.py`: a synthesizer (saws with a filter, bass, arpeggio, lead, drums with a gated snare) makes 24 bars of samples, 8 bits,
  8096 a second, resources `wave`, 466 KB. `sound.c` feeds the sound unit of the processor (PWM 1) from its interrupt, four samples each time, 2024 times a second: about 330 clocks each,
  1 % of the time by counting, not measured. Bumps, crashes and buttons take the place of the music for a moment.
  Palm OS knows nothing of it: before, it plays a short soft tone, and what that switches on (the amplifier) stays on. The volume of games in Preferences only switches it on or off.
- Without the synthesizer (option, or another processor): the same piece for one voice (`models/song.py`), drums, bass, chords and melody in turn. `SndDoCmd` is set up for 33 MHz, so at 66 MHz
  half the frequency is asked for.
- The log has the samples a second, how often the sound had stopped, and what Palm OS had set for its tone.
- The second part of the program has 34 KB now: `SECTION_SIZE` in app.mk.
- Model: golden hour 36.31 -> 37.48 ms a picture with 32 colours (soft edges of shadows), night 36.21 -> 35.17; without the music.

## 2.4.1: a stripe in the ground is gone

- In 2.3 and 2.4 the test of the spare video memory (`GfxRest`) ran after the ground was painted and wrote over its last row. Lines that run on into it showed random colours: now and then a stripe came nearer together with the ground. Now it runs first; tests/emu_palm.py looks at that row.
- The log of 2.3 and 2.4 has an impossible "slowest", and one picture a second too many below 20 fps: a variable was used twice.

## 2.4: real light and shadow, worn roads, landmarks

- Light and shadow are a bit in every pixel (`SHADED`, city.h). The chip sets it with "GE12 | what is there" in whatever is already in the picture, and the palette holds every colour twice. By day: smooth shadows of houses, also over road markings. After dark: the headlights turn with the car and light the road, walls, people and cars; pools below the street lamps and on the walls behind them. Their edges are soft (every second pixel).
- A pixel is now: colour in bits 0 to 3, light in bit 4, and in bits 5 to 7 which of eight pairs of colours it is, for the overdrive (`KIND`, `TONE`, `Colors` in main.c). Until 2.3 the overdrive knew all 16 old colours, now the pair. How that looks on the display has not been seen yet.
- Light edges at corners, the sky mirrored in upper windows and glass towers, worn lanes, sewer covers, stop lines.
- Landmarks: lighthouse, crane, water tower, a turning big wheel, a high tower (`tests/make_map.py`).
- Nothing is left out to gain speed. Faster: joints of the pavement (2.69 -> 1.12 ms), shadows without dots. While driving, a car that needs a new picture may show one of nearly the same size for up to three pictures, if others were painted just now (`streetHaste`).
- Gone: polygon cars and spare drawing for a chip that cannot draw lines in all directions or set bits. Such a chip gets no joints, no light after dark, and dotted shadows.
- Known: in 4 of 50000 pictures leaving out hidden things changes one to three pixels at the left or right edge.

## 2.3: bumps with weight, people run over, a better sky, ground and walls

- **Bumps** (`crash.c`): two cars that meet push each other apart like rigid bodies. A third of the speed comes back, a truck weighs three saloons, a hit beside the middle
  turns a car; then the tyres brake it. A car of the traffic keeps its place on its rails, a `Shove` says how far beside it stands: after a moment its driver steers back to
  the lane. Too far away or across the street it stays till it is out of sight. Sliding cars hit others, walls and people. The own car bounces off walls above 27 km/h.
- **People** are thrown aside, lie there for five to seven seconds, get up and walk back to their way. No blood. `res/lying.bin`: the same models on their backs.
- **Only what is near counts:** ten other cars instead of twelve; they leave 110 units (23 m) behind the player instead of 230; from two blocks away on they move at every other picture.
  People exist only where they are seen, up to 200 units. The step of the town: 2.22 -> 1.88 ms, with the bumps.
- **Sky** (`models/sky.py`): 64 rows with a share of two colours each instead of 5 stripes; over pink to light. Still eight rectangles (0.5 ms).
- **Ground** (`models/ground.py`): noise of several sizes, averaged over the piece of ground a pixel covers; begins at row 76 instead of 88: up to 36 m away instead of 18.
- **Houses** (`street.c`: `Plaster`, `Shadow`, `Coat`): grains in the plaster of sunny walls; the shadow of the real house across the street on them, with a soft edge; panes lie
  deeper than the wall.
- **Bug:** windows on slanting walls (assembly) stood a row off while the camera nodded.
- `art.c` and `crash.c` are in the second part of the program now. Order of the files for the linker: `scripts/link_order.py`.
- Model: 34.19 -> 35.20 ms a picture, together with the step of the town 0.7 ms more. Not measured on the device yet.

## 2.2.1: a little faster

- The step of the town (`CarMove`) runs while the chip still makes its last copy of a picture (`GfxJoin` ... `MQEnd` in `Drive`): the CPU only waited there, 1.0 ms on the device.
- `TrafficMove` keeps what the cars need to know of each other in one table (`known`): 2.37 -> 2.22 ms a step, the traffic is the same to the last bit
  (1.5 million random steps compared).
- Tried and taken back: keeping small stored pictures whole when a part lies outside the screen. Fewer to make (2.22 -> 2.12), no time won.

## 2.2: a new map, a viewer for it, better streets and houses

- **Map:** bridges over 3 blocks of water instead of 8 and 10, a road over the golf island. The shapes of the blocks (`CitySides`, `CityCuts`) are made on the
  computer now, third part of `res/town.bin`. A long vehicle that turns right waits while somebody stands in the lane it swings through (`Taken`).
- **Viewer** (`world.c`, second part of the program): camera without turning, five sizes, tilted by up to 62 degrees; far to near by rows of blocks.
  Model: 11 ms a picture from above, 33 on average, 87 at worst (downtown, tilted).
- **Houses** (`Deco` in `street.c`): hotels after the Art Deco of Miami Beach (fin with a neon tube above the roof, stepped roof, stripe, canopy), every second block of
  flats has shops with goods and an awning, lit at night; the foot of the walls is darker.
- **Streets** (`props.c`): one hydrant, bench, phone booth, letter box, parking meter or litter bin a block; lifeguard towers; pools beside villas.
- Model: 32.83 -> 34.19 ms a picture (hotels 0.5, shops 0.2, darker foot 0.2, small things and pools about 0.4). With what comes beside the scene (5 ms) about 25 to 26 fps.

## 2.1: the town, photographed cars and people, a menu

- **Map** (`tests/make_map.py`, resource `town`): 32 x 32 blocks, two islands, four bridges, crossings up to 30 units high, streets
  rise evenly between them. "show" prints it.
- **Light:** three palettes (`rgb` in `street.c`); at night headlights and lamps on the road, lit windows. The 16 colours are ordered so that
  light and dark of a kind differ by the same bits: one copy with exclusive or (`GE_XOR`, tested before every drive, flag 40)
  puts the same grain on asphalt, grass, sand, pavement and water (`Rough`, `ArtRoad`).
- **Cars** (`models/cars.c`, resources `cars`): seven 3D models with the sizes of real ones (saloon, sports car, van, taxi, pickup, lorry,
  dustcart), painted on the computer in many angles and sizes. `photo.c` colours, mirrors and scales such a picture into video memory
  and the chip copies it; it stays there for the next pictures. Sizes go in steps of half a pixel.
- **People, sunshades, crowns** (`models/people.c`, `props.c`, resources `folk`): player, man, woman, runner in 8 poses of a step.
- **Sizes checked,** 1 unit = 21 cm: the player was 2.42 m, now 1.79; a storey of a tower 2.1, now 2.9 m; cottages have doors; palms 6.7 m.
- **Menu** (`title.c`, stickers by `models/menu.py`, needs macOS for the letters): a live picture of the beach; the CPU puts logo, large car
  and buttons over it. `main.c`: `Play` takes the display once, `Menu` and `Drive` take turns; what Palm OS wants comes in between.
- **Faster:** street pieces that a circle around them shows to be hidden (`Away`), corners of blocks from a table (`TurnGrid`).
- "Profile" (1.6) is gone, with `profile.c`, `gaps.c`, `route.c` and their scripts: copies in `backups/citydrive-v2.0`.

Model, 16 short drives of 19 pictures with everything that is painted on the way: 31.3 -> 29.8 ms a picture, slowest tenth 44.8, worst 49.3 (hilly
downtown); with signs and flip some 3 to 4 ms more. Code 60332 of 64720 bytes, second part 11904. The model was right within 2 % for 2.0. **Not measured on the device yet.**

2.1.2: calls from the second part of the program reach all of the first; 2.1.1 crashed at the start.
2.1.1: calls of Palm OS without globals (after a HotSync, a reset, for Find) end at once; 2.1 crashed there.

Tests: `make host-test` (also `tests/test_drive_main.c`: the real `main.c` on a pretended Palm OS), `make emu-test-drive` (compiled code
against the C code in four parts at once; `tests/emu_title.py`: the menu). Do not name a header `menu.h`: on a disk that does not
tell capitals apart it hides `Menu.h` of the SDK.

# Earlier versions

Version 1.1 uses the time left above 30 fps (1.0 ran at 38.9 on the device): ten other cars with right of way,
crossings, kerbs, street lamps, divided windows, cornices and shop signs, rounder trees, better cars, a softer sky.

The ground has a texture: grains of asphalt, tufts of grass and joints between slabs. It is not a bitmap (one
pixel at a time is far too slow here); the places come from a table made of the position in the city and every grain
is a small GPU rectangle, so it lies still on the ground.

Version 1.3 ("Soft shades, trees, clouds" on the start screen, off = plain colours) uses more of the MQ1100, see
`art.c`:

- 8x8 patterns of two colours: gradient of the sky, haze, a third brightness of walls. A pattern with holes
  darkens every second pixel of what is there: shadows. The sun is at -x; walls facing it are light.
- copies with a transparent colour: crowns of trees (16 sizes, two kinds) and clouds, painted into two spare pages
  of video memory at the start of a drive (about half a second).

The datasheet leaves open where a pattern starts, and none of this had been tried on an m130. `ArtTest` draws
samples and reads them back before every drive; what fails is not used. The log shows the result as "engine":
1 patterns, 2 they start at the rectangle, 4 shadows, 8 copies, 10 lines, 20 rows of the road. All fine = 3f or 3d
(hexadecimal). Since 2.0 "10" means at least one direction of lines; "lines" lists them (3ff = all). Without lines the joints are thin polygons again, without the rows the road gets its grains back.

The ground keeps its texture. To hold the speed (25 to 30 fps) `main.c` shortens only the distance of road marks and
grains (4 levels, a change every 16 pictures at most); "detail %" in the log. In 1.3 this also moved the distance of
windows (220 to 300 units) and houses changed two blocks ahead. Since 1.4 the distances of houses are fixed: the
colour of the air, from 360 units haze with faint windows, from 280 the own colour, from 220 dark windows, from 200
doors and cornices; the number of windows never changes. Trees are pictures at every distance.

The log says where the time of a picture goes: "move" physics and events, "scene" StreetDraw, "join" overdrive
and waiting for the chip, "signs", "flip"; "FIFO waits" = polls while the chip was behind the CPU.

The program is larger than 32 KB, the reach of a call: `app.mk` sets the order of linking.

## Source

- `car.c`: driving, traffic. `crash.c`: what happens after a bump. `town.c`: the map. No Palm OS.
- `photo.c`: cars, people and sunshades from pictures. `ground.c`: streets, pavements, marks. `title.c`: the menu.
- `auto.c`: sky, surface of the road, cars. `scene.h`: what it shares with `street.c`.
- `fast.c`: its inner parts in assembly (what is seen, windows, marks, grains). The C code of the same functions in `street.c` is for the host.
- `street.c`: the rest of the picture. Blocks in view are sorted by distance; from near to far every wall enters what it
  covers into 20 columns, and hidden buildings, single walls, trees, lamps, road marks, cars and ground are left out; then everything is
  drawn from far to near. Clips at a near plane, unlike the orbit of CityDemo.
- `main.c`: buttons, signs, start screen. `gfx.c`, `mq.c`, `trap.c`, `timer.c`, `log.c`: from CityDemo; `trap.c`
  has exact slopes for long edges.
- `icon.py` writes the icons in `res/`.

Tests: `make host-test` (random drives, 2000 pictures with and without hiding must be equal) and
`make emu-test-drive` (compiled 68000 code against the C code).

## 1.5: the memory is the limit

The log of 1.4 (27.2 fps): scene 33.0 ms of 36.7, no wait for the chip at all. The emulator counts about 18 ms of
cycles, so every bus access costs some 4.5 cycles more on the device; a profile that counts accesses (cycles + 4.5 x
accesses, 32.4 ms for 1.4) shows what to change. Faster: `-fno-gcse`, `StreetMark` (corners of road marks straight
into the polygon), lists of blocks for 16 directions (`Sectors`, checked by an assert in the host build), the
horizon as three pictures, patterns without asking the chip before every rectangle, Palm OS events every fourth
picture. Paid from that: `Lived` (curtains, blinds, reflections), doors, window frames, goods in the shops, `Roof`
(chimneys, masts), a far town on the horizon, two people a block (`FindMan`, `PutMan`, moved by `Car.clock`).

## 1.6: "Profile"

The pictures are those of 1.5. The button measures for about two minutes (a tap stops it) and writes to the log:

1. settings of the memory and the chip (only read),
2. prices: code words, multiplications, reads and writes, chip registers, 704 rectangles like those of a picture
   without any calculation (`Price` in `profile.c`),
3. the 64 places of the emulator test (`res/route.bin`), three times each: whole, with a stopwatch at 15 phases
   (`StreetProbe`), and without each of 12 parts (`StreetLeave`), without hiding, detail 0, plain shades.

Evaluate: `make emu-test-drive`, `tests/emu_profile.py build/host/drv build/host/drive.bin > x.json` (20 s), then
`scripts/profile_report.py "CityDrive Log.pdb" x.json`. If cars, streets or the chip model change, make `res/route.bin`
again with `tests/make_route.py`; the emulator test stops when it is out of date. 64 % of the 708 rectangles of a
picture are one row high.

The program is longer than a short call reaches (32 KB): `street.c` comes first, its callers right behind its end,
and `start.c` jumps to `AppMain`.

## 1.7: cars, colours, road

- Cars come from a table (`CarType` in `car.c`): saloon, sports car, van, taxi, with size, shape, colour, speed, grip
  and turning. The start screen chooses the one to drive; the traffic uses the same four. This is the preparation
  for getting out and into other cars: `Car.type` says what is driven, `Car.spare` is free.
- Eight kinds of walls instead of four; every lot names its own (`Lot.wall`).
- The road: `ArtRoad` paints a spare page with lines for four strips of ground, `Rough` copies one line for each of
  the 72 lower rows. The lines come nearer with `Car.path` and turn around the car. Lines can be shifted, not turned, so
  after 11 degrees they start anew from the other side.
- Joints between slabs are lines drawn by the chip (`Joints`), so they reach farther (84 instead of 52 units).
- Faster, with the same pictures (64 views equal byte by byte): `StreetSquare` (corners and bounds at once), `StreetColumn`,
  `StreetRows`, patterns without a call for every rectangle, marks beside the picture left out before projecting.

Emulator with the prices of docs/notes/PROFILE.md, 64 places: 1.6 30.5 ms, 1.7 with the new things 30.4, after the speed-up 29.2.
Cars cost 0.9 ms more, joints 1.0 ms less, what is seen 0.3 less, the road 0.5 less. Not measured on the device yet.

"Profile" also prices 100 lines and 72 rows of the road, then reads the clock for 10 s without a break: every gap over
2 ms with its length and which calls counted by M130Bench came meanwhile (battery 4 x, pen, clock repaired). The log of a
drive counts pictures over 40 ms.

## 1.8: out of the car and into another

- Up brakes the car to a stop and the player gets out: at the left door, else at the right one, else behind the car. On foot
  Date Book and Phone walk, the right buttons turn. The sign in the corner says "on foot" or, within 24 units of a car, "Up: get in".
- Any car can be taken, parked ones and those of the traffic (the lane gets a new car half a town away). Its type and
  colour stay. Up to five cars stand around (`Car.parked`); a sixth replaces the farthest. Three stand near the start.
- Cars stop for a walker and behind cars left in their lane. The camera glides nearer (30 instead of 42 units).
- `near.c`: cars that reach behind the camera (`Close`) and the player (`Walker`), out of `auto.c` because of the 32 KB
  a call reaches. The places of the profile moved from the code to a resource (`res/route.bin`): code 57952 of 64720 bytes.
- A car beside a house is drawn before or after it by the plane of the wall toward the street.

Emulator, 64 places: 29.9 ms (1.7: 29.2). `make emu-test-drive` compares 112 views, 48 of them with getting out and in.
Not measured on the device yet.

## 1.9: the own car as stored pictures, measuring on the way

- The own car always stands at the same place of the screen. `KeptCar` (`near.c`) paints it once for each angle into the last
  31680 bytes of the video memory (`GfxRest`, tested before every drive) and then copies it with one command. Angles go in steps of 4 of
  1024 (1.4 degrees, less than a pixel). There is room for 9 to 15 pictures, by the height of the car; the one not used for longest makes room. Another
  car, brake lights or angle is painted when it is first needed, for the price of a picture of 1.8, so nothing has to be loaded
  after getting in. While the camera still glides, without the memory or without `ART_SPRITE` the car is drawn as before.
- The tests compare every picture with stored cars to one with models: equal, pixel by pixel.
- Emulated random drive of 2500 pictures (`tests/emu_watch.py`): 1.6 ms less of 25.1, the same in curves; painted in 11 % of the pictures.
- `watch.c` measures during every drive: phases of every 16th picture (about 0.4 ms for that one, 0.03 on average), the state of
  up to 48 pictures spread over the drive and of the 12 slowest. The record is written when the drive ends.

Where to improve next: get "CityDrive Log" by HotSync, then (with the build of the same version)

    make emu-test-drive EMU_PYTHON=...
    python tests/drive_report.py "CityDrive Log.pdb" build/host/drv slowest.png

It draws the same pictures in the emulator and lists phases (Palm and model), functions (C or assembly, ms a picture), the slowest places
with their reasons, and a sheet of these places. "interrupted" = the model is much faster, so something else ran on the Palm.
Code: 60988 of 64720 bytes. Not measured on the device yet.

## 2.0: assembly for what is seen, lines tested one by one, two bugs

- **The road moved under a standing car:** its surface followed the speed of the wheels, so it ran on while the car pushed against a wall.
  `Car.path` now adds how far the camera really went. Test: nothing moves, so the road does not either.
- **Cars of the traffic no longer stand in each other.** A car enters a crossing only if nobody from the cross street is on it; of two that arrive
  together the lower number goes; inside it waits only for the player and for cars left in its lane. Random drive: 0 overlaps in 60000 steps (before: 767), moving 98 % of the time.
- **Lines of the chip:** on the Palm one of ten test lines failed and 1.9 then used none. Now each direction (and clipping) is tried alone: `artGood`,
  "lines" in the log, and for up to three wrong ones "wrong line N" with their first 14 pixels. `Line` draws from the other end if that direction works, else a polygon one pixel wide.
  Dashes far away as lines were tried too: 2.77 instead of 2.75 ms for the marks, so they stay polygons.
- `fast.c`: `StreetHidden`, `StreetCover`, `StreetFaces`, `StreetNear` and `StreetWindows` (all three ways to draw windows) in assembly.
  `StreetDraw` stays in C, with pointers instead of indices, and trees, lamps and walkers of a block as bits of one byte.
- Cars close by: `Box` with 6 instead of 16 products, `Cutting` without 32-bit products, no plate and bumper on a rear seen at an angle below
  18 pixels, no reflection below 22.

Model with the flags of this chip (2f), 78 places of the real 1.9 drives: 28.4 -> 25.8 ms, the 24 slowest 36.3 -> 33.2, the worst 43.9 -> 40.2.
If the chip lines work in enough directions (3f): 25.4, 32.4 and 38.4 ms. Code 61552 of at most 64720 bytes. Not measured on the device yet.
