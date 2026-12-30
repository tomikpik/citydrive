#ifndef CITYDRIVE_BUMP_H
#define CITYDRIVE_BUMP_H
#include "car.h"
#include "front.h"
/* What car.c (driving, traffic) and crash.c (what happens when cars or people are hit) need of each other. */
CityI32 CarApart(CityI32 a, CityI32 b);        /* a - b, the short way around the town */
CityI16 CarToward(CityI16 v, CityI16 to, CityI16 step);
/* Obstacles of the block around a disc: thin is its size for posts and trees, room that for walls. Returns 1 at a hit. */
CityU16 CarWalls(CityI32 *px, CityI32 *pz, CityI16 thin, CityI16 room, CityU16 sea);
/* The way over a crossing, 1/16 units: straight on, a quarter circle of 11 or one of 29 units. */
extern CityI16 carAcross[4];
#define TRAFFIC_SPEED 9           /* 1/16 units a tick: 42 km/h */
#define SIDE (9*16)               /* from the middle of the street, on the right */
#define EDGE (20*16)              /* half a crossing */
#define STREET (88*16)            /* between two crossings */
/* half the length of another car */
#define LONG(i) (CarKind(CarTraffic(i))->front)
/* From its middle to the crossing where it waits: long ones farther away, others need room to turn. */
#define WAIT(i) (LONG(i)+(LONG(i)>>1))
/* ---- crash.c ---- in the second part of the program. A car as "who": of the traffic, then the parked ones, then the own one */
#define OWN_CAR (TRAFFIC+PARKED)
Shove *CrashFind(const Car *c, CityU16 who) FRONT;           /* 0: nobody hit it */
void CrashDrop(Car *c, CityU16 who) FRONT;                   /* it is gone, or somebody else drives it */
CityU16 CrashCars(Car *c, CityU16 one, CityU16 two) FRONT;   /* do they touch? Apart again and off with new speeds; how hard, 0: no */
CityU16 CrashWall(Car *c, CityU16 who, CityI32 dx, CityI32 dz) FRONT;        /* a wall pushed it so far */
CityU16 CrashPeople(Car *c, CityU16 who) FRONT;              /* runs over whoever stands there */
void CrashMove(Car *c, CityI16 n) FRONT;                     /* all that slides or flies, n ticks, at most 4 */
void CrashWait(Car *c, CityU16 ticks) FRONT;                 /* and what comes afterwards, once a picture */
void CrashBack(Car *c, Shove *s, CityU16 way, CityI16 step, CityU16 ticks) FRONT;     /* on its way, nearer to its lane */
#endif
