#ifndef CITYDRIVE_CITY_H
#define CITYDRIVE_CITY_H
/* No Palm OS dependencies: the renderer and the car also run in tests on the computer. */
#if defined(CITY_PALM)
#include <PalmOS.h>
typedef Int8 CityI8;
typedef Int16 CityI16;
typedef Int32 CityI32;
typedef UInt16 CityU16;
typedef UInt8 CityU8;
typedef UInt32 CityU32;
#else
#include <stdint.h>
typedef int8_t CityI8;
typedef int16_t CityI16;
typedef int32_t CityI32;
typedef uint16_t CityU16;
typedef uint8_t CityU8;
typedef uint32_t CityU32;
#endif
#define CITY_WIDTH 160
#define CITY_HEIGHT 160
#define CITY_FOCAL 125
/* The colours of the city, street.c has their values. */
/* Colours of the ground come in pairs of a lighter and a darker one, 13 = GRAIN apart as numbers (exclusive or): road and
 * shade, grass and leaf, pavement and its joints, both of the sand, both of the water. See Rough in auto.c. */
enum { SKY, BRICK2, ROAD, PAVE, GRASS, LIGHT, BRICK, GLASS2, STONE, LEAF, GLASS, RED, DARK, HAZE, STONE2, SHADE };
/* A pixel: the colour in bits 0 to 3; bit 4: it lies in a shadow, after dark in the light (Dim, Lit in paint.c); bits 5 to 7:
 * of the colour what the picture four steps later needs to know of this one, see Colors in main.c. Colours that are 13
 * apart look alike and have the same there. Exclusive or with TONE(a)^TONE(b) turns a into b, and all others in the same way. */
#define KIND(c) ((((c)>>1)&1)|((((c)^((c)>>2))&1)<<1)|((((c)>>2^(c)>>3)&1)<<2))
#define TONE(c) ((c)|KIND(c)<<5)
#define SHADED 16
typedef struct { CityI16 x,y; } FastPoint;
typedef struct { CityU8 color,n; FastPoint p[8]; } FastPoly;    /* trap.c knows the offsets */
CityI16 CitySine(CityU16 angle);  /* 1024 a turn, times 256 */
#ifdef CITY_PALM
#define HIGH(v) ({ CityI32 hv=(v); __asm__("swap %0" : "=d" (hv) : "0" (hv) : "cc"); (CityI16)hv; })
#else
#define HIGH(v) ((CityI16)((v)>>16))
#endif
/* 32 by 16 bits; the result must fit into 16. */
#ifdef CITY_PALM
#define DIV(a,b) ({ CityI32 dv=(a); CityI16 dw=(b); __asm__("divs %1,%0" : "=d" (dv) : "d" (dw), "0" (dv) : "cc"); (CityI16)dv; })
#else
#define DIV(a,b) ((CityI16)((a)/(b)))
#endif
#define MUL(a,b) ((CityI32)(CityI16)(a)*(CityI16)(b))
#endif
