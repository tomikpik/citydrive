#ifndef CITYDRIVE_ART_H
#define CITYDRIVE_ART_H
#include "city.h"
#include "mq.h"
#include "front.h"
/* What the MQ1100 can do beside plain rectangles. Nobody has tried this on an m130
 * before, so ArtTest draws samples into a hidden page and reads them back; what does
 * not come out as the datasheet says is not used. */
#define ART_MIX 1                 /* rectangles of two colours, 8x8 pattern */
#define ART_ANCHOR 2              /* the pattern starts at the rectangle: needs a phase */
#define ART_DIM 4                 /* patterns with holes: shadows */
#define ART_SPRITE 8              /* copies with a transparent colour */
#define ART_ROAD 32               /* plain copies that run on into the next line of the memory */
#define ART_GRAIN 64              /* the same with exclusive or */
#define ART_SHADE 128             /* bits of what is there can be set: real shadows and light */
#define ART_SOFT 256              /* the same with a pattern: their soft edges */
#define ART_LINE 16               /* lines one pixel wide, cut off at a rectangle */
#define GE_MIX 0x080082F0UL       /* pattern ? GE12 : GE13 */
#define GE_DIM 0x080482F0UL       /* pattern ? GE12 : what is there */
#define GE_SHADE 0x480082FAUL     /* GE12 | what is there */
#define GE_SOFT 0x080482FAUL      /* pattern ? GE12 | what is there : what is there */
#define GE_SPRITE 0x080182CCUL    /* copy, but not the colour in GE04 */
#define GE_LINE 0x4C0084F0UL      /* line in the colour of GE12, clipped, start on GE02 */
#define GE04 0x210
#define GE05 0x214                /* clipping: left, top */
#define GE06 0x218                /* right, bottom, both still inside */
#define GE10 0x240                /* pattern, lines 0 to 3 and 4 to 7 */
#define GE11 0x244
#define GE13 0x24C                /* second colour */
#define CHECKER 0x55AA55AAUL
extern CityU16 streetMany;        /* many colours, see street.h: then the palettes below have STREET_TONES entries */
#define ART_KEY 1                 /* the transparent colour */
/* From x,y on: major and minor side of the line, quadrant (datasheet, register 4-87).
 * Lengths have four binary places in the chip, so they fill the upper halfwords. */
#define LINE_ERROR(major) ((CityU16)(0-((major)<<3)))
#define LINE_LENGTH(major) ((CityU16)((((major)+1)<<1)|1))
#define LINE_MAJOR(major,quadrant) ((CityU16)((major)|((quadrant)<<13)))
/* One line, with GE_LINE in GE00 and a clipping rectangle. */
void ArtLine(CityU16 x, CityU16 y, CityU16 major, CityU16 minor, CityU16 quadrant) FRONT;
/* What the last ArtTest read back of its first line, 6 rows of 16 pixels, for the log. */
extern CityU16 artLines[6];
/* Which lines came out right: bits 0 to 7 the quadrants, 8 and 9 cut off on the right and below.
 * ART_LINE: all quadrants. And what the first wrong ones looked like. */
#define ART_WAYS 0xFFU
#define ART_BAD 3
#define ART_DOTS 14
typedef struct { CityU16 line,count; CityU8 x[ART_DOTS],y[ART_DOTS]; } ArtBad;   /* count 0xFFFF: none */
extern CityU16 artGood; extern ArtBad artBad[ART_BAD];
/* bits: address of a hidden page, offset: the same in video memory. */
CityU16 ArtTest(volatile CityU8 *bits, CityU32 offset) FRONT;
typedef struct { CityU8 x,y; } ArtPlace;
#define ART_SIZES 18              /* crowns of trees, 3 to 54 pixels in steps of 3 */
#define ArtWidth(size) ((CityI16)(3+3*(size)))
ArtPlace ArtTree(CityU16 size);
#define CLOUD_W 50                /* two clouds in the first page only */
#define CLOUD_H 17
#define CLOUD_X 56
#define CLOUD_Y 137
#define HILL_W 96                 /* the horizon, 192 columns in two pieces, in the second page */
#define HILL_H 12
#define HILL_X 56
#define HILL_Y 136
/* The surface of the ground, a third page: five times 32 rows for strips of the ground, the nearest first, and one row
 * more. A row of the picture is a copy of one of them from anywhere on; it runs on into the next. */
#define ROAD_LINES 32
#define ROAD_ZONES 5
extern const CityU8 *artGround;  /* a resource made by models/ground.py; 0: a plain road */
/* grain: not the road itself, but what changes a ground of any colour with GE_XOR; needs colours as TONE makes them. */
void ArtRoad(CityU8 *bits, const CityU8 *palette, CityU16 grain) FRONT;
/* One page of crowns: kind 0 round, 1 palm. */
extern const CityU8 *artCrowns;  /* a resource made by models/people.py; 0: trees without leaves */
void ArtPage(CityU8 *bits, CityU16 kind, const CityU8 *palette) FRONT;
#endif
