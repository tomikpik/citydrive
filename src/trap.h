#ifndef CITY_TRAP_H
#define CITY_TRAP_H
#include "city.h"
#include "mq.h"
/* Polygon filler for the GPU: rows between a left and a right edge become
 * rectangles, equal rows are joined. Assembly on the Palm, C elsewhere.
 * Corners must run so that going on from the top one leads down the left side
 * (true for every surface that faces the camera).
 * The offsets of the fields are used by the assembly. */
#define TRAP_UP 0xFC00            /* rounds up, but not for tiny errors of the steps;
                                   * also in the assembly */
typedef struct {
    CityI32 x[2];                 /*  0 left, right edge, 16.16 plus TRAP_UP; */
    CityI32 step[2];              /*  8 8.24 when "in" */
    CityU32 y,end;                /* 16 rows of the trapezoid << 8 */
    CityU16 room,failed;          /* 24 free FIFO entries; GPU timed out */
    const FastPoint *first,*last; /* 28 corners */
    const FastPoint *at[2];       /* 36 lower ends of both edges */
    CityI16 until[2];             /* 44 and their rows */
    CityI16 stop,limit;           /* 48 */
    CityU16 in,spare;             /* 52 no clipping at the sides */
    const CityU16 *inverse;       /* 56 65536/n for 3 to 255 */
    CityU32 phase;                /* 60 not 0: every rectangle says where the pattern starts.
                                   * Set room to 0 as well: the assembly looks here only
                                   * after waiting for the FIFO. */
    CityU32 waits;                /* 64 polls while the FIFO was full */
    CityU16 left;                 /* 68 places in the FIFO while there is a phase */
} Trap;
void TrapInit(Trap *t);
void TrapPoly(Trap *t, const FastPoly *q);
CityI32 TrapSlope(CityI16 dx, CityI16 dy);    /* 16.16, rounded toward zero */
#endif
