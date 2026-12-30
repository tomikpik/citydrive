#ifndef CITYDRIVE_SCENE_H
#define CITYDRIVE_SCENE_H
/* What street.c, auto.c and near.c share. Three files, because calls on the Palm reach 32 KB. */
#include "street.h"
#include "trap.h"
#include "art.h"
/* View space in 1/256 units. k = 125 * 8192 / (2 * depth): n eighths of a unit at
 * that depth are n * k / 32768 pixels. k = 0: behind the near plane, not on the screen. */
typedef struct { CityI32 x,z; } Spot;
typedef struct { Spot s; FastPoint lo,hi; CityI16 k; } Edge;     /* an upright line */
/* The row of the horizon. It moves by a row or two when the car dips its nose. Also in the assembly. */
#define LEVEL_HORIZON 64
extern CityI16 streetHorizon;
#define HORIZON streetHorizon
extern CityI32 streetRow24;       /* the same << 24, for the windows in the assembly */
#define EYE 17                    /* height of the camera; also in the assembly */
#define NEARZ 4096L               /* 16 units; what is nearer lies outside the picture */
#define FARTHEST 1280
#define SIGHT 400                 /* how far blocks are drawn */
extern CityI16 streetInverse[FARTHEST];        /* inverse.c */
#define inverse streetInverse
extern CityU16 lastColor,soft,baseRow,dim,roadRow,artRow[3];   /* soft: flags of art.h; dim: shadows are being drawn, 1: as bits, more: as dots */
extern FastPoly quad;
#define trap streetTrap
extern Trap streetTrap;           /* inverse.c; also in the assembly */
/* How far the ground under what is being drawn lies below the camera, in eighths of a unit: EYE * 8 on the
 * ground of the player. Set it with Level: eighths above that ground. Also in the assembly. */
extern CityI16 streetUp;
#define Level(h) (streetUp=(CityI16)(EYE*8-(h)))
#define UP(h) ((CityI16)(streetUp-(h)*8))
#define ROW(k,up) ((CityI16)(HORIZON+HIGH(MUL(up,k)*2)))
#define SCALE(z) (inverse[(CityU16)((z)>>7)])
/* Two colours in a fine pattern look like a new one, see mix in street.c. */
enum { MIX_BRICK=16, MIX_STONE, MIX_GLASS, MIX_AIR, MIX_FIELD, MIX_SKY, MIX_BRICKAIR, MIX_STONEAIR, MIX_BRICKDIM, MIX_STONEDIM,
    MIX_CREAM, MIX_PAVE, MIX_ROSE, MIX_WINE, MIX_SAGE, MIX_MOSS, MIX_FERN, MIX_NAVY, MIX_RED, MIX_LEAF, MIX_PINE, MIX_SILVER, MIX_SAND, MIX_SEA, MIX_FAR, MIX_POOL, MIX_PEACH, MIX_BUFF, MIX_DUSK, COLORS };
#define Color(c) do { if((c)!=lastColor) NewColor(c); } while(0)
/* Another command, or a register: constants as they are in the datasheet. */
#define SWAPPED(v) ((CityU16)((((v)>>8)&255)|(((v)&255)<<8)))
#define Put(reg,v) do { \
    if(!trap.room) Room(); \
    --trap.room; MQ_W(reg,SWAPPED(v)); MQ_W((reg)+2,SWAPPED((v)>>16)); \
} while(0)
/* The 8 rows of a pattern, two in a word, the upper one first; 1 = the first of two colours. */
#define Pattern(p) do { \
    const CityU16 *pw=(p); if(trap.room<2) Room(); \
    trap.room=(CityU16)(trap.room-2); MQ_W(GE10,pw[0]); MQ_W(GE10+2,pw[1]); MQ_W(GE11,pw[2]); MQ_W(GE11+2,pw[3]); \
} while(0)
/* Patterns: every rectangle goes through Trap_room, which counts in "left". */
#ifdef CITY_PALM
#define PHASE_ON do { trap.phase=1; trap.left=trap.room; trap.room=0; } while(0)
#define PHASE_OFF do { trap.phase=0; trap.room=trap.left; } while(0)
#else
#define PHASE_ON trap.phase=1
#define PHASE_OFF trap.phase=0
#endif
#define TEXTURED ((soft&ART_ROAD) && roadRow)
/* ---- street.c ---- */
void Room(void);
void NewColor(CityU16 c);
void Rect(CityI16 x0, CityI16 y0, CityI16 x1, CityI16 y1);
#ifdef CITY_PALM
void StreetUpright(Edge *e, CityI16 n, const CityI16 *inverse);
#define Uprights(e,n) StreetUpright(e,n,inverse)
#else
void Uprights(Edge *e, CityI16 n);
#endif
void Fill(CityU8 n, CityU16 color);
void Area(CityI16 x0, CityI16 y0, CityI16 x1, CityI16 y1);
void Dim(void);
void Dots(void);
void Lit(CityU16 edge);
void Undim(void);
void Ground(const Edge *c, CityU8 n, CityU16 color);
/* Any polygon that may reach behind the camera: corners with s, k and lo.x, their heights in units / 8. */
void Slope(const Edge *const *c, const CityI16 *h, CityU8 n, CityU16 color);
/* kind: 0, 1 pages of ArtPage, 2 the stored cars. */
void Sprite(CityU16 kind, CityU16 sx, CityU16 sy, CityI16 x, CityI16 y, CityI16 w, CityI16 h);
/* ---- auto.c ---- */
void Sky(CityU16 angle, CityI16 band);         /* band: rows of haze below the horizon */
void SkyStripes(CityU16 skip);
void RoughInit(void);
void Rough(CityI32 view, CityI32 path, CityI16 back, CityU32 how);        /* GE_COPY or GE_XOR */
/* The shadow of a car at a place in view space; sine and cosine of its direction from the camera. */
void CarShade(const Spot *at, CityI16 sine, CityI16 cosine, const CarType *t);
/* ---- photo.c ---- */
/* A car as a picture; if there is none, a plain block. own: the own car at its usual place behind the
 * camera, turned by yaw, a multiple of 4 up to KEPT_TURN (1024 a turn). down: rows lower. */
#define KEPT_TURN 60
void Vehicle(const Spot *at, CityU16 yaw, CityU16 type, CityU16 paint, CityU16 brakes, CityU16 own, CityI16 down);
/* These return 0 if there are no pictures. x, y: the feet on the screen, z: distance in 1/256 units, yaw: turned to the right, seen from behind: 0. */
CityU16 Person(CityI16 x, CityI16 y, CityU16 z, CityU16 yaw, CityU16 pose, CityU16 kind, CityU16 clothes);
CityU16 Lying(CityI16 x, CityI16 y, CityU16 z, CityU16 yaw, CityU16 kind, CityU16 clothes);       /* x, y: its middle; the head behind */
CityU16 Player(const Spot *at, CityI16 yaw, CityU16 pose);
CityU16 Sunshade(CityI16 x, CityI16 y, CityU16 z, CityU16 yaw, CityU16 color);
void KeepCars(CityU32 page, CityU8 *screen);
void Painted(void);              /* a new picture begins */
void ForgetCars(void);           /* they would look different now */
#endif
