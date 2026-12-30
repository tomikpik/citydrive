/* The background and the cars of the picture; everything else is in street.c and near.c. */
#include "cell.h"
#include "mq.h"
#include "sky.h"

#define SUN_H 12
static const CityU8 half[SUN_H]={4,7,8,9,10,11,11,12,12,13,13,13};
/* Down to the horizon, without the uppermost of the stripes. */
void SkyStripes(CityU16 skip)
{
    static const CityU8 light[3]={34,37,39},blue[3]={41,43,46}; CityU16 i; CityI16 y=0;
    if(soft) {                                /* eight stripes, in which every row has its own share of two colours */
        for(i=skip;i<8;i++,y=(CityI16)(y+8)) {
            const CityU16 *row=heaven[mood][i].row;
            if(streetMany) row=ManySky(i); else { tint[COLORS].fore=tint[heaven[mood][i].from].fore; tint[COLORS].back=tint[heaven[mood][i].to].fore; }
            Pattern(row);
            NewColor(COLORS); Rect(0,y,CITY_WIDTH,i<7 ? (CityI16)(y+8) : HORIZON);
        }
        Put(GE10,CHECKER); Put(GE11,CHECKER);
    } else {                                  /* rows of both colours side by side */
        Color(SKY); Rect(0,0,CITY_WIDTH,40); Color(HAZE); Rect(0,40,CITY_WIDTH,HORIZON);
        for(i=0;i<3;i++) Rect(0,light[i],CITY_WIDTH,(CityI16)(light[i]+1));
        Color(SKY); for(i=0;i<3;i++) Rect(0,blue[i],CITY_WIDTH,(CityI16)(blue[i]+1));
    }
}
void Sky(CityU16 angle, CityI16 band)
{
    static const CityU8 hill[16]={2,2,1,2,3,3,2,2,1,1,8,11,6,9,2,2}; CityU16 i,first,at,n; CityI16 x,l;
    SkyStripes(0);
    Color(MIX_FAR); Area(0,HORIZON,CITY_WIDTH,(CityI16)(HORIZON+band)); Color(ROAD); Rect(0,(CityI16)(HORIZON+band),CITY_WIDTH,CITY_HEIGHT);
    at=(CityU16)((angle&1023)*3U>>2); first=(CityU16)(at>>4); x=(CityI16)-(CityI16)(at&15);      /* 768 columns around */
    for(i=0;i<13;i++) {
        n=(CityU16)(first+i+46); while(n>=48) n=(CityU16)(n-48);
        l=(CityI16)(x+(i<<4)-32);
        if(n==5 || n==17 || n==29 || n==44) {
            CityI16 y=(CityI16)(n&1 ? 13 : 21);
            if(soft&ART_SPRITE) { Sprite(0,(CityU16)(CLOUD_X+(n&2 ? 0 : CLOUD_W+1)),CLOUD_Y,(CityI16)(l-10),(CityI16)(y-11),CLOUD_W,CLOUD_H); continue; }
            Color(LIGHT); Rect((CityI16)(l+7),(CityI16)(y-5),(CityI16)(l+17),y); Rect((CityI16)(l+3),(CityI16)(y-2),(CityI16)(l+26),(CityI16)(y+3)); Rect(l,(CityI16)(y+1),(CityI16)(l+30),(CityI16)(y+4));
            Color(HAZE); Rect((CityI16)(l+2),(CityI16)(y+4),(CityI16)(l+28),(CityI16)(y+5)); Rect((CityI16)(l+12),(CityI16)(y+2),(CityI16)(l+24),(CityI16)(y+3));
        }
        if(n==40) {                           /* the sun, low in the west, in a glow */
            CityI16 y;
            Color(MIX_PEACH); Area((CityI16)(l-19),(CityI16)(HORIZON-17),(CityI16)(l+19),HORIZON); Area((CityI16)(l-16),(CityI16)(HORIZON-23),(CityI16)(l+16),(CityI16)(HORIZON-17)); Area((CityI16)(l-10),(CityI16)(HORIZON-26),(CityI16)(l+10),(CityI16)(HORIZON-23));
            Color(LIGHT); for(y=0;y<SUN_H;y++) Rect((CityI16)(l-half[y]),(CityI16)(HORIZON-22+y),(CityI16)(l+half[y]),(CityI16)(HORIZON-21+y));
            Rect((CityI16)(l-13),(CityI16)(HORIZON-22+SUN_H),(CityI16)(l+13),HORIZON);
        }
    }
    if(soft&ART_SPRITE) {
        while(at>=2*HILL_W) at=(CityU16)(at-2*HILL_W);
        n=(CityU16)(at>=HILL_W); l=(CityI16)(n ? HILL_W-(CityI16)at : -(CityI16)at);
        for(;l<CITY_WIDTH;l=(CityI16)(l+HILL_W),n^=1) Sprite(1,HILL_X,(CityU16)(n ? HILL_Y+HILL_H : HILL_Y),l,HORIZON-HILL_H,HILL_W,HILL_H);
        return;
    }
    Color(MIX_AIR);
    for(i=0;i<11;i++,x=(CityI16)(x+16)) {
        CityI16 a=(CityI16)(hill[(first+i)&15]),b=(CityI16)(hill[(first+i+1)&15]);
        Area(x,(CityI16)(HORIZON-a),(CityI16)(x+8),HORIZON);
        Area((CityI16)(x+8),(CityI16)(HORIZON-((a+b)>>1)),(CityI16)(x+16),HORIZON);
    }
}

