#include "world.h"
#include "scene.h"
#include "mq.h"
#include "title.h"
#include "stickers.h"
#define FOCAL 180                 /* pixels */
#define NEAREST 190               /* units from the camera; what is nearer lies below the picture */
#define RISE_OF 6                 /* units a level of the ground: twice as steep as it is */
#define TALL(h) ((CityI16)((h)+((h)>>1)))      /* houses, too, stand out more */
#define MOST 260                  /* nothing is higher */
/* Of the ground of a block, by kind, and its house by wall: front, side, roof. No tables in functions, see front.h. */
static const CityU8 soil[9]={PAVE,STONE2,STONE2,GRASS,STONE2,LEAF,GRASS,STONE,GLASS};
static const CityU8 coat[WALLS][3]={ {BRICK,BRICK2,HAZE},{STONE,STONE2,LIGHT},{GLASS,GLASS2,STONE},{LIGHT,STONE,STONE},{PAVE,STONE2,STONE},{HAZE,BRICK,STONE},{MIX_SAGE,LEAF,LIGHT},{GLASS2,DARK,SKY},{SKY,GLASS2,HAZE} };
static const CityU8 lacquer[8]={RED,PAVE,LIGHT,GLASS,LEAF,HAZE,BRICK,STONE};      /* a car far away, by its paint */
static const CityI16 zooms[WORLD_ZOOMS]={1330,2350,4150,7000,11000};
typedef struct { CityI16 k,up,y; } Row;        /* everything at one z: scale, that of heights, row of the sea there */
#define LEVELS 11
typedef struct { Row r; CityI16 x[34],at[LEVELS]; } Line;       /* the crossings from west to east; the row of every level of the ground */
static struct { CityI16 x,z,deep,sine,cosine,nearest; CityU16 close,small; } eye;       /* small: a row far away, drawn simply */
static const CityU8 *lastTone,*lastBlock;      /* of the nearest row that was drawn */
static CityI16 lift;              /* in the flight: the camera flies so much higher, over the hill of the player */
static CityU8 tone[1024];         /* of every block; 255: open sea */
static void Place(Row *r, CityI16 dz) FRONT;
#define Across(r,dx) ((CityI16)(CITY_WIDTH/2+HIGH(MUL((r)->k,dx)*2)))
#define Above(r,h) ((CityI16)((r)->y-HIGH(MUL((r)->up,h)*2)))
static void Levels(Line *l, CityI16 dz) FRONT;
static void Crossings(Line *l, CityI16 from, CityI16 to) FRONT;
static void Small(const CityU8 *b, CityI16 x, CityI16 half, CityI16 foot, CityI16 up, CityI16 deep) FRONT;
static void Water(const CityU8 *b, CityI16 n, const Line *far, const Line *near) FRONT;
static void Soil(const CityU8 *b, const CityU8 *t, CityI16 dx, CityI16 n, const Line *line) FRONT;
static void Aim(const World *w) FRONT;
static void Quad(CityI16 x0, CityI16 y0, CityI16 x1, CityI16 y1, CityI16 x2, CityI16 y2, CityI16 x3, CityI16 y3, CityU16 color) FRONT;
static void Flat(CityI16 l0, CityI16 r0, CityI16 y0, CityI16 l1, CityI16 r1, CityI16 y1, CityU16 color) FRONT;
static void Tower(const Row *front, const Row *back, CityI16 dx, CityI16 half, CityI16 low, CityI16 high, const CityU8 *color, CityI16 storey) FRONT;
static void House(const CityU8 *b, CityI16 dx, CityI16 ground, const Row *row) FRONT;
static void Trees(CityI16 dx, CityI16 ground, CityU16 number, CityU16 color, const Row *row) FRONT;
static CityI16 Toward(CityI16 v, CityI16 to, CityU16 ticks) FRONT;
static void Heaven(CityI16 row) FRONT;
static void Floor(const Line *near, CityI16 n, CityI16 row, CityI16 ground) FRONT;
static void Rider(const Car *c) FRONT;
static CityI16 Doubled(CityI16 v, CityU16 n) FRONT;
/* The names on the map: column, row. */
static const CityU8 place[6][2]={ {8,18},{7,27},{8,5},{24,17},{17,20},{17,14} };
#define LEVEL(c,r) ((CityI16)(BLOCK_AT(c,r)[1]&15))

