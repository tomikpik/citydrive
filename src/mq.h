#ifndef CITYDRIVE_MQ_H
#define CITYDRIVE_MQ_H
#include "city.h"
/* MediaQ MQ1100 of the Palm m130 (datasheet 12-00026 Rev D, chapter 4.11).
 * A 32-bit register is two halfwords, low one first, each with its bytes
 * swapped. A command starts when the second half of GE02 is written. */
#define MQ_VRAM 0x1F000000UL
#define MQ_REGS 0x1F040000UL
#define MQ_PAGE 25600U            /* 160 x 160 x 8 bpp */

#define CC01 0x004                /* FIFO state, engine busy */
#define MM01 0x084                /* memory clock and bursts */
#define GC00 0x180
#define GC0C 0x1B0                /* start of the displayed page */
#define GC1D 0x1F4                /* line being displayed */
#define GE00 0x200                /* command */
#define GE01 0x204                /* width, height */
#define GE02 0x208                /* destination x, y */
#define GE03 0x20C                /* source x, y */
#define GE0A 0x228                /* stride, depth */
#define GE0B 0x22C                /* base address */
#define GE0C 0x230                /* start conditions */
#define GE12 0x248                /* solid colour */
#define GE_FILL 0x480082F0UL      /* solid pattern, PATCOPY, start on GE02 */
#define GE_JOIN 0x480082CAUL      /* solid pattern ? source : destination, bit by bit */
#define GE_AND 0x480082C0UL       /* source & solid pattern */
#define GE_COPY 0x080082CCUL      /* SRCCOPY inside video memory */
#define GE_XOR 0x08008266UL       /* source ^ destination */

#ifdef CITY_PALM
#define MQ_W(off,v) (*(volatile CityU16 *)(MQ_REGS+(off))=(CityU16)(v))
#define MQ_R(off) (*(volatile CityU16 *)(MQ_REGS+(off)))
#else
void MQ_W(CityU16 off, CityU16 v);
CityU16 MQ_R(CityU16 off);
#endif

/* Free command FIFO entries known without asking the chip. */
extern CityU16 mqFree;
extern CityU32 mqBase;            /* of the last MQBegin */
extern CityU8 mqFailed;           /* a wait timed out: stop using the engine */
void MQRoom(void);                /* waits until several entries are free */
void MQWrite(CityU16 off, CityU32 value);
CityU32 MQRead(CityU16 off);
void MQIdle(void);
void MQBegin(CityU32 base);       /* saves the engine state of Palm OS */
void MQEnd(void);                 /* waits, then restores it */
void MQColor(CityU8 color);
/* Pages at from and to (multiples of 160): the upper half of every byte stays, the
 * lower half comes from "from". Inside MQBegin and MQEnd, as the last command. */
extern CityU16 mqNew;             /* the bits of a pixel that MQJoin takes from the new picture */
void MQJoin(CityU32 from, CityU32 to);
/* Full-height strip from page to page with any command; color is the solid pattern. */
void MQBlit(CityU32 command, CityU8 color, CityU32 from, CityU16 fromX, CityU32 to, CityU16 toX, CityU16 w);
void MQCopy(CityU16 sx, CityU16 sy, CityU16 dx, CityU16 dy, CityU16 w, CityU16 h);
/* Coordinates and sizes below 256 fit one byte: no 32-bit shifts needed. */
#define MQ_RECT(x,y,w,h) do { \
    if(mqFree<2) MQRoom(); \
    mqFree-=2; \
    MQ_W(GE01,(CityU16)(w)<<8); MQ_W(GE01+2,(CityU16)(h)<<8); \
    MQ_W(GE02,(CityU16)(x)<<8); MQ_W(GE02+2,(CityU16)(y)<<8); \
} while(0)
#endif
