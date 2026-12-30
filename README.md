<p align="center">
  <img src="docs/media/citydrive.gif" width="720" alt="CityDrive running on a Palm m130: the menu, a walk on the beach, a drive over a bridge at sunset, a flight from downtown up to the 3D map and back, and the town at night">
</p>

<h1 align="center">CityDrive</h1>

<p align="center">
  <b>An open 3D city to drive through, on a Palm m130 from 2002.</b><br>
  160 × 160 pixels at about 24 fps. No FPU, no 3D chip, but overclocked from 33 to 66 MHz.
</p>

<p align="center">
  <a href="https://tomikpik.github.io/citydrive/"><b>▶ Play it in your browser</b></a> ·
  <a href="https://github.com/tomikpik/citydrive/raw/main/packages/CityDrive-2.7.1.prc">Download for the Palm</a> ·
  <a href="docs/media/citydrive.mp4">Trailer with music</a> ·
  <a href="docs/HOW-IT-WORKS.md">How it works</a> ·
  <a href="#how-to-build">Build</a> ·
  <a href="#install-it-on-a-palm">Install</a> ·
  <a href="docs/HISTORY.md">History</a>
</p>

## What is it?

CityDrive is a small driving game for the Palm m130, a handheld with a 68000-family processor and a passive colour display. You cruise through a town in the style of 1980s Miami: two islands joined by bridges, a beach, hills, downtown towers, a port and Art Deco hotels with neon signs.

There are no missions. Pick a car, choose golden hour or neon night, and drive. If you see a better car, get out and take it.

