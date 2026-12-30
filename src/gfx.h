#ifndef CITYDRIVE_GFX_H
#define CITYDRIVE_GFX_H
#include "front.h"
#include "mq.h"
/* Full pages in video memory, used in turn; one of them is the screen of Palm OS,
 * wherever it lies. What the others held is saved by GfxOpen and put back by
 * GfxClose. Open only while drawing: Palm OS may move its screen in between. */
#define GFX_HISTORY 6             /* most pictures to look back */
#define GFX_OVERDRIVE 4           /* and what the demo uses */
extern UInt16 gfxWhy;             /* number of the check that refused the GPU */
extern UInt32 gfxScreen,gfxShown; /* offset of the OS screen, of the page displayed */
extern Boolean gfxPalette;        /* own colours are possible */
Boolean GfxOpen(void) FRONT;            /* false: not this hardware or no memory */
void GfxClose(void) FRONT;
void GfxShowOS(void) FRONT;             /* blank after a run, with the colours of Palm OS */
/* Own colours, used from the next flip until GfxShowOS. */
void GfxColor(UInt16 index, UInt8 red, UInt8 green, UInt8 blue) FRONT;
/* With history a byte on the display is old colour * 16 + new colour, if both were
 * drawn as TONE (city.h) of a colour. 0 = none; needs GfxCanJoin. */
Boolean GfxCanJoin(void) FRONT;
void GfxHistory(UInt16 steps) FRONT;
/* One frame: MQBegin(GfxDraw()), fills, GfxJoin, MQEnd, GfxFlip. */
UInt32 GfxDraw(void) FRONT;
void GfxJoin(void) FRONT;
/* The display goes black, till GfxFlip shows new pictures in new colours. */
void GfxBlack(void) FRONT;
UInt8 *GfxNext(void) FRONT;             /* page the flip will show, NULL: none yet */
UInt16 GfxSteps(void) FRONT;            /* history in use; less than asked for if memory is short */
UInt32 GfxSpare(UInt16 n) FRONT;        /* offset of a page not used for pictures, 0xFFFFFFFF: none */
/* The last GFX_REST bytes of the video memory, tested; 0xFFFFFFFF: not free. */
#define GFX_REST 31744UL           /* from the start of a line: 198 lines are used */
UInt32 GfxRest(void) FRONT;
void GfxFlip(void) FRONT;

void CopyLongs(void *to, const void *from, UInt16 longs) FRONT;
#endif