void WorldStart(World *w)
{
    CityI16 c,r,i,j; CityU8 *to=tone;
    w->x=w->z=w->toX=w->toZ=16*BLOCK*256L; w->scale=zooms[0]; w->tilt=0; w->zoom=w->steep=0; w->clock=0;
    for(r=0;r<32;r++) for(c=0;c<32;c++,to++) {
        CityU16 kind=BlockLot(BLOCK_AT(c,r))->kind; *to=soil[kind]; if(kind!=WATER) continue;
        *to=255; for(j=-1;j<2;j++) for(i=-1;i<2;i++) if(BlockLot(BLOCK_AT(c+i,r+j))->kind!=WATER) *to=GLASS;      /* shallow */
    }
}
static void Place(Row *r, CityI16 dz)
{
    CityI16 far; if(dz<eye.nearest) dz=eye.nearest;
    r->k=DIV(FOCAL*32768L,(CityI16)(eye.deep+(CityI16)(MUL(dz,eye.sine)>>8))); r->up=(CityI16)(MUL(r->k,eye.sine)>>8);
    far=(CityI16)(MUL(dz,eye.cosine)>>6); r->y=(CityI16)(CITY_HEIGHT/2-(CityI16)(MUL(r->k,far)>>17)+HIGH(MUL(r->up,lift)*2));
}
static void Levels(Line *l, CityI16 dz)
{
    CityU16 i; CityI32 h=0,step; CityI16 *to=l->at; Place(&l->r,dz); step=MUL(l->r.up,RISE_OF)*2;
    for(i=0;i<LEVELS;i++,h+=step) *to++=(CityI16)(l->r.y-HIGH(h));
}
/* That at the west side of block "from" lies in x[0]. */
static void Crossings(Line *l, CityI16 from, CityI16 to)
{
    CityI16 n=(CityI16)(to-from+2),*x=l->x; CityI32 v=MUL(l->r.k,from*BLOCK-BLOCK/2-eye.x)*2,step=MUL(l->r.k,BLOCK)*2;
    do { *x++=(CityI16)(CITY_WIDTH/2+HIGH(v)); v+=step; } while(--n);
}
static void Aim(const World *w)
{
    eye.x=(CityI16)(w->x>>8); eye.z=(CityI16)(w->z>>8); eye.sine=CitySine((CityU16)w->tilt); eye.cosine=CitySine((CityU16)(w->tilt+256));
    eye.close=(CityU16)(w->scale>3800); eye.deep=DIV(FOCAL*32768L,w->scale); eye.nearest=-32000;
    if(eye.sine>8) { CityI32 d=(eye.deep-NEAREST)*256L; if(d<32000L*eye.sine) eye.nearest=(CityI16)-DIV(d,eye.sine); }
}
CityU16 WorldPoint(const World *w, CityI16 x, CityI16 z, CityI16 up, CityI16 *sx, CityI16 *sy)
{
    Row r; Aim(w); z=(CityI16)(z-eye.z); if(z<eye.nearest) return 0;
    Place(&r,z); *sx=Across(&r,(CityI16)(x-eye.x)); *sy=Above(&r,up); return 1;
}
/* Corners from the upper left one down the left side. */
static void Quad(CityI16 x0, CityI16 y0, CityI16 x1, CityI16 y1, CityI16 x2, CityI16 y2, CityI16 x3, CityI16 y3, CityU16 color)
{
    FastPoint *p=quad.p; p[0].x=x0; p[0].y=y0; p[1].x=x1; p[1].y=y1; p[2].x=x2; p[2].y=y2; p[3].x=x3; p[3].y=y3; Fill(4,color);
}
/* Level edges: a rectangle where the sides are nearly upright. */
static void Flat(CityI16 l0, CityI16 r0, CityI16 y0, CityI16 l1, CityI16 r1, CityI16 y1, CityU16 color)
{
    CityI16 a=(CityI16)(l0-l1),b=(CityI16)(r0-r1),most=(CityI16)(eye.small ? 4 : 1); if(y1<=y0) return;
    if(a>=-most && a<=most && b>=-most && b<=most) {
        l1=(CityI16)((l0+l1)>>1); r1=(CityI16)((r0+r1)>>1); Color(color); if(color<16) Rect(l1,y0,r1,y1); else Area(l1,y0,r1,y1); return; }
    Quad(l0,y0,l1,y1,r1,y1,r0,y0,color);
}
/* A box; storey: units from one row of windows to the next, 0: none. */
static void Tower(const Row *front, const Row *back, CityI16 dx, CityI16 half, CityI16 low, CityI16 high, const CityU8 *color, CityI16 storey)
{
    CityI16 l0=Across(front,(CityI16)(dx-half)),r0=Across(front,(CityI16)(dx+half)),l1=Across(back,(CityI16)(dx-half)),r1=Across(back,(CityI16)(dx+half));
    CityI16 foot=Above(front,low),top=Above(front,high),foot1,top1=Above(back,high),y,n;
    if(r0<=l0) r0=(CityI16)(l0+1);
    if(top<foot) {
        foot1=Above(back,low);
        if(l0-l1>1) Quad(l1,top1,l1,foot1,l0,foot,l0,top,color[1]); else if(r1-r0>1) Quad(r0,top,r0,foot,r1,foot1,r1,top1,color[1]);
        Color(color[0]); if(color[0]<16) Rect(l0,top,r0,foot); else Area(l0,top,r0,foot);
        if(storey) {
            n=(CityI16)(HIGH(MUL(front->up,storey)*2)); 
            if(n>2 && r0-l0>7) { Color(color[0]==GLASS2 ? GLASS : GLASS2); for(y=(CityI16)(top+(n>>1)-(n>4));y<foot-(n>>1);y=(CityI16)(y+n)) Rect((CityI16)(l0+1),y,(CityI16)(r0-1),(CityI16)(y+1+(n>5))); }
        }
    }
    Flat(l1,r1,top1,l0,r0,top,color[2]);
}
/* row: z of -28, 28, -19, 19 from the middle of the block. */
static void House(const CityU8 *b, CityI16 dx, CityI16 ground, const Row *row)
{
    const Lot *l=BlockLot(b); const CityU8 *color=coat[l->wall]; CityI16 h=(CityI16)(ground+TALL(l->h));
    if(eye.close) {                           /* its shadow, to the east */
        CityI16 low=Above(row,ground),q=(CityI16)(dx+WIDE); h=TALL(l->foot ? l->foot : l->h); if(h>48) h=48;
        h=(CityI16)(h>>1); Flat(Across(row+1,q),Across(row+1,(CityI16)(q+h)),Above(row+1,ground),Across(row,q),Across(row,(CityI16)(q+h)),low,SHADE); h=(CityI16)(ground+TALL(l->h));
    }
    if(l->kind==HOUSE) { CityU8 c[3]; c[0]=color[0]; c[1]=color[1]; c[2]=(CityU8)(BlockNumber(b)&1 ? BRICK2 : RED); Tower(row,row+1,dx,WIDE,ground,h,c,0); return; }
    if(!l->foot) { Tower(row,row+1,dx,WIDE,ground,h,color,l->kind==SHED ? 0 : TALL(14)); return; }
    { CityI16 foot=(CityI16)(ground+TALL(l->foot)); Tower(row,row+1,dx,WIDE,ground,foot,color,TALL(14)); Tower(row+2,row+3,dx,SLIM,foot,h,color,TALL(14)); }
}
/* Far ones first: rows 1, 3, 2, 0. */
static void Trees(CityI16 dx, CityI16 ground, CityU16 number, CityU16 color, const Row *row)
{
    CityU16 i,j; CityI16 x,y,s;
    for(i=0;i<4;i++) {
        const Row *q=&row[i==0 ? 1 : i==1 ? 3 : i==2 ? 2 : 0]; s=(CityI16)(HIGH(MUL(q->k,9)*2)); if(s<1) s=1;
        for(j=0;j<2;j++,number=(CityU16)(number*5+3)) {
            x=Across(q,(CityI16)(dx+(j ? 24 : -30)+(CityI16)(number&15))); y=Above(q,(CityI16)(ground+22));
            Color(SHADE); Rect((CityI16)(x-(s>>1)),y,(CityI16)(x+s+(s>>1)),(CityI16)(Above(q,ground)+(s>>1)));
            Color(color); Rect((CityI16)(x-s),(CityI16)(y-s),(CityI16)(x+s),(CityI16)(y+s)); 
        }
    }
}
/* A house of a few pixels: its front and its roof. up: scale of heights; deep: rows of the roof. */
static void Small(const CityU8 *b, CityI16 x, CityI16 half, CityI16 foot, CityI16 up, CityI16 deep)
{
    const Lot *l=BlockLot(b); const CityU8 *color=coat[l->wall]; CityI16 h=TALL(l->h),top=(CityI16)(foot-HIGH(MUL(up,h)*2)); CityU16 c;
    x=(CityI16)(x-half); half=(CityI16)(x+half+half+1);
    if(top<foot) { c=color[0]==MIX_SAGE ? GRASS : color[0]; Color(c); Rect(x,top,half,foot); }
    if(deep) { c=l->kind==HOUSE ? BlockNumber(b)&1 ? BRICK2 : RED : color[2]; Color(c); Rect(x,(CityI16)(top-deep),half,top); }
}
/* The streets of a block of water: bridges. */
static void Water(const CityU8 *b, CityI16 n, const Line *far, const Line *near)
{
    CityI16 u,v,x0=far->x[n],x1=far->x[n+1],y=far->at[b[1]&15]; CityU16 sides=CitySides(b);
    if(!eye.small) {                          /* the outer half of the streets along the shore */
        CityI16 a=near->x[n],c=near->x[n+1],y0=near->at[b[-65]&15],y1=near->at[b[-63]&15];
        if(sides&4) { u=HIGH(MUL(far->r.k,20)*2); v=HIGH(MUL(near->r.k,20)*2); Quad(x0,far->at[b[-1]&15],a,y0,(CityI16)(a+v),y0,(CityI16)(x0+u),far->at[b[-1]&15],ROAD); }
        if(sides&8) { v=(CityI16)(HIGH(MUL(near->r.k,20)*2)*(eye.cosine>>2)>>6); Quad(a,(CityI16)(y0-v),a,y0,c,y1,c,(CityI16)(y1-v),ROAD); }
    }
    if(b[0]&BLOCK_NORTH) {
        CityI16 y0=far->at[b[-1]&15]; v=(CityI16)(1+(HIGH(MUL(far->r.k,20)*2)*(eye.cosine>>2)>>6)); Quad(x0,(CityI16)(y0-v),x0,(CityI16)(y0+v),x1,(CityI16)(y+v),x1,(CityI16)(y-v),ROAD);
    }
    if(b[0]&BLOCK_EAST) {
        CityI16 x=near->x[n+1],y1=near->at[b[-63]&15]; u=(CityI16)(1+HIGH(MUL(far->r.k,20)*2)); v=(CityI16)(1+HIGH(MUL(near->r.k,20)*2)); Quad((CityI16)(x1-u),y,(CityI16)(x-v),y1,(CityI16)(x+v),y1,(CityI16)(x1+u),y,ROAD);
    }
}
/* The ground between the streets, and the shore south of it. line: z of 64, 44, -44, -64 from the middle. */
static void Soil(const CityU8 *b, const CityU8 *t, CityI16 dx, CityI16 n, const Line *line)
{
    const Line *near=line+3,*a,*d; CityU16 sides=CitySides(b); CityI16 l,q,y0,y1,y2,y3;
    if(t[-32]==GLASS) {
        y1=near->at[b[-65]&15]; y2=near->at[b[-63]&15]; y0=near->r.y; if(y1<y0 || y2<y0) Quad(near->x[n],y1,near->x[n],y0,near->x[n+1],y0,near->x[n+1],y2,STONE2);
    }
    a=line+(sides&2 ? 1 : 0); d=line+(sides&8 ? 2 : 3); l=(CityI16)(dx-(sides&4 ? LOT : BLOCK/2+3)); q=(CityI16)(dx+(sides&1 ? LOT : BLOCK/2+3));       /* no gaps */
    y0=a->at[b[-1]&15]; y3=a->at[b[1]&15]; y1=d->at[b[-65]&15]; y2=d->at[b[-63]&15]; if(!(sides&2)) { y0--; y3--; }
    if(eye.small) { y0=(CityI16)((y0+y3)>>1); y1=(CityI16)((y1+y2+1)>>1); } else if(y0!=y3 || y1!=y2) { Quad(Across(&a->r,l),y0,Across(&d->r,l),y1,Across(&d->r,q),y2,Across(&a->r,q),y3,*t); return; }
    Flat(Across(&a->r,l),Across(&a->r,q),y0,Across(&d->r,l),Across(&d->r,q),y1,*t);
}
/* What the flight between street and map needs: the sky, the ground close to the camera, the car. */
static void Heaven(CityI16 row)
{
    HORIZON=row; SkyStripes((CityU16)((LEVEL_HORIZON-row)>>3)); Color(MIX_SEA); Area(0,row,CITY_WIDTH,CITY_HEIGHT);
}
/* NEAREST lies above the lower edge of the picture: what is straight goes on, away from its point on the horizon. */
static void Floor(const Line *near, CityI16 n, CityI16 row, CityI16 ground)
{
    CityI16 y=near->at[ground],c,x0,x1,half=(CityI16)(HIGH(MUL(near->r.k,BLOCK/2-LOT)*2)); const CityU8 *t=lastTone,*b=lastBlock; if(y>=CITY_HEIGHT || y<=row+4) return;
#define ON(x) ((CityI16)(CITY_WIDTH/2+DIV(MUL((x)-CITY_WIDTH/2,CITY_HEIGHT-row),(CityI16)(y-row))))
    Color(MIX_SEA); Area(0,y,CITY_WIDTH,CITY_HEIGHT);
    for(c=0;c<n;c++,t++) if(*t!=255) { x0=near->x[c]; x1=near->x[c+1]; Quad(x0,y,ON(x0),CITY_HEIGHT,ON(x1),CITY_HEIGHT,x1,y,*t); }
    for(c=0,b-=2;c<=n;c++,b+=2) if(b[0]&BLOCK_EAST) { x0=(CityI16)(near->x[c]-half); x1=(CityI16)(near->x[c]+half); Quad(x0,y,ON(x0),CITY_HEIGHT,ON(x1),CITY_HEIGHT,x1,y,ROAD); }
}
static const Car *rider;          /* during the flight: who is seen in the street */
static void Rider(const Car *c)
{
    Row r; CityI16 dz=(CityI16)((CityI16)(c->z>>8)-eye.z),x,y,half,high; CityU16 color=lacquer[c->paint&7]; if(dz<eye.nearest) return;
    Place(&r,dz); x=Across(&r,(CityI16)((CityI16)(c->x>>8)-eye.x)); y=Above(&r,(CityI16)((CityHeight(c->x,c->z)*(RISE_OF/3))>>3));
    half=(CityI16)(HIGH(MUL(r.k,c->foot ? 2 : 5)*2)); high=(CityI16)(HIGH(MUL(r.up,c->foot ? 10 : 8)*2)); if(half<1) half=1;
    if(high<2) high=2;
    Color(DARK); Rect((CityI16)(x-half-1),(CityI16)(y-1),(CityI16)(x+half+1),(CityI16)(y+1)); Color(color); Rect((CityI16)(x-half),(CityI16)(y-high),(CityI16)(x+half),y);
    if(high>4 && !c->foot) { Color(DARK); Rect((CityI16)(x-half+1),(CityI16)(y-high+1),(CityI16)(x+half-1),(CityI16)(y-high+1+(high>>2))); }
}
void WorldDraw(const World *w, const CityU8 *palette)
{
    static Line line[4]; static Row house[4]; CityI16 r,c,from,to,half,z,i,n,dx; const CityU8 *b,*b0; const CityU8 *t,*t0; Line *far=&line[0],*near=&line[3];
    CityI16 sky=0,count=0,ground=-1; StreetBegin(palette); Aim(w); if(eye.sine>8) sky=(CityI16)(CITY_HEIGHT/2-DIV(MUL(FOCAL,eye.cosine),eye.sine));
    if(rider && sky>0) Heaven(sky); else { Color(MIX_SEA); Area(0,0,CITY_WIDTH,CITY_HEIGHT); }
    for(r=31;r>0;r--) {
        z=(CityI16)(r*BLOCK-eye.z); if(z+BLOCK/2<=eye.nearest) break;
        Place(&near->r,(CityI16)(z-BLOCK/2)); if(near->r.y<=0) continue;
        Levels(far,(CityI16)(z+BLOCK/2)); if(Above(&far->r,MOST)>=CITY_HEIGHT) break;
        half=DIV(CITY_WIDTH/2*32768L,far->r.k); from=(CityI16)((eye.x-half+BLOCK/2)>>7); to=(CityI16)((eye.x+half+BLOCK/2)>>7);
        if(from<1) from=1;
        if(to>31) to=31;
        if(from>to) continue;
        t0=tone+(r<<5)+from; b0=BLOCK_AT(from,r); n=(CityI16)(to-from+1);
        for(i=0,t=t0;i<n && *t==255;i++) t++;
        if(i==n) {                            /* nothing but the sea, and perhaps a bridge */
            for(i=0,b=b0;i<n && !(b[0]&(BLOCK_NORTH|BLOCK_EAST));i++) b+=2;
            if(i==n) continue;
        }
        count=n; lastTone=t0; lastBlock=b0; ground=LEVEL(eye.x>>7,(eye.z>>7)); Levels(near,(CityI16)(z-BLOCK/2)); Crossings(far,from,to); Crossings(near,from,to); Levels(&line[1],(CityI16)(z+LOT)); Levels(&line[2],(CityI16)(z-LOT));
        half=(CityI16)(HIGH(MUL(near->r.k,WIDE)*2)); eye.small=(CityU16)(half<4);
        /* Shallow water, then the streets: all of the land in the colour of the road. */
        for(c=0;c<n;) {
            CityI16 y0,y1; i=c; t=t0+c; if(*t==255) { c++; continue; }
            if(*t==GLASS) { do { i++; t++; } while(i<n && *t==GLASS); Flat(far->x[c],far->x[i],far->r.y,near->x[c],near->x[i],near->r.y,GLASS); c=i; continue; }
            b=b0+2*c; y0=far->at[b[-1]&15]; y1=near->at[b[-65]&15];
            while(i<n && *t!=255 && *t!=GLASS && far->at[b[1]&15]==y0 && near->at[b[-63]&15]==y1) { i++; t++; b+=2; }
            if(i>c) Flat(far->x[c],far->x[i],y0,near->x[c],near->x[i],y1,ROAD);
            else { i++; Quad(far->x[c],y0,near->x[c],y1,near->x[i],near->at[b[-63]&15],far->x[i],far->at[b[1]&15],ROAD); }
            c=i;
        }
        for(c=0,t=t0,b=b0,dx=(CityI16)(from*BLOCK-eye.x);c<n;c++,t++,b+=2,dx=(CityI16)(dx+BLOCK)) if(*t!=255 && *t!=GLASS) Soil(b,t,dx,c,line);
        for(c=0,t=t0,b=b0;c<n;c++,t++,b+=2) if((*t==255 || *t==GLASS) && CitySides(b)) Water(b,c,far,near);
        if(w->scale>5500 && !eye.small) for(c=1,b=b0;c<=n;c++,b+=2) if(b[0]&BLOCK_EAST) {          /* white lines */
            CityI16 y0=far->at[b[1]&15],y1=near->at[b[-63]&15],m=(CityI16)((y0+y1)>>1),q=(CityI16)((y1-y0)>>3),x=(CityI16)((far->x[c]+near->x[c])>>1),e=(CityI16)((near->x[c]-far->x[c])>>2);
            if(q<1) q=1;
            Color(LIGHT); Rect((CityI16)(x-e),(CityI16)(m-2*q),(CityI16)(x-e+1),(CityI16)(m-q)); Rect(x,m,(CityI16)(x+1),(CityI16)(m+q));
        }
        if(w->tilt<12 && w->scale<2000) continue;
        BEAT; Place(&house[0],(CityI16)(z-WIDE)); Place(&house[1],(CityI16)(z+WIDE));
        if(eye.small) {
            CityI16 deep=(CityI16)(house[0].y-house[1].y),level; CityI32 v=MUL(house[0].k,from*BLOCK-eye.x)*2,step=MUL(house[0].k,BLOCK)*2;
            for(c=0,b=b0;c<n;c++,b+=2,v+=step) {
                if(BlockLot(b)->kind>=PARK) continue;
                level=(CityI16)((b[1]&15)+(b[-1]&15)+(b[-63]&15)+(b[-65]&15)); level=(CityI16)((level*RISE_OF)>>2);
                Small(b,(CityI16)(CITY_WIDTH/2+HIGH(v)),half ? half : 1,Above(&house[0],level),house[0].up,deep);
            }
            continue;
        }
        Place(&house[2],(CityI16)(z-SLIM)); Place(&house[3],(CityI16)(z+SLIM));
        /* From both sides to the middle: nobody stands before what is drawn later. */
        i=(CityI16)(((eye.x+BLOCK/2)>>7)-from); if(i<0) i=0;
        if(i>=n) i=(CityI16)(n-1);
        for(c=0;c<n;c++) {
            CityU16 kind; CityI16 k=(CityI16)(c<i ? c : n-1-(c-i)),level; b=b0+2*k; kind=BlockLot(b)->kind; if(kind>=PARK && (kind>GREEN || !eye.close)) continue;
            level=(CityI16)((b[1]&15)+(b[-1]&15)+(b[-63]&15)+(b[-65]&15)); level=(CityI16)((level*RISE_OF)>>2); dx=(CityI16)((from+k)*BLOCK-eye.x);
            if(kind<PARK) House(b,dx,level,house); else Trees(dx,level,(CityU16)(BlockNumber(b)+k*7),(CityU16)(kind==PARK ? GRASS : LEAF),house);
        }
    }
    if(rider) { if(ground>=0) Floor(near,count,sky,ground); Rider(rider); }
    mqFree=trap.room; if(trap.failed) mqFailed=1;
}
static CityI16 Toward(CityI16 v, CityI16 to, CityU16 ticks)
{
    CityI16 d=(CityI16)(to-v),s; if(!d) return v;
    s=(CityI16)(MUL(d,ticks>12 ? 12 : ticks)/20); if(!s) s=(CityI16)(d<0 ? -1 : 1);
    return (CityI16)(v+s);
}
void WorldMove(World *w, CityU16 keys, CityI16 lean, CityU16 ticks)
{
    CityI32 s; CityU16 i;
    w->clock=(CityU16)(w->clock+ticks); if(ticks>25) ticks=25;
    s=(CityI32)DIV(32768L*64,w->scale)*(CityI16)(ticks*4);          /* a pixel a tick */
    if(keys&KEY_LEFT) w->toX=w->x-=s;
    if(keys&KEY_RIGHT) w->toX=w->x+=s;
    if(keys&KEY_GAS) w->toZ=w->z+=s;
    if(keys&KEY_BRAKE) w->toZ=w->z-=s;
    if(lean) { w->tilt=(CityI16)(w->tilt+lean*(CityI16)ticks); if(w->tilt<0) w->tilt=0; if(w->tilt>WORLD_TILT) w->tilt=WORLD_TILT; w->steep=(CityU8)(lean>0); }
    else { CityI16 to=w->steep ? WORLD_TILT : 0; w->tilt=Toward(w->tilt,to,ticks); }
    w->scale=Toward(w->scale,zooms[w->zoom],ticks);
    for(i=0;i<2;i++) {
        CityI32 *v=i ? &w->z : &w->x,*to=i ? &w->toZ : &w->toX; 
        if(*to<3*BLOCK*256L) *to=3*BLOCK*256L;
        if(*to>28*BLOCK*256L) *to=28*BLOCK*256L;
        if(*v<3*BLOCK*256L) *v=3*BLOCK*256L;
        if(*v>28*BLOCK*256L) *v=28*BLOCK*256L;
        s=(*to-*v)>>4; if(s<256 && s>-256) *v=*to; else *v+=s*(CityI16)(ticks>12 ? 12 : ticks)>>1;
    }
}
void WorldDrag(World *w, CityI16 dx, CityI16 dy)
{
    CityI16 a=DIV(32768L*64,w->scale),b=(CityI16)(DIV(MUL(a,256),CitySine((CityU16)(w->tilt+256))));
    w->toX=w->x-=MUL(dx,a)*4; w->toZ=w->z+=MUL(dy,b)*4;
}
void WorldPress(World *w, CityU16 what, const Car *c)
{
    if(what==WORLD_LEAN) w->steep=(CityU8)!w->steep;
    else if(what==WORLD_MORE && w->zoom+1<WORLD_ZOOMS) { if(!w->zoom++) { w->toX=c->x; w->toZ=c->z; } }       /* to the player */
    else if(what==WORLD_LESS && w->zoom) { if(!--w->zoom) w->toX=w->toZ=16*BLOCK*256L; }
}
CityU16 WorldHit(CityI16 x, CityI16 y)
{
    if(y<134) return WORLD_NONE;
    return (CityU16)(x<26 ? WORLD_BACK : x<92 ? WORLD_NONE : x<114 ? WORLD_LESS : x<135 ? WORLD_MORE : WORLD_LEAN);
}
void WorldPaint(CityU8 *page, const World *w, const Car *c, CityU16 pressed)
{
    CityU16 i,j,n=0; CityI16 x,z,sx,sy,at[6][2];
    if(!titleMenu) return;
    for(i=0;i<6;i++) {                        /* a name that would lie on another one is left out */
        if(!WorldPoint(w,(CityI16)(place[i][0]*BLOCK),(CityI16)(place[i][1]*BLOCK),i ? 90 : 240,&sx,&sy)) continue;
        for(j=0;j<n;j++) { x=(CityI16)(sx-at[j][0]); z=(CityI16)(sy-at[j][1]); if(x<44 && x>-44 && z<10 && z>-10) break; }
        if(j<n) continue;
        at[n][0]=sx; at[n++][1]=sy; StickerAt(page,(CityU16)(MENU_PLACE+i),sx,sy);
    }
    x=(CityI16)(c->x>>8); z=(CityI16)(c->z>>8);
    if((w->clock&63)<44 && WorldPoint(w,x,z,(CityI16)((CityHeight(c->x,c->z)*(RISE_OF/3))>>3),&sx,&sy)) StickerAt(page,(CityU16)(MENU_POINTER+(((c->heading>>8)+64)>>7&7)),sx,sy);
    Sticker(page,MENU_BACK,0,pressed==WORLD_BACK); Sticker(page,MENU_LESS,0,pressed==WORLD_LESS); Sticker(page,MENU_MORE,0,pressed==WORLD_MORE);
    Sticker(page,(CityU16)(MENU_LEAN+(w->steep!=0)),0,pressed==WORLD_LEAN);
}

