#ifndef CITYDRIVE_CAR_H
#define CITYDRIVE_CAR_H
#include "city.h"
/* The town: 32 x 32 blocks, two islands in the sea (tests/make_map.py). Units: 1 = 21 cm. */
#define BLOCK 128                 /* from street to street; a lot has its centre at 0 */
#define TOWN (32*BLOCK)
#define PLACE_MASK (TOWN*256L-1)  /* places in 1/256 units; behind the sea in the east lies the west */
#define LOT 44                    /* half a lot; the street between two is 40 wide */
#define WIDE 28                   /* half a building */
#define SLIM 19                   /* half of its upper part */
#define COTTAGE 24
#define LAMP 41                   /* lamps at (LAMP, -20) and (-LAMP, 20) */
#define TREE 37                   /* trees stand at two corners of a lot */
enum { FLATS, TOWER, OFFICE, HOUSE, SHED, PARK, GREEN, BEACH, WATER };    /* from PARK on without a building */
/* The colours of a house, see street.c. */
enum { WALL_BRICK, WALL_STONE, WALL_GLASS, WALL_CREAM, WALL_CONCRETE, WALL_ROSE, WALL_SAGE, WALL_NAVY, WALL_SKY, WALLS };
enum { BUMP_SOFT=1, BUMP_SOMEBODY, BUMP_HARD };      /* what the car ran into just now */
typedef struct { CityU8 kind,h,foot,wall; } Lot;  /* foot: height of the wide lower part */
/* Without a building, but with a height: a landmark, its kind in "wall"; foot: its ground is paved. */
enum { LIGHTHOUSE, CRANE, WATER_TOWER, WHEEL };
#define HasLandmark(l) ((l)->h && (l)->kind>PARK)
/* Two bytes for every block. First: its Lot, a street on the east and on the north side; second: height
 * of the crossing north-east of it, a number for all that differs from block to block. */
extern const CityU8 *cityTown;   /* 32 x 32 blocks of two bytes, then one byte for each: CitySides, CityCuts */
const CityU8 *CityBlock(CityI16 column, CityI16 row);
#define BLOCK_AT(column,row) (cityTown+(((((CityU16)(row)&31)<<5)|((CityU16)(column)&31))<<1))      /* the same without a call */
#define BLOCK_EAST 64
#define BLOCK_NORTH 128
#define BlockHeight(b) ((CityI16)(((b)[1]&15)*24))     /* eighths of a unit above the sea */
#define BlockNumber(b) ((CityU16)((b)[1]>>4))
extern Lot cityPlan[];            /* not const: from other files this compiler looks for that in the wrong place */
#define BlockLot(b) (&cityPlan[(b)[0]&63])
const Lot *CityLot(CityI16 column, CityI16 row);
/* Streets around a block: 1 east, 2 north, 4 west, 8 south. Without one its ground reaches the next block. */
#define CitySides(b) ((CityU16)(cityTown[2048+(((b)-cityTown)>>1)]&15))
/* Those that leave the crossing north-east of a block: 1 north, 2 east, 4 south, 8 west. */
CityU16 CityWays(CityU16 column, CityU16 row);
/* Corners without a street of its own where one goes round (1 south-west, 2 south-east, 4 north-east, 8 north-west): the
 * ground is cut off there, from 44, 64 to 64, 44. */
#define CityCuts(b) ((CityU16)(cityTown[2048+(((b)-cityTown)>>1)]>>4))
#define BlockTree(b) ((CityI16)((b)[1]&16 ? TREE : -TREE))      /* z of the tree at +TREE; the other at -x, -z */
/* The ground at a place, eighths of a unit. Crossings are level, streets between them rise
 * evenly, a lot has the heights of the four crossings in its corners. */
CityI16 CityHeight(CityI32 x, CityI32 z);

#define TRAFFIC 10                /* other cars, always around the player */
#define NOWHERE 255
/* A car of the traffic comes from the crossing north-east of block column, row. It crosses it, arriving in
 * direction way (0 north, 1 east, 2 south, 3 west), turns (0 not, 1 right, 3 left) and goes on to the next.
 * at: how far it has come since the edge of the crossing, 1/16 units. column NOWHERE: waits for a place. */
typedef struct { CityU8 column,row,way,turn; CityI16 at; } Mover;
#define PARKED 5                  /* cars that stand somewhere, among them those the player left */
#define NO_CAR 255
typedef struct { CityI32 x,z; CityU16 heading; CityU8 type,paint; } Parked;       /* heading: 1024 a turn */
/* A car that was hit (crash.c): who, as below; so far beside its lane, 1/16 units and parts of a turn, if it belongs to the
 * traffic; how it slides, 1/4096 units and 1/256 of those parts a tick. */