/* The surface of the road: for every row the chip copies a line of the picture made by
 * ArtRoad. A line belongs to a strip of the ground: it comes nearer as the car drives
 * on. When the camera turns it moves around the car, and so do the lines. */
#define ROUGH 76                  /* first row */
#define ROUGH_ROWS (CITY_HEIGHT-ROUGH)
#define NOD 3                     /* rows the horizon may move */
static CityU16 roughAt[ROUGH_ROWS+2*NOD];     /* 1/16 units from the camera */
void RoughInit(void)
{
    CityU16 i; for(i=0;i<ROUGH_ROWS+2*NOD;i++) roughAt[i]=(CityU16)(EYE*CITY_FOCAL*32UL/(2*(i+ROUGH-NOD-LEVEL_HORIZON)+1));
}
#ifdef CITY_PALM
/* Copies "rows" lines of 160 pixels; line = first + (at + way >> shift & 31), from pixel
 * "turn" (16.16, 0 to 127) on, to line "to" of the video memory and the following ones. */
void StreetRows(const CityU16 *at, CityI32 turn, CityI32 step, CityU16 rows, CityU16 way, CityU16 first, CityU16 shift, CityU16 to, Trap *t);
__asm__("
    .text
    .even
    .globl StreetRows
StreetRows:
    moveml %d3-%d7/%a2-%a4,%sp@-
    lea    %sp@(36),%a0
    moveal %a0@+,%a1
    movel  %a0@+,%d2
    movel  %a0@+,%d3
    movew  %a0@+,%d4
    subqw  #1,%d4
    movew  %a0@+,%d5
    movew  %a0@+,%d6
    movew  %a0@+,%d7
    moveaw %a0@+,%a3
    moveal %a0@,%a2
    lea    0x1F040204,%a0
    moveal #0xA0000100,%a4
Srw_loop:
    movel  %d2,%d1
    swap   %d1
    andiw  #127,%d1
    lslw   #8,%d1
    swap   %d1
    movew  %a1@+,%d1
    addw   %d5,%d1
    lsrw   %d7,%d1
    andiw  #31,%d1
    addw   %d6,%d1
    rorw   #8,%d1
    subqw  #3,%a2@(24)
    bmis   Srw_wait
Srw_send:
    movel  %d1,%a0@(8)
    movel  %a4,%a0@
    moveq  #0,%d0
    movew  %a3,%d0
    rorw   #8,%d0
    movel  %d0,%a0@(4)
    addqw  #1,%a3
    addl   %d3,%d2
    dbra   %d4,Srw_loop
    moveml %sp@+,%d3-%d7/%a2-%a4
    rts
Srw_wait:
    moveml %d1-%d2/%a1,%sp@-
    jbsr   Room
    moveml %sp@+,%d1-%d2/%a1
    lea    0x1F040204,%a0
    subqw  #3,%a2@(24)
    bras   Srw_send
");
#endif
void Rough(CityI32 view, CityI32 path, CityI16 back, CityU32 how)
{
    CityU16 i,way=(CityU16)(path>>8),row,at,shift=8,first=(CityU16)(roadRow+4*ROAD_LINES); CityI32 turn,step; const CityU16 *line=roughAt+NOD+LEVEL_HORIZON-HORIZON; CityI16 a=(CityI16)(((CityU16)view+0x2000)&0x3FFF);
    /* Lines can only be shifted, not turned: after 11 degrees they start anew from the other side. */
    a=(CityI16)(a-0x2000); step=-(MUL(a,(CityI16)(MUL(back,189)>>9))>>6); turn=MUL(a,196)+step*(ROUGH-HORIZON); at=(CityU16)(baseRow+ROUGH);
    if(trap.room<2) Room();
    Put(GE0B,0UL); Put(GE00,how);
#ifdef CITY_PALM
    {
        static const CityU8 rows[6]={80-ROUGH,87-80,96-87,110-96,128-110,CITY_HEIGHT-128};
        for(i=row=0;i<6;i++) {
            StreetRows(line+row,turn,step,rows[i],way,first,shift,at,&trap); turn+=MUL(rows[i],1)*step;
            row=(CityU16)(row+rows[i]); at=(CityU16)(at+rows[i]); shift--; if(i) first=(CityU16)(first-ROAD_LINES);
        }
    }
#else
    for(i=0;i<ROUGH_ROWS;i++,turn+=step,at++) {
        if(i==80-ROUGH) shift--;             /* the same rows, twice as deep */
        if(i==87-ROUGH || i==96-ROUGH || i==110-ROUGH || i==128-ROUGH) { shift--; first=(CityU16)(first-ROAD_LINES); }
        row=(CityU16)(first+(((CityU16)(way+line[i])>>shift)&31));
        if(trap.room<3) Room();
        trap.room=(CityU16)(trap.room-3);
        MQ_W(GE03,(HIGH(turn)&127)<<8); MQ_W(GE03+2,SWAPPED(row));
        MQ_W(GE01,CITY_WIDTH<<8); MQ_W(GE01+2,1<<8);
        MQ_W(GE02,0); MQ_W(GE02+2,SWAPPED(at));
    }
#endif
    Put(GE0B,mqBase); Put(GE00,GE_MIX);
}

/* ---- cars ---- sizes in 1/16 units */
static CityI16 carS,carC; static const Spot *carAt;
static void Box(Edge *c, CityI16 w, CityI16 back, CityI16 front)
{
    CityI32 wc=MUL(w,carC),ws=MUL(w,carS),x=MUL(back,carS),z=MUL(back,carC); const CityI32 ax=carAt->x,az=carAt->z;
    c[0].s.x=ax+((x-wc)>>4); c[0].s.z=az+((z+ws)>>4); c[1].s.x=ax+((x+wc)>>4); c[1].s.z=az+((z-ws)>>4);
    x=MUL(front,carS); z=MUL(front,carC);
    c[2].s.x=ax+((x+wc)>>4); c[2].s.z=az+((z-ws)>>4); c[3].s.x=ax+((x-wc)>>4); c[3].s.z=az+((z+ws)>>4);
    Uprights(c,4);
}
/* Its shadow. */
#define NEAR_SHADE 15360L         /* 60 units */
void CarShade(const Spot *at, CityI16 sine, CityI16 cosine, const CarType *t)
{
    Edge c[4]; carAt=at; carS=sine; carC=cosine; 
    if(streetMany && mood!=STREET_NIGHT && at->z<NEAR_SHADE) { Box(c,(CityI16)(t->wide+9),(CityI16)(t->rear-11),(CityI16)(t->front+11)); Lit(1); Ground(c,4,LIT); Undim(); }      /* its soft edge */
    Box(c,(CityI16)(t->wide+4),(CityI16)(t->rear-6),(CityI16)(t->front+6)); Dim(); Ground(c,4,SHADE); Undim();
}