/* ---- the flight ---- From behind the player into the air and to the map, or back. The town of the street is seen from an eye at
 * 17 units, that of the map from anywhere but never turned. So the camera first goes round the player till it looks north and
 * back, and where both show the same street in the same size the map takes over. */
#define TURNING 60                /* ticks in the street */
#define LEAST 208                 /* units from the player where the map begins */
#define BEHIND ((CityI16)(LEAST*125L/FOCAL*16))        /* as large in the street, 1/16 units */
#define FLAT 240                  /* the tilt there */
static CityI16 Doubled(CityI16 v, CityU16 n)            /* v * 2 to the power of n/256 */
{
    CityU16 f=(CityU16)(n&255); CityI32 r=(CityI32)v*256+MUL(v,(CityI16)((f*(CityU16)(168+((f*88U)>>8)))>>8)); for(n>>=8;n;n--) r+=r; return (CityI16)(r>>8);
}
void FlightDraw(Car *c, const World *map, CityU16 t, const CityU8 *palette)
{
    static World w; CityI16 deep,s,a,b; CityU16 n=0; CityI32 v;
    if(t<TURNING) {
        CityI32 view=c->view,d=-view&0x3FFFFL; CityI16 back=c->back; if(d>=0x20000L) d-=0x40000L;
        s=(CityI16)(t*256U/TURNING); a=(CityI16)(MUL(s,s)>>8); b=(CityI16)(MUL(a,(CityI16)(768-2*s))>>8);      /* back: ever faster; round: at rest at both ends */
        c->view=(view+(d>>8)*b)&0x3FFFFL; c->back=(CityI16)(back+(MUL(BEHIND-back,a)>>8)); StreetDraw(c,1,palette); c->view=view; c->back=back; return;
    }
    t=(CityU16)(t-TURNING); if(t>FLIGHT-TURNING) t=FLIGHT-TURNING;
    s=(CityI16)(t*256L/(FLIGHT-TURNING)); s=(CityI16)(MUL(s,(CityI16)(512-s))>>8);       /* ever slower */
    if(s>=256) { WorldDraw(map,palette); return; }
    deep=DIV(FOCAL*32768L,map->scale); v=DIV(deep*128L,LEAST)*2L; while(v>=512) { v>>=1; n+=256; }          /* how often twice as far */
    v-=256; n=(CityU16)(n+((v*(CityI16)(344-((v*88)>>8)))>>8));
    deep=Doubled(LEAST,(CityU16)(((CityU32)n*(CityU16)s)>>8)); w.scale=DIV(FOCAL*32768L,deep); w.tilt=(CityI16)(FLAT+(MUL(map->tilt-FLAT,s)>>8));
    a=(CityI16)(MUL(s,s)>>8); w.x=c->x+((map->x-c->x)>>8)*a; w.z=c->z+((map->z-c->z)>>8)*a;
    lift=(CityI16)(MUL((CityI16)((CityHeight(c->x,c->z)*(RISE_OF/3))>>3),(CityI16)(256-s))>>8); rider=c; WorldDraw(&w,palette); rider=0; lift=0;
}
void WorldOver(World *w, const Car *c)
{
    w->x=w->toX=c->x; w->z=w->toZ=c->z; w->zoom=w->steep=1; w->tilt=WORLD_TILT; w->scale=zooms[1]; WorldMove(w,0,0,0);
}
