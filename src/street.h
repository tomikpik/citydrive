#ifndef CITYDRIVE_STREET_H
#define CITYDRIVE_STREET_H
#include "car.h"
#include "front.h"
/* The town seen from behind the car. Drawn straight to the GPU, between MQBegin and
 * MQEnd. */
#define STREET_COLORS 16
#define STREET_TONES 64           /* the palette for the functions below: a byte for every state of a pixel, see colors.c */
#define STREET_LIGHT 5            /* for text */
#define STREET_DARK 12
#ifdef CITY_PALM
#define STREET_ROOM 3490          /* longs for the blocks in view */
#else
#define STREET_ROOM 8000
#endif
typedef CityU8 StreetRgb[3];
const StreetRgb *StreetColors(void);
/* Red, green, blue (part 0 to 2) of a colour; shaded: in a shadow, after dark in the light of a lamp. In props.c. */
CityU8 StreetColor(CityU16 c, CityU16 shaded, CityU16 part) FRONT;
/* 1: 32 colours and half shades, 0: 16 colours. Fills the palette; before ArtPage and StreetKeep. */
void StreetMany(CityU16 on, CityU8 *palette);
extern CityU16 streetMany;
/* With many colours: red, green, blue for a byte on the display, the old kind of colour in bits 6 and 7. */
void StreetEntry(CityU16 index, CityU8 *c);
/* The light: other colours; after dark also lamps and headlights. */
enum { STREET_GOLDEN, STREET_NIGHT, STREET_MOODS };
void StreetMood(CityU16 mood);
/* 1: the picture nods with the brakes and the car shakes a little. At the start: 0. */
void StreetCamera(CityU16 on);
/* Makes the tables, before the first picture. */
void StreetInit(void);
/* Soft shades, trees and clouds from art.c. flags: what ArtTest found, 0 = plain
 * pictures. page: where ArtPage has put both kinds of trees. */
void StreetSoft(CityU16 flags, CityU32 page0, CityU32 page1);
/* The page of ArtRoad, with the row behind it, before StreetSoft; 0xFFFFFFFF: none. */
void StreetRoad(CityU32 page);
/* STREET_KEEP bytes of video memory for pictures of cars, after StreetSoft; 0xFFFFFFFF: none. screen:
 * where the video memory begins. */
#define STREET_KEEP 31520UL
void StreetKeep(CityU32 page, CityU8 *screen);
/* The pictures of the cars, resources made by models/cars.py; 0 = none: cars from polygons. */
extern const CityU8 *streetPhoto[2*CAR_TYPES];                         /* the second half: what is too long for one resource */
/* Those of the people and sunshades, made by models/people.py: three kinds of passers-by, near and far, the player, a sunshade, passers-by who were run over. */
#define STREET_PLAYER 6
#define STREET_SHADE 7
#define STREET_LYING 8
#define STREET_FOLK 9
extern const CityU8 *streetFolk[STREET_FOLK];
/* Not 0: when a car needs a new picture while many others were made, one of nearly the same size is shown for up to
 * three pictures. Else a picture depends on nothing but the car. */
extern CityU16 streetHaste;
extern CityU16 streetMade;        /* counts the pictures of cars that were made */
/* What every picture needs first; StreetDraw does it itself. */
void StreetBegin(const CityU8 *palette);
/* cull: leave out what nearer buildings cover and use stored pictures of the own car;
 * the picture stays the same. Returns the number of buildings drawn. */
CityU16 StreetDraw(const Car *car, CityU16 cull, const CityU8 *palette);
/* ---- for measuring, see watch.h ---- */
/* Parts to leave out; 0 as always. */
#define PART_SKY 1                /* with the road below it */
#define PART_GROUND 2             /* pavements, grass, kerbs, ponds */
#define PART_SLABS 4
#define PART_GRAINS 8
#define PART_MARKS 16
#define PART_SHADOWS 32
#define PART_HOUSES 64            /* and everything on them */
#define PART_WINDOWS 128
#define PART_EXTRAS 256           /* roofs, curtains, doors, goods */
#define PART_TREES 512            /* and lamps */
#define PART_PEOPLE 1024
#define PART_CARS 2048
#define PARTS 12
#define PART_OWN 4096             /* the player, for the menu */
void StreetLeave(CityU16 parts);
/* Called at the end of every phase, 0: not at all. */
enum { AT_SETUP, AT_SKY, AT_FIND, AT_SEE, AT_GROUND, AT_SLABS, AT_SHADOWS, AT_GRAINS, AT_MARKS, AT_TRAFFIC,
    AT_CARS, AT_TREES, AT_HOUSES, AT_WINDOWS, AT_EXTRAS, AT_OWN, PHASES };
typedef void (*StreetPhase)(CityU16 phase);
void StreetProbe(StreetPhase f);
/* Called every few milliseconds while a picture is drawn, for the music; 0: not at all. */
extern void (*streetBeat)(void);
#define BEAT do { if(streetBeat) streetBeat(); } while(0)
#endif
