# MQ1100 speed and display refresh on the m130

*Working notes, kept as they were written while the game was made. Logs named `backups/...` and the earlier test programs
CityDemo and M130Bench are not in this repository. For a readable tour see [HOW-IT-WORKS](../HOW-IT-WORKS.md).*

Sources: registers logged on the device (T66 log, 28 December 2026), MediaQ
MQ1100/1132 datasheet 12-00026 Rev D. Desk research; nothing here was changed on
the device.

## Refresh rate

GC00 = 05210039, GC02 = 00A000AE, GC03 = 009F00AE.

- Controller clock: 48 MHz / 2.5 / 5 = 3.84 MHz (assumes clock source 1 is the 48 MHz oscillator).
- Frame: (174 + 2) x (174 + 1) = 176 x 175 clocks for 160 x 160 pixels.
- Refresh: 3.84 MHz / 30800 = **124.7 Hz** (calculated, not measured).

The panel is a passive STN; it makes shades by switching pixels over several
frames (frame rate control), which needs a high rate. Horizontal blanking is
already the datasheet minimum.

| Second divider (GC00 bits 27:24) | Clock | Refresh |
|---:|---:|---:|
| 3 | 6.40 MHz | 207.8 Hz |
| 4 | 4.80 MHz | 155.8 Hz |
| 5 (stock) | 3.84 MHz | 124.7 Hz |
| 6 | 3.20 MHz | 103.9 Hz |
| 8 | 2.40 MHz | 77.9 Hz |

Refresh reads 25600 B x 124.7 = 3.2 MB/s, under 2 % of video memory bandwidth, so
lowering it frees almost nothing. The panel's limits are unknown.

## Graphics speed

| Setting | Now | Maximum in the datasheet |
|---|---|---|
| Engine clock (DC04) | 48 MHz, divider 1 | the same |
| CPU interface clock (DC01 = 3) | 48 MHz, divider 1, earliest DTACK | the same |
| Video memory clock (MM01 = 1B676CA8) | 24 MHz x 64 bits = 192 MB/s | "up to 192 MB/s" |
| Engine memory burst (MM01 bits 8:7) | 4 | 8 |

Dividers 1.5 and 1 for the memory clock (32 and 48 MHz, 256 and 384 MB/s) can be
selected but exceed the stated bandwidth. The memory also holds the screen and
USB buffers: errors there mean corrupted pictures.

At 192 MB/s a whole 8 bpp screen takes at least 0.13 ms, so small drawing is
limited by the CPU and Palm OS calls, not by the engine. In order of expected
gain: 66.3 MHz CPU; fewer, larger operations; direct engine commands; page flip
with the alternate window (GC00 bits 11:10, GC0D) instead of copying a frame;
engine burst 8; memory clock 32 MHz.

## Drawing with the engine (used by CityDemo 2.0)

- Once per frame: stride 160 and 8 bpp (GE0A), page address (GE0B), command
  GE00 = 480082F0 (solid pattern, PATCOPY, start when GE02 is written).
- Per colour one register (GE12); per rectangle two: GE01 = size, GE02 =
  position. The command FIFO holds 16 entries; ask CC01 for room.
- Copies inside video memory: GE00 = 080082CC, then GE03, GE01, GE02.
- Three 25600-byte pages fit below 64 KiB: 0000, 6400 and the Palm OS screen
  at C800 (it moves: 0000 was seen too, read it from the display bitmap), so one 16-bit write to GC0C switches the displayed page.
- Palm OS uses the same engine. CityDemo saves GE01-GE0C and GE10-GE13 before
  each frame and restores them after it, and shows the Palm OS page before
  Palm OS handles any event.

CityDemo tests these on the device; no results yet. The memory clock and refresh
rate stay untouched until the raw numbers show whether they matter.

## Patterns and transparent copies (CityDrive 1.3, measured 2026-12-29)

`ArtTest` in `src/art.c` read the pixels back on the m130. All of these work as the datasheet says:
8x8 monochrome patterns with two colours (GE00 = 080082F0), patterns with a transparent background (080482F0),
copies with a transparent source colour (080182CC, colour in GE04). The pattern starts at the corner of every
rectangle, not of the page: put x & 7 into bits 15:13 and y & 7 into bits 31:29 of GE02 to keep it still on the
screen.

## Lines and rows (CityDrive 1.7, by the datasheet and the model in `tests/mq_model.h`, not yet seen on the device)

- Line, 1 pixel wide: GE00 = 4C0084F0 (solid, clipped, starts on GE02). GE01 = error -(major/2) in bits 16:0, length in
  28:17; GE02 = x, major side in 28:12, quadrant in 31:29; GE03 = y, minor side in 28:12. The sides have four binary places.
  Clipping rectangle in GE05 (left, top) and GE06 (right, bottom, inclusive).
- Row: a plain copy (080082CC) with base 0; a source that begins in the middle of a line runs on into the next line.

`ArtTest` checks both before every drive; "engine" in the log has 10 and 20 (hexadecimal) if they work, and "line" shows six
rows of 16 pixels of the first line as they were read back.
