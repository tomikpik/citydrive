#ifndef CITYDRIVE_WORLD_H
#define CITYDRIVE_WORLD_H
#include "car.h"
#include "front.h"
/* The map of the town in the menu: from straight above, or tilted with its houses standing up. The camera never turns:
 * north is up, so every front wall is a rectangle, and all that lies at one z shares a scale. */
#define WORLD_TILT 176            /* the most, 1024 a turn: 62 degrees */
#define WORLD_ZOOMS 5
typedef struct {
    CityI32 x,z,toX,toZ;          /* the middle of the picture, 1/256 units, and where it goes */
    CityI16 scale,tilt;           /* pixels a unit * 32768 in the middle */
    CityU8 zoom,steep;            /* step of the zoom; tilted? both are reached little by little */
    CityU16 clock;                /* ticks */
} World;
void WorldStart(World *w) FRONT;
/* Between MQBegin and MQEnd, like StreetDraw. */
void WorldDraw(const World *w, const CityU8 *palette) FRONT;
/* The signs, into the finished picture. pressed: what the pen holds down. */
void WorldPaint(CityU8 *page, const World *w, const Car *c, CityU16 pressed) FRONT;
enum { WORLD_NONE, WORLD_BACK, WORLD_LESS, WORLD_MORE, WORLD_LEAN };
CityU16 WorldHit(CityI16 x, CityI16 y) FRONT;
void WorldPress(World *w, CityU16 what, const Car *c) FRONT;
void WorldDrag(World *w, CityI16 dx, CityI16 dy) FRONT;            /* the pen has moved by pixels */
/* The steering buttons move the picture; lean 1, -1: tilt it by hand. */
void WorldMove(World *w, CityU16 keys, CityI16 lean, CityU16 ticks) FRONT;
/* Pixel of a place in units; up: units above the sea. 0: behind the camera. */
CityU16 WorldPoint(const World *w, CityI16 x, CityI16 z, CityI16 up, CityI16 *sx, CityI16 *sy) FRONT;
/* A picture of the flight: t from 0, behind the player, to FLIGHT ticks, where the map is seen as in *map. */
#define FLIGHT 200
/* The map as it is first seen from the street: over the player. */
void WorldOver(World *w, const Car *c) FRONT;
void FlightDraw(Car *c, const World *map, CityU16 t, const CityU8 *palette) FRONT;
#endif
