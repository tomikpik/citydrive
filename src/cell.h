#ifndef CITYDRIVE_CELL_H
#define CITYDRIVE_CELL_H
/* What only street.c and ground.c share: a block in view. */
#include "scene.h"
/* What fast.c uses has longer names. */
#define sn streetSn
#define cs streetCs
#define cov streetCov
#define pane streetPane
extern CityI16 streetSn,streetCs;
extern CityU16 streetMood,streetLeft,streetFacing;       /* streetFacing: direction of the camera, 1024 a turn */
#define mood streetMood
#define Without(part) (streetLeft&(part))
typedef struct { CityI32 d,e; } Turned;
extern Turned turnLot;
void Turn(Turned *t, CityI16 w);
typedef struct { CityI16 x0,x1,k0,k1,behind; } Bounds;      /* what of it is not behind the near plane */
#ifdef CITY_PALM
void StreetSquare(Edge *c, const Spot *m, const Turned *t, const CityI16 *inverse, Bounds *b);
#define Square(c,m,t,b) StreetSquare(c,m,t,inverse,b)
#else
void Square(Edge *c, const Spot *m, const Turned *t, Bounds *b);
#endif
/* ---- what nearer walls cover ---- see street.c */
#define COLS (CITY_WIDTH/8)
extern struct Rows { CityI16 top,base; } streetCov[COLS];
#ifdef CITY_PALM
void StreetCover(const Edge *a, const Edge *b);
CityU16 StreetHidden(CityI16 x0, CityI16 x1, CityI16 top, CityI16 base);
#define Cover StreetCover
#define Hidden StreetHidden
#else
void Cover(const Edge *a, const Edge *b);
CityU16 Hidden(CityI16 x0, CityI16 x1, CityI16 top, CityI16 base);
#endif
typedef struct { Edge a,b; Spot from; CityU8 side,cut; } Face;
typedef struct { CityI16 x,y,k; CityU16 z,look; } Man;         /* a passer-by on the screen; look: direction and step << 10 */
typedef struct {
    CityI32 depth; Spot m; CityI16 x,z;       /* centre from the camera, 1/16 units */
    const Lot *lot; const CityU8 *block; CityI16 side;
    /* Ground: corners -x-z, +x-z, +x+z, -x+z, one more for each that is cut off; the crossing they lie at. Its heights
     * and that of the middle in eighths above the ground of the player; flat: all the same. */
    Edge ground[7],corner[4],tree[2],lamp[2],thing; CityU8 at[7],corners; CityI16 h[4],up; CityU8 flat,sides; Man man[2];
    Face lower[2],upper[2]; CityU8 lowers,uppers,showGround,showHouse,shade;
    CityU8 things,beside; CityU16 number;            /* seen: 1, 2 trees, 4, 8 lamps, 16, 32 walkers, 64 a park, 128 a thing at a street; for all that differs from block to block */
    CityI16 cars[2];              /* the first car to draw before, after this block; -1: none */
} Cell;
CityI16 Lie(const Cell *q, CityI16 x, CityI16 z);
#define Number(q) ((q)->number)   /* blocks differ by their place in the plan of the town */
#define CELLS 25                  /* 18 were the most in 7500 pictures of a drive */
/* How far a block reaches from its middle, and that beside the edge of the picture (times 1.187): with its streets
 * when they are drawn one by one; without, when all lies on the level of the player. */
#define REACH 120
#define ASIDE 142
#define RING 4                    /* blocks to every side */
#define SIMPLE 40000L             /* 200: lamps, doors, cornices, shadows */
#define RICH 19600L               /* 140 units */
#define Unit(e) ((CityI16)((CityU16)(e)->k>>10))        /* 4 units in pixels */
extern struct Tint { CityU16 fore,none,back,none2; } tint[COLORS+2];       /* a colour as the chip takes it, see NewColor */
/* colors.c, when streetMany is set */
CityU8 ManyByte(CityU16 state);
void ManyTints(void);
const CityU16 *ManySky(CityU16 i);
CityU16 ManyGrain(CityU16 color);
enum { MANY_CAR, MANY_FOLK, MANY_SHADE };
void ManyPaint(CityU8 *to, CityU16 what, CityU16 paint, CityU16 brakes);
#define LIT (COLORS+1)            /* the bit SHADED alone, see Lit; COLORS: a band of the sky */
void Heights(Edge *c, CityI16 n, CityI16 foot, CityI16 top);     /* of upright lines, units */
extern Cell *streetLine[CELLS];
#define OTHERS (TRAFFIC+PARKED+FALLEN)
extern struct Other { Spot s; CityU16 yaw; CityI16 next,up; CityU8 type,paint; } streetOther[OTHERS];       /* the other cars in view, and those they ran over: type CAR_TYPES and more */
#define other streetOther
extern CityI16 streetUnder;       /* height of the ground of the player */
#define under streetUnder
extern CityI16 raised;            /* what lies on the ground is higher by so much, eighths of a unit */
void Move(Spot *to, const Spot *from, CityI16 x, CityI16 z);
void Cut(Edge *out, const Edge *a, const Edge *b);     /* where a line meets the near plane */
void Phased(void);                /* quad in a mixed colour */
/* ---- ground.c ---- and what of car.c street.c needs: farther away than a short call reaches */
typedef struct {
    void (*turn)(CityI16 low);                /* the lengths of a picture, first of all; low: is any ground lower than the player's? */
    void (*plot)(Cell *q, Bounds *b);         /* corners of the ground, and where they lie */
    void (*streets)(const Cell *q, CityU16 cull);           /* where they are not level */
    void (*lay)(const Cell *q, CityU16 color, CityI16 lift);        /* fills the ground; lift: eighths above it */
    void (*slabs)(const Cell *q);
    void (*shadow)(const Cell *q);
    void (*marks)(const Cell *q, CityU16 cull);
    void (*shore)(const Cell *q);
    void (*shades)(const Cell *q);
    void (*landmark)(const Cell *q, CityU32 clock);
    void (*lights)(CityU16 n);
    void (*beam)(const Car *car, const Spot *m);
    CityU16 (*place)(const Car *c, CityU16 i, CityI32 *x, CityI32 *z);
    const CarType *(*kind)(CityU16 type);
    CityU16 (*traffic)(CityU16 i),(*coat)(CityU16 i);
    void (*others)(const Car *car, CityU16 cull, CityI32 cx, CityI32 cz, CityU16 angle, CityU16 n);
} StreetFar;
extern StreetFar streetFar;
#endif