**No Palm at hand? [Drive in your browser.](https://tomikpik.github.io/citydrive/)** It is the same C code, compiled to WebAssembly, on a computer or a phone.

<p align="center">
  <img src="docs/media/menu.png" width="200" alt="The menu with a red car on the beach">
  <img src="docs/media/golden.png" width="200" alt="A walk on the beach at sunset">
  <img src="docs/media/night.png" width="200" alt="Headlights on an Art Deco hotel at night">
  <img src="docs/media/map.png" width="200" alt="The map of the town, tilted into 3D">
</p>

- **A whole town:** 32 × 32 blocks, about 860 m on each side, with traffic that gives way and people on the pavements
- **Seven vehicles** with their own size, grip and speed, from a sports car to a garbage truck
- **On foot, too:** get out anywhere, get into any car you can reach
- **Bumps with weight:** cars push each other aside, and a lorry pushes harder
- **Two moods:** a low sun with long shadows, or night with headlights, street lamps and neon
- **Synthwave soundtrack,** composed and synthesized for this game
- **A map in 3D:** one tap, and the camera rises from behind your car over the roofs until you see the whole town. Drag, zoom and tilt it, then dive back down to the street

## What makes it interesting?

The m130 was made for calendars and phone numbers. Its processor needs dozens of clock cycles for one multiplication, and its graphics chip can only fill and copy rectangles. Most of the fun was in finding out what else those rectangles can do:

- **[3D from rectangles.](docs/HOW-IT-WORKS.md#3d-from-rectangles)** A picture is cut into about 700 rectangles, and a single memory write starts each one.
- **[Light made of two bits.](docs/HOW-IT-WORKS.md#light-is-two-bits)** Shadows, headlights and street lamps are an OR over the finished picture. The palette does the rest.
- **[Overdrive by software.](docs/HOW-IT-WORKS.md#overdrive-for-a-slow-display)** The slow display smears everything that moves. Gaming monitors fight this with overdrive, and here the palette does it: each pixel remembers what it showed three pictures ago, and changes are shown stronger than they are.
- **[Cars photographed from 3D models.](docs/HOW-IT-WORKS.md#photographed-cars-and-people)** They are rendered on a computer and recoloured, mirrored and scaled on the Palm.
- **[Sampled music without a sound chip.](docs/HOW-IT-WORKS.md#music-through-a-beeper)** The sound unit gets four samples at a time, about 2000 times a second.
- **[Twice the clock.](docs/HOW-IT-WORKS.md#twice-the-clock)** The 33 MHz processor runs at 66 MHz, which is what makes about 24 pictures a second possible.
- **[An emulator that predicts milliseconds.](docs/HOW-IT-WORKS.md#measuring-without-slowing-down)** Slow places from a real drive are drawn again on a computer, function by function.

➡️ **[Read the full story: tricks, numbers and design decisions](docs/HOW-IT-WORKS.md)**

## The numbers

| Part | Value |
|---|---|
| Processor | Motorola DragonBall VZ (68000 family), **overclocked from 33 to 66 MHz** |
| Graphics | MediaQ MQ1100, 256 KB of video memory, rectangles and lines only |
| Display | 160 × 160, 256 palette entries, 32 colours plus light, overdrive |
| Frame rate | **24 fps** on average: 12 drives, 16,672 pictures, measured on a real m130 with version 2.5 |
| Best and worst drive | 37 fps, and 17.6 fps on foot in a downtown traffic jam |
| Size | 1.4 MB: 466 KB of music, 429 KB of cars, only 98 KB of code |
| Written in | C and 68000 assembly |

## Controls

| On the Palm | In the browser | While driving |
|---|---|---|
| Date Book | ↑ | accelerate |
| Phone, or scroll down | ↓ | brake, then reverse |
| The two buttons on the right | ← → | steer left, right |
| Scroll up | Enter | get out, or get into the nearest car |
| Tap on the small map in the corner | M | fly up to the map of the town, and down again (on the Palm with the arrow there) |
| Tap anywhere else | Esc | back to the menu |

On the Palm, tap the version number in the menu for hidden options such as the frame counter.

## How to build

You need **Docker**, **make** and **git**. The old Palm OS compiler (GCC 2.95), the resource compiler and the SDK are fetched and built inside a Docker image, so nothing else gets installed on your computer.

```sh
git clone https://github.com/tomikpik/citydrive.git
cd citydrive
make image    # once: builds the toolchain, about 35 minutes on a Mac with Apple silicon
make app      # compiles the game, works offline
```

The result is **`build/citydrive/CityDrive.prc`**. The build ends with a check of the package and prints `OK: build/citydrive/CityDrive.prc`.

The image is for `linux/amd64`. On a Mac with Apple silicon, Docker Desktop emulates that by itself.

### Test it

```sh
make test       # the game against a model of the graphics chip, needs a C compiler and Python 3
make emu-test   # the compiled 68000 code in an emulator, after make app (pip install machine68k)
```

If `machine68k` lives in a virtual environment, name its Python: `make emu-test EMU_PYTHON=path/to/bin/python`.

### The browser version

```sh
make demo       # makes docs/index.html, one file with everything in it
```

It uses a second, small Docker image with Clang, built at the first use. The page also works opened straight from the disk.

### Change the data

Everything in `res/` is generated, and the results are part of the repository. You only need these programs if you change something. Run them from the top folder, then `make app` again:

| Command | Makes |
|---|---|
| `python3 tests/make_map.py` | the town; the map is drawn with letters in this file |
| `python3 models/cars.py` | cars from the 3D models in `models/cars.c` (about a minute and a half) |
| `python3 models/people.py` | people, palms, trees, sunshades (over a minute) |
| `python3 models/synth.py preview.wav` | the music, and a file to listen to |
| `python3 models/song.py` | the simple version of the music for one voice |
| `python3 models/ground.py` | the grain of the ground |
| `python3 models/sky.py`, `python3 models/colors.py` | the sky and the palettes |
| `python3 models/menu.py` | logo and buttons of the menu (macOS only) |
| `python3 icon.py` | the icon |
| `make trailer` | the film above (needs ffmpeg, ImageMagick and gifsicle) |

## Install it on a Palm

You need a **Palm m130**. The game talks directly to its display chip, so it does not run on other models. Emulators have not been tried.

Download **[CityDrive-2.7.1.prc](https://github.com/tomikpik/citydrive/raw/main/packages/CityDrive-2.7.1.prc)** (1.4 MB) from [`packages/`](packages), or build it yourself. Install it with any HotSync tool. With [pilot-link](https://github.com/jichu4n/pilot-link), start this and press the HotSync button:

```sh
pilot-xfer -p usb: -i packages/CityDrive-2.7.1.prc
```

> [!NOTE]
> **66 MHz:** all speeds here were measured with an overclocked processor. A separate tool does that; it is not part of this repository, and the game itself never changes the clock. At the standard 33 MHz expect roughly half the frame rate.

> [!WARNING]
> This is a hobby project that programs the hardware directly, tested on a single device. Make a backup first. If the Palm ever restarts in a loop, hold the upper half of the scroll button during a reset and delete the game.

## Find your way around

| Folder | What is there |
|---|---|
| `packages/` | the finished game, ready to install |
| `src/` | the game; `street.c` draws the town, `trap.c` and `fast.c` are the assembly parts |
| `models/` | programs that make the cars, people, sky, ground, colours and music |
| `res/` | what those programs made, ready for the Palm |
| `tests/` | tests, the model of the chip, the map generator, reports of real drives |
| `trailer/` | the autopilot and the film above |
| `web/` | the browser version: its main program, the page and the build script |
| `docs/` | [how it works](docs/HOW-IT-WORKS.md), [history](docs/HISTORY.md) and [working notes](docs/notes) |

The pictures on this page were drawn on a computer by the game's own code, not filmed from the display. Making the menu graphics again (`models/menu.py`) needs macOS.

## License

[MIT](LICENSE)