#define SHOVES 5
enum { SHOVE_NONE, SHOVE_SLIDES, SHOVE_STANDS, SHOVE_BACK, SHOVE_WRECK };       /* till time is up; on its way again; for good */
typedef struct { CityU8 who,state; CityI16 x,z,turn,vx,vz,spin; CityU16 time; } Shove;
/* Somebody who was run over: place and height in 1/16 units, speed as above. man: twice the number of the block, 0 or 1 more. */
#define FALLEN 4
enum { FALLEN_NONE, FALLEN_FLIES, FALLEN_LIES, FALLEN_WALKS };
typedef struct { CityU16 x,z; CityI16 up,vx,vz,vy; CityU16 turn,man,time; CityU8 state,spare; } Fallen;
/* The player, in a car or on foot: place, heading and speed are those of whoever moves. */
typedef struct {
    CityI32 x,z;                  /* 1/256 units */
    CityI32 heading,view;         /* car and camera: 1/256 of 1024 parts of a turn */
    CityI16 speed;                /* 1/4096 units per tick of 10 ms, backwards < 0 */
    CityI16 steer;                /* -256 left to 256 right */
    CityU8 braking,bumped;        /* bumped: see below */
    Mover traffic[TRAFFIC];
    CityU16 clock;                /* ticks, for the people on the pavements */
    CityU16 dice;
    CityI32 path;                 /* the camera has gone so far ahead, 1/4096 units: the road moves under it */
    CityU8 type,paint;            /* CAR_SALOON ..., of the car driven now or last */
    CityU8 foot,leaving;          /* walking; braking to get out */
    CityU8 held; CityI8 nod;      /* KEY_USE was already down; nose down, 1/16 rows of the picture */
    CityI16 back;                 /* camera behind the player, 1/16 units */
    CityI16 slideX,slideZ;        /* the camera still looks so far beside him, 1/16 units */
    Parked parked[PARKED];
    CityI16 pushX,pushZ,spin;     /* the own car after a bump: it skids and turns besides what its wheels do */
    CityU16 going;                /* a bit for every car of the traffic that moved just now */
    CityU16 loose,late,beat;      /* number of shoves; the ticks of the picture before; 0 and 1 in turn */
    Shove shove[SHOVES];
    Fallen fallen[FALLEN];
} Car;
#define FOOT_BACK (26*16)         /* the camera behind a walker; behind a car: CarType.back */
#define MAN 68                    /* 1.8 m, eighths of a unit */
/* Two people walk to and fro on two sides of a block with a pavement, a unit a step. number: ManNumber, i: 0 or 1. */
#define PATH 33                   /* from the middle of the block */
#define HasPeople(kind) ((kind)<HOUSE || (kind)==SHED || (kind)==BEACH)
#define ManNumber(b) ((CityU16)(BlockNumber(b)*5+((b)[0]&63)))        /* of a block: for all that differs from block to block */
#define ManWalked(clock) ((CityU16)((CityU32)(clock)*17U>>8))
#define ManStep(number,i,walked) ((CityU16)(((walked)+(number)*13+(i)*47)%104))
#define ManAlong(t) ((CityI16)((t)<52 ? (t)-26 : 78-(t)))
#define ManSide(number,i) ((CityU16)(((number)+(i)*3)&3))       /* +x -x +z -z */
#define ManKind(number,i) ((CityU16)(((number)+(i)*5)%3))
#define ManClothes(number,i) ((CityU16)(((number)*3+(i)*5)&15))
/* Everything about a kind of car, for driving and drawing. Lengths in 1/16 units from
 * the middle, heights in eighths of a unit above the road. */
enum { CAR_SALOON, CAR_SPORTS, CAR_VAN, CAR_TAXI, CAR_PICKUP, CAR_TRUCK, CAR_GARBAGE, CAR_TYPES };
typedef struct {
    CityI16 wide,rear,front;      /* the body */
    CityI16 foot,belt;            /* its lower and upper side */
    CityI16 low[3],high[3];       /* half width, rear, front of the cabin at the belt and the roof */
    CityI16 roof,nose;            /* nose: the front end; the bonnet falls to it from the cabin */
    CityU8 window[4];             /* sides of the cabin: from, to; rear: from, to the top; sixteenths */
    CityU8 type,extra;            /* CAR_SALOON ...; CAR_SIGN, CAR_WING */
    CityU8 paint;                 /* of the own car, a number of street.c */
    CityI16 top,start,go;         /* speed, 1/4096 units a tick; more a tick below, above half of it */
    CityI16 brake,turn;           /* less a tick; turning, 900 = 125 degrees a second */
    CityI16 back;                 /* the camera behind it; as in models/cars.py */
} CarType;
#define CAR_SIGN 1
#define CAR_WING 2
const CarType *CarKind(CityU16 type);
CityU16 CarTraffic(CityU16 i);    /* type of another car */
CityU16 CarCoat(CityU16 i);       /* and its paint */
#define KEY_GAS 1
#define KEY_BRAKE 2               /* and backwards */
#define KEY_LEFT 4
#define KEY_RIGHT 8
#define KEY_USE 16                /* get out, get in */
/* Into a car of this type at the start; the type is kept by CarStart. */
void CarChoose(Car *c, CityU16 type);
void CarStart(Car *c);
/* The car a walker can get into: 1 to PARKED, then the traffic; 0: none near enough. */
CityU16 CarReach(const Car *c);
void CarMove(Car *c, CityU16 keys, CityU16 ticks);
/* Place and heading (1024 a turn) of another car. */
CityU16 TrafficPlace(const Car *c, CityU16 i, CityI32 *x, CityI32 *z);
CityU16 CarKmh(const Car *c);
#endif
