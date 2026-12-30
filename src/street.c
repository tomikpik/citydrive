#ifndef CITY_PALM
#include <assert.h>
#endif
#include "street.h"
#include "car.h"
#include "mq.h"
#include "trap.h"
#include "art.h"
#include "cell.h"
#include "props.h"

/* Sky brick2 road pave, grass light brick glass2, stone leaf glass red, dark haze stone2 shade. */
static const StreetRgb rgb[STREET_MOODS][STREET_COLORS]={
  { {126,112,196},{146,76,94},{92,80,92},{206,164,146},{132,132,66},{255,238,204},{240,132,124},{46,92,122},      /* the golden hour */
    {244,204,156},{54,82,54},{98,176,184},{226,48,72},{36,28,54},{255,186,138},{158,120,122},{62,50,72} },
  { {44,36,96},{84,44,92},{54,50,76},{106,88,122},{52,74,74},{255,222,160},{150,72,122},{34,56,104},      /* neon after dark */
    {142,108,146},{26,50,56},{54,132,164},{255,60,120},{18,16,38},{196,86,140},{84,68,112},{32,28,54} } };
CityU16 streetMood;

CityI16 streetSn,streetCs,streetUp=EYE*8,streetHorizon=LEVEL_HORIZON; CityI32 streetRow24; static CityU16 moving,bob;
/* Two colours in a fine pattern look like a new one. Without soft shades: the third. */
static const CityU8 mix[COLORS-16][3]={ {BRICK,BRICK2,BRICK2},{STONE,STONE2,STONE2},{GLASS,GLASS2,GLASS2},{GLASS,HAZE,GLASS},{GRASS,HAZE,GRASS},{SKY,HAZE,SKY},
    {BRICK,STONE,BRICK},{STONE,HAZE,STONE},{BRICK2,GLASS,BRICK2},{STONE2,GLASS,STONE2},
    {LIGHT,STONE,STONE},{PAVE,STONE2,PAVE},{BRICK,STONE2,BRICK},{BRICK2,SHADE,BRICK2},{GLASS,LIGHT,GLASS},{GLASS,STONE,GLASS},{GLASS,STONE2,GLASS2},{GLASS2,DARK,GLASS2},
    {RED,BRICK,RED},{GRASS,LEAF,LEAF},{LEAF,DARK,DARK},{HAZE,PAVE,HAZE},
    {STONE,LIGHT,STONE},{GLASS,GLASS2,GLASS2},{GLASS,HAZE,GLASS},{SKY,LIGHT,SKY},{HAZE,LIGHT,HAZE},{STONE,PAVE,STONE},{GLASS,SKY,GLASS} };
/* Walls: in the sun, beside it, away from it; the same far away in the haze. */
static const CityU8 wall[WALLS][5]={ {BRICK,MIX_BRICK,BRICK2,MIX_BRICKAIR,MIX_BRICKDIM},{STONE,MIX_STONE,STONE2,MIX_STONEAIR,MIX_STONEDIM},{GLASS,MIX_GLASS,GLASS2,MIX_AIR,GLASS},
    {MIX_CREAM,STONE,MIX_STONE,MIX_STONEAIR,MIX_STONEDIM},{PAVE,MIX_PAVE,STONE2,MIX_SILVER,MIX_STONEDIM},{MIX_ROSE,MIX_BRICK,MIX_WINE,MIX_BRICKAIR,MIX_BRICKDIM},
    {MIX_SAGE,MIX_MOSS,MIX_FERN,MIX_AIR,MIX_STONEDIM},{GLASS2,MIX_NAVY,DARK,GLASS,GLASS2},
    {MIX_POOL,SKY,GLASS,MIX_AIR,GLASS} };
CityU16 streetLeft; static StreetPhase probe; void (*streetBeat)(void);
#define leave streetLeft
#define Stamp(phase) do { if(probe) probe(phase); } while(0)
Turned turnLot; static Turned turnWide,turnSlim,turnCottage;
/* The sun stands at -x, a little toward -z. */
static CityU16 hazy;              /* the house being drawn is far away */
static CityI16 tall; static CityU16 deep;     /* its panes lie deeper than the wall: 1 on the sides in the sun, 2 on all */
static CityU16 plaster,glassy;    /* near enough for grains on its walls; a tower of glass */
/* Sides: 0 toward -z, 1 +z, 2 -x, 3 +x. */
static CityU16 Shade(CityU16 kind, CityU16 side)
{
    static const CityU8 light[4]={0,1,0,2};
    return wall[kind][hazy ? 3+(side&1) : light[side]];
}
/* ---- what nearer walls cover ----
 * For every 8-pixel column one interval of rows. */
struct Rows streetCov[COLS];
#ifndef CITY_PALM
void Cover(const Edge *a, const Edge *b)   /* a wall, a on the left */
{
    CityI16 w=(CityI16)(b->lo.x-a->lo.x),i,last,x,top,base,st,sb,t0,b0,t1,b1; struct Rows *c;
    i=(CityI16)(a->lo.x<0 ? 0 : (a->lo.x+8)>>3); last=(CityI16)(b->lo.x>CITY_WIDTH ? COLS : (b->lo.x-1)>>3);
    if(i>=last || w<8) return;
    st=(CityI16)(b->hi.y-a->hi.y); sb=(CityI16)(b->lo.y-a->lo.y); x=(CityI16)(w>250 ? 32000 : w<<7);
    if(st>=x || st<=-x || sb>=x || sb<=-x) return;            /* nearly edge-on */
    st=DIV(MUL(st,256),w); sb=DIV(MUL(sb,256),w);
    x=(CityI16)((i<<3)-a->lo.x);
    t0=(CityI16)(a->hi.y+(MUL(st,x)>>8)); b0=(CityI16)(a->lo.y+(MUL(sb,x)>>8));
    for(c=&cov[i];i<last;i++,c++,t0=t1,b0=b1) {
        x=(CityI16)(x+8); t1=(CityI16)(a->hi.y+(MUL(st,x)>>8)); b1=(CityI16)(a->lo.y+(MUL(sb,x)>>8));
        top=(CityI16)((t0>t1 ? t0 : t1)+2); base=(CityI16)((b0<b1 ? b0 : b1)-1);
        if(top>=base) continue;
        if(top<=c->base && base>=c->top) { if(top<c->top) c->top=top; if(base>c->base) c->base=base; }
        else if(base-top>c->base-c->top) { c->top=top; c->base=base; }
    }
}
CityU16 Hidden(CityI16 x0, CityI16 x1, CityI16 top, CityI16 base)
{
    CityI16 i=(CityI16)(x0<0 ? 0 : x0),last=(CityI16)(x1>CITY_WIDTH ? CITY_WIDTH : x1); const struct Rows *c;
    if(top<0) top=0;
    if(base>CITY_HEIGHT) base=CITY_HEIGHT;
    if(i>=last || top>=base) return 1;        /* outside the screen */
    i=(CityI16)(i>>3); c=&cov[i]; i=(CityI16)(((last-1)>>3)-i);
    do { if(c->top>top || c->base<base) return 0; c++; } while(--i>=0);
    return 1;
}
#endif

/* ---- windows ---- */
typedef struct {
    CityU16 eighth;               /* EIGHTH(half the wall, cols) */
    CityU8 cols,floors;
    CityU8 from,wide;             /* of a column, in eighths */
    CityU8 sill,high,storey;      /* first sill above the foot, height, distance */
    CityU8 color,color2;          /* on both kinds of walls */
} Grid;
#define EIGHTH(w,cols) ((w)*64/(cols))
/* The offsets are used by the assembly. */
typedef struct {
    CityI32 x,z;                  /*  0 left side of the next column */
    CityI16 wx,wz,gapx,gapz;      /*  8 along a window, along the wall between two */
    CityI16 up,high,storey;       /* 16 in eighths of a unit */
    CityU16 floors,cols;          /* 22 */
    CityU16 slices,bar; CityI16 foot;                    /* 26 */
    CityI16 x0,x1,k0,k1;          /* 32 of a window, for StreetBar */
    CityI16 of[5];                /* 40 of its slices */
} Panes;
extern Panes streetPane; Panes streetPane;
#ifndef CITY_PALM
/* One rectangle per storey. */
static void Column(CityI16 x0, CityI16 x1, CityI16 k)
{
    CityI32 y=((CityI32)HORIZON<<16)+MUL(pane.up,k)*2,h=MUL(pane.high,k)*2,step=MUL(pane.storey,k)*2;
    CityI16 top,bottom; CityU16 f=pane.floors;
    if(x0<0) x0=0;
    if(x1>CITY_WIDTH) x1=CITY_WIDTH;
    if(x1<=x0) return;
    x1=(CityI16)((CityU16)(x1-x0)<<8); x0=(CityI16)((CityU16)x0<<8);
    do {
        top=HIGH(y); bottom=HIGH(y+h); y+=step;
        if(bottom<0) continue;
        if(top>=CITY_HEIGHT) return;
        if(top<0) top=0;
        if(bottom>CITY_HEIGHT) bottom=CITY_HEIGHT;
        bottom=(CityI16)(bottom-top); if(!bottom) bottom=1;
        if(trap.room<2) Room();
        trap.room=(CityU16)(trap.room-2);
        MQ_W(GE01,(CityU16)x1); MQ_W(GE01+2,(CityU16)bottom<<8);
        MQ_W(GE02,(CityU16)x0); MQ_W(GE02+2,(CityU16)top<<8);
    } while(--f);
}
#endif
/* A wall that faces the camera. a, b: its visible part; from: its real left end.
 * side: 0 toward -z, 1 +z, 2 -x, 3 +x. */

/* bar: colour of the wall, or NOBAR. An upright bar over the whole wall cannot be
 * seen on the wall itself, but it divides all windows of a column: one rectangle. */
#define NOBAR 99
static void Bar(CityI16 x0, CityI16 x1, CityI16 k0, CityI16 k1, CityI16 foot)
{
    CityI16 w=(CityI16)(x1-x0),k,x;
    if(w<7) return;
    k=(CityI16)(((CityU16)k0+(CityU16)k1)>>1); x=(CityI16)(x0+(w>>1)); w=(CityI16)(1+(w>>4));
    Area(x,ROW(k,pane.up),(CityI16)(x+w),(CityI16)(ROW(k,UP(foot))-1));
}
#ifdef CITY_PALM
void StreetWindows(const Face *w, CityI16 foot, const Grid *g, CityU16 bar);
#define Windows StreetWindows
void StreetBar(void)              /* for the assembly */
{
    CityU16 same=lastColor; Color(pane.bar); Bar(pane.x0,pane.x1,pane.k0,pane.k1,pane.foot); Color(same);
}
#else
static void Windows(const Face *w, CityI16 foot, const Grid *g, CityU16 bar)
{
    CityI32 x,z; CityI16 px,pz,wx,wz,gapx,gapz,k0,k1,x0,x1; CityU16 c,slices,f;
    if(w->b.lo.x-w->a.lo.x<5) return;
    if(w->b.lo.x-w->a.lo.x<g->cols*13) bar=NOBAR;         /* too small */
    px=(CityI16)(MUL(cs,g->eighth)>>8); pz=(CityI16)(MUL(sn,g->eighth)>>8);     /* an eighth of a column */
    if(w->side&2) { k0=px; px=pz; pz=(CityI16)-k0; }
    if(w->side&1) { px=(CityI16)-px; pz=(CityI16)-pz; }
    wx=(CityI16)(px*(CityI16)g->wide); wz=(CityI16)(pz*(CityI16)g->wide);
    gapx=(CityI16)(px*8-wx); gapz=(CityI16)(pz*8-wz);
    x=w->from.x+(CityI16)(px*(CityI16)g->from); z=w->from.z+(CityI16)(pz*(CityI16)g->from);
    pane.high=(CityI16)(g->high*8); pane.storey=(CityI16)(g->storey*8); pane.floors=g->floors;
    pane.up=(CityI16)(UP(foot+g->sill+g->high)-(CityI16)(g->floors-1)*pane.storey);       /* top of the highest */
    /* On a slanting wall a window is cut into upright slices, one for each pixel of
     * slope at the top of the wall; on a steep one it is a real quadrangle. */
    k0=w->a.k; k1=w->b.k; k0=(CityI16)(k0>k1 ? k0-k1 : k1-k0);
    slices=(CityU16)HIGH(MUL(k0,pane.up<-136 ? -pane.up : 136)*2);
    slices=slices<3 ? 1 : (CityU16)(1+slices*g->wide/(CityU16)(g->cols<<3));
    Color(w->side&1 ? g->color2 : g->color);
    for(c=g->cols;c;c--) {
        CityI32 xl=x,zl=z; x+=wx; z+=wz;
        if(zl<NEARZ || z<NEARZ) { x+=gapx; z+=gapz; continue; }
        k0=SCALE(zl); x0=(CityI16)(CITY_WIDTH/2+HIGH(MUL(xl>>5,k0)*2));
        k1=SCALE(z); x1=(CityI16)(CITY_WIDTH/2+HIGH(MUL(x>>5,k1)*2)); x+=gapx; z+=gapz;
        if(x1<=0 || x0>=CITY_WIDTH) continue;
        if(x1<=x0) x1=(CityI16)(x0+1);
        if(slices==1) Column(x0,x1,(CityI16)(((CityU16)k0+(CityU16)k1)>>1));
        else if(slices>4) {
            CityI16 up=pane.up;
            for(f=pane.floors;f;f--,up=(CityI16)(up+pane.storey)) {
                quad.p[0].y=ROW(k0,up+pane.high); quad.p[1].y=ROW(k1,up+pane.high);
                if(quad.p[0].y<=0 && quad.p[1].y<=0) continue;
                quad.p[2].y=ROW(k1,up); quad.p[3].y=ROW(k0,up);
                quad.p[0].x=quad.p[3].x=x0; quad.p[1].x=quad.p[2].x=x1;
                quad.n=4; TrapPoly(&trap,&quad);
            }
        } else {
            CityI16 dx=(CityI16)(((CityI32)(x1-x0)<<6)/(CityI16)slices),dk=(CityI16)((k1-k0)/(CityI16)slices),n=(CityI16)slices,l=x0,r; CityI32 at=0;
            for(k0=(CityI16)(k0+(dk>>1));n;n--,l=r,k0=(CityI16)(k0+dk)) {
                at+=dx; r=n==1 ? x1 : (CityI16)(x0+(CityI16)(at>>6)); if(r>l) Column(l,r,k0);
            }
        }
        if(bar!=NOBAR && x1-x0>6) { CityU16 same=lastColor; Color(bar); Bar(x0,x1,SCALE(zl),k1,foot); Color(same); }
    }
}
#endif

/* Single things in a window: curtains, blinds, reflections, frames. Aim once a wall. */
static struct { const Face *w; CityI16 px,pz,storey,sill; CityU16 on; } aim;
static void Aim(const Face *w, CityI16 foot, const Grid *g)
{
    CityI16 k;
    aim.on=(CityU16)(w->b.lo.x-w->a.lo.x>=g->cols*8); if(!aim.on) return;
    aim.w=w; aim.px=(CityI16)(MUL(cs,g->eighth)>>8); aim.pz=(CityI16)(MUL(sn,g->eighth)>>8);
    if(w->side&2) { k=aim.px; aim.px=aim.pz; aim.pz=(CityI16)-k; }
    if(w->side&1) { aim.px=(CityI16)-aim.px; aim.pz=(CityI16)-aim.pz; }
    aim.storey=(CityI16)(g->storey*8); aim.sill=UP(foot+g->sill);
}
/* l, r: 1/32 of a column; low, high: eighths of a unit above the sill. */
static void Pane(CityU16 col, CityU16 floor, CityI16 l, CityI16 r, CityI16 low, CityI16 high, CityU16 color)
{
    CityI32 xl,zl,xr,zr; CityI16 k0,k1,x0,x1,d,at=(CityI16)(col<<5);
    if(!aim.on) return;
    zl=aim.w->from.z+(MUL(aim.pz,at+l)>>2); zr=aim.w->from.z+(MUL(aim.pz,at+r)>>2); if(zl<NEARZ || zr<NEARZ) return;
    xl=aim.w->from.x+(MUL(aim.px,at+l)>>2); xr=aim.w->from.x+(MUL(aim.px,at+r)>>2);
    k0=SCALE(zl); x0=(CityI16)(CITY_WIDTH/2+HIGH(MUL(xl>>5,k0)*2)); if(x0>=CITY_WIDTH) return;
    k1=SCALE(zr); x1=(CityI16)(CITY_WIDTH/2+HIGH(MUL(xr>>5,k1)*2)); if(x1<=0 || x1<=x0) return;
    d=(CityI16)(aim.sill-floor*aim.storey); low=(CityI16)(d-low); high=(CityI16)(d-high);
    d=(CityI16)(k0>k1 ? k0-k1 : k1-k0);
    if(HIGH(MUL(d,high<-136 ? -high : 136)*2)<1) {
        k0=(CityI16)(((CityU16)k0+(CityU16)k1)>>1); Color(color); Area(x0,ROW(k0,high),x1,ROW(k0,low)); return;
    }
    quad.p[0].x=quad.p[3].x=x0; quad.p[1].x=quad.p[2].x=x1;
    quad.p[0].y=ROW(k0,low); quad.p[1].y=ROW(k1,low); if(quad.p[0].y<=0 && quad.p[1].y<=0) return;
    quad.p[2].y=ROW(k1,high); quad.p[3].y=ROW(k0,high); Fill(4,color);
}
/* Some windows of a wall are lived in: number says which. */
static void Lived(const Face *w, CityI16 foot, const Grid *g, CityU16 number, CityU16 count)
{
    CityU16 c,f; CityI16 h=(CityI16)(g->high*8);
    Aim(w,foot,g);
    for(number=(CityU16)((number+w->side*11)*40503U);count;count--,number=(CityU16)(number*25173U+13849U)) {
        c=(CityU16)(((number>>8)&255)*g->cols>>8); if(g->floors<2) return;
        f=(CityU16)(1+(((number>>4)&255)*(g->floors-1)>>8));
        switch((number>>13)&3) {
        case 0: Pane(c,f,9,12,2,h,LIGHT); Pane(c,f,20,23,2,h,LIGHT); break;                    /* curtains */
        case 1: Pane(c,f,8,24,(CityI16)(h>>1),h,w->side&1 ? STONE2 : STONE); break;           /* a blind */
        case 2: Pane(c,f,9,15,(CityI16)(h>>2),(CityI16)(h-6),mood==STREET_NIGHT ? LIGHT : w->side&1 ? GLASS2 : HAZE); break; /* the sky in the glass, or a lamp */
        default: Pane(c,f,17,23,mood==STREET_NIGHT ? 0 : 8,(CityI16)(h-6),mood==STREET_NIGHT ? LIGHT : GLASS); break;
        }
    }
}

/* ---- blocks ---- */
/* Not here, see inverse.c. */
extern CityU32 streetRoom[STREET_ROOM];
typedef char CellsFit[sizeof(Cell)*CELLS<=STREET_ROOM*4UL ? 1 : -1];
#define cell ((Cell *)streetRoom)
Cell *streetLine[CELLS];          /* the nearest first */
#define line streetLine

/* Leaves out walls that nearer ones cover. */
static CityU8 Seen(Face *f, CityU8 count)
{
    CityU8 i,n=0;
    for(i=0;i<count;i++) {
        CityI16 top=f[i].a.hi.y<f[i].b.hi.y ? f[i].a.hi.y : f[i].b.hi.y,base=f[i].a.lo.y>f[i].b.lo.y ? f[i].a.lo.y : f[i].b.lo.y;
        if(Hidden(f[i].a.lo.x,f[i].b.lo.x,(CityI16)(top-1),(CityI16)(base+1))) continue;
        if(n!=i) f[n]=f[i];
        n++;
    }
    return n;
}
/* The walls of a box that face the camera and are seen. */
static CityU8 CutFaces(Face *f, const Edge *c, const Cell *q, CityI16 w, CityI16 foot, CityI16 top, CityU16 cull)
{
    CityU16 n,side; CityU8 count=0; const Edge *a,*b; Face *first=f;
    w=(CityI16)(w*16);
    for(n=0;n<2;n++) {
        if(!n) { if(q->z>w) { a=c; b=c+1; side=0; } else if(q->z<-w) { a=c+2; b=c+3; side=1; } else continue; }
        else { if(q->x>w) { a=c+3; b=c; side=2; } else if(q->x<-w) { a=c+1; b=c+2; side=3; } else continue; }
        if(!a->k && !b->k) continue;
        f->a=*a; f->b=*b; f->from=a->s; f->side=(CityU8)side; f->cut=(CityU8)(!a->k || !b->k);
        if(!a->k) { Cut(&f->a,a,b); Heights(&f->a,1,foot,top); }
        if(!b->k) { Cut(&f->b,b,a); Heights(&f->b,1,foot,top); }
        if(f->b.lo.x<=0 || f->a.lo.x>=CITY_WIDTH || f->a.lo.x>=f->b.lo.x) continue;   /* or seen edge-on */
        ++f; ++count;
    }
    return cull ? Seen(first,count) : count;
}
#ifdef CITY_PALM
CityI16 StreetFaces(Face *f, const Edge *c, CityI16 x, CityI16 z, CityI16 w, CityU16 cull);
static CityU8 Faces(Face *f, const Edge *c, const Cell *q, CityI16 w, CityI16 foot, CityI16 top, CityU16 cull)
{
    CityI16 all=StreetFaces(f,c,q->x,q->z,(CityI16)(w<<4),cull);
    if(all<0) all=CutFaces(f,c,q,w,foot,top,cull);
    return (CityU8)all;
}
#else
#define Faces CutFaces
#endif
/* A strip of a wall between two heights. */
static void Strip(const Face *f, CityI16 low, CityI16 high, CityU16 color)
{
    CityI16 l=UP(low),h=UP(high);
    quad.p[0].x=quad.p[3].x=f->a.lo.x; quad.p[1].x=quad.p[2].x=f->b.lo.x;
    quad.p[0].y=ROW(f->a.k,l); quad.p[1].y=ROW(f->b.k,l); quad.p[2].y=ROW(f->b.k,h); quad.p[3].y=ROW(f->a.k,h);
    if(quad.p[0].y<0 && quad.p[1].y<0) return;
    Fill(4,color);
}
/* Rough plaster: the darker colour of a wall comes through in grains, more of them toward the ground. An 8 x 8 pattern,
 * laid from a corner of the wall. */
#define SUNK 34                   /* so much lower the edge of the shadow is on the other side of a street */
enum { GRAINS, MORE, LIGHTER, EVEN, DARKER };
static const CityU16 rough[5][4]={ {0xFFFF,0xFBFF,0xFDF7,0xBF7F},{0x3FF7,0xF9FE,0xFCDF,0xEFCF},{0x55EE,0x55BB,0x55EE,0x55BB},{0xAA55,0xAA55,0xAA55,0xAA55},{0x44AA,0x11AA,0x44AA,0x11AA} };
static void Rub(CityU16 n, CityU16 x, CityU16 y)       /* those with few grains stay where they are on the wall */
{
    CityU16 v[4],i; const CityU8 *p=(const CityU8 *)rough[n]; CityU8 *to=(CityU8 *)v;
    if(n>MORE) { Pattern(rough[n]); return; }
    x&=7; y=(CityU16)-y;
#ifdef CITY_PALM
    for(i=0;i<8;i++,y++) { CityU16 a=p[y&7]; a|=(CityU16)(a<<8); *to++=(CityU8)(a>>x); }
#else
    for(i=0;i<8;i++,y++) { CityU16 a=p[(y&7)^1]; a|=(CityU16)(a<<8); to[i^1]=(CityU8)(a>>x); }
#endif
    Pattern(v);
}
/* Up to which height does the house across the street keep the sun away? */
static CityI16 Shadow(const Cell *q)
{
    const Lot *w=BlockLot(q->block-2); CityI16 h=(CityI16)(w->kind<HOUSE ? w->h-SUNK : 0),most=(CityI16)(q->lot->h-10);
    if(mood!=STREET_GOLDEN) h=0;
    return h>most ? most : h<0 ? 0 : h;
}
static CityI16 shadow;            /* that of the house being drawn */
/* A wall in the light it gets: a few grains of its darker colour; on the side of
 * the sun the shade of the house across the street, with a soft edge, and above it full light. */
static void Coat2(const Face *f, CityU16 fore, CityU16 back, CityU16 n, CityI16 low, CityI16 high)      /* any two, as the chip takes them */
{
    tint[COLORS].fore=fore; tint[COLORS].back=back; lastColor=99; Rub(n,(CityU16)f->a.lo.x,(CityU16)f->a.lo.y); Strip(f,low,high,COLORS);
}
static void Coat(const Face *f, CityU16 color, CityU16 n, CityI16 low, CityI16 high)
{
    static const CityU8 dark[16]={0,0,0,MIX_PAVE,0,0,MIX_BRICKDIM,0,MIX_BUFF,0,0,MIX_WINE,0,0,0,0};
    if(color<16) { if(!dark[color]) { Strip(f,low,high,color); return; } color=dark[color]; } else if(n<=MORE) n=n==MORE ? DARKER : LIGHTER;
    Rub(n,(CityU16)f->a.lo.x,(CityU16)f->a.lo.y); Strip(f,low,high,color);
}
static void Plaster(const Face *f, CityU16 kind, CityI16 low, CityI16 high)
{
    CityU16 color=Shade(kind,f->side); CityI16 s=low;
    if(streetMany) {                          /* grains but a little darker than the wall */
        if(f->side==2 && shadow>low+4) { CityU16 c=Shade(kind,1); s=shadow; Coat2(f,tint[c].fore,ManyGrain(c),GRAINS,low,(CityI16)(s-2)); Coat2(f,tint[color].fore,tint[c].fore,EVEN,(CityI16)(s-2),(CityI16)(s+1)); s++; }
        Coat2(f,tint[color].fore,ManyGrain(color),GRAINS,s,high); Pattern(rough[EVEN]); return;
    }
    if(f->side==2 && shadow>low+4) {
        s=shadow; Coat(f,Shade(kind,1),EVEN,low,(CityI16)(s-2)); Coat(f,color,color<16 ? LIGHTER : DARKER,(CityI16)(s-2),(CityI16)(s+1)); s++;
    }
    Coat(f,color,GRAINS,s,high); Pattern(rough[EVEN]);
}
/* The edge between two walls, where it stands in the sun: a line of light. */
static void Corner(const Face *f, CityI16 foot)
{
    const Edge *e; CityU16 lit=(CityU16)(f[0].side==0 || f[1].side==2); CityI16 base;
    if(!lit || mood==STREET_NIGHT) return;
    e=f[0].a.lo.x<f[1].a.lo.x ? &f[0].b : &f[1].b;
    base=foot ? e->lo.y : ROW(e->k,UP(shadow)); if(base>e->lo.y) base=e->lo.y;
    Color(LIGHT); Rect(e->lo.x,e->hi.y,(CityI16)(e->lo.x+1),base);
}
/* What the upper panes mirror: the evening sky, on the side of the sun the glow above the horizon. */
static CityU8 Mirror(CityU16 side)
{
    static const CityU8 sky[4]={HAZE,SKY,BRICK,SKY}; return sky[side];
}
static void Walls(const Face *f, CityU8 count, CityI16 foot, CityU16 kind, const Grid *g, const Grid *g2, CityU16 bar)
{
    static Grid in; CityU8 i,up;
    for(i=0;i<count;i++) {
        quad.p[0]=f[i].a.lo; quad.p[1]=f[i].b.lo; quad.p[2]=f[i].b.hi; quad.p[3]=f[i].a.hi; if(plaster && (streetMany || Shade(kind,f[i].side)<16 || (f[i].side==2 && shadow))) Plaster(&f[i],kind,foot,tall); else Fill(4,Shade(kind,f[i].side));
    }
    if(glassy) for(i=0;i<count;i++) {         /* a tower of glass mirrors the sky, the more the higher */
        CityI16 h=(CityI16)((tall-foot)>>2); CityU16 c=(CityU16)(f[i].side==2 ? MIX_AIR : MIX_DUSK);
        Strip(&f[i],(CityI16)(tall-2*h),(CityI16)(tall-h),c); Strip(&f[i],(CityI16)(tall-h),tall,f[i].side==2 ? HAZE : SKY);
    }
    if(deep && count>1) Corner(f,foot);
    if(Without(PART_WINDOWS)) return;
    Stamp(AT_HOUSES);
    up=(CityU8)(g && g->floors>2 && g->color==DARK && mood!=STREET_NIGHT ? (g->floors+1)/3 : 0);       /* so many storeys mirror the sky */
    if(g) for(i=0;i<count;i++) {
        CityU16 b=bar ? Shade(kind,f[i].side) : NOBAR; Grid *n=&in; CityU16 sunk=(CityU16)(g->floors>1 && g->color==DARK && mood!=STREET_NIGHT && (deep>1 || (deep && !(f[i].side&1))));
        in=*g;
        if(sunk) {                            /* the panes lie deeper than the wall: its shadow falls on their upper edge and on the side toward the sun */
            Windows(&f[i],foot,g,b); in.from++; in.wide--; in.high=(CityU8)(g->high-2); in.color=GLASS2; in.color2=GLASS;
        }
        in.floors=(CityU8)(g->floors-up); Windows(&f[i],foot,n,b);
        if(up) { in.color=in.color2=Mirror(f[i].side); in.floors=up; Windows(&f[i],(CityI16)(foot+(g->floors-up)*g->storey),n,b); }
    }
    if(g2) for(i=0;i<count;i++) Windows(&f[i],foot,g2,NOBAR);
    Stamp(AT_WINDOWS);
}
static void Strips(const Face *f, CityU8 count, CityI16 low, CityI16 high, CityU16 color, CityU16 color2)
{
    CityU8 i; for(i=0;i<count;i++) Strip(&f[i],low,high,f[i].side&1 ? color2 : color);
}
#define RISE 12                   /* of a gable; of a mast */
static void House(const Cell *q)
{
    const CityU8 *paint=wall[q->lot->wall]; CityU16 slate=(CityU16)(q->lot->wall==WALL_ROSE);
    const Edge *c=q->corner,*e[4]; Edge r[2]; CityI16 h[4],dz=(CityI16)(-q->z>>4),w=COTTAGE,top=q->lot->h;
    Move(&r[0].s,&q->m,(CityI16)-w,0); Move(&r[1].s,&q->m,w,0); Uprights(r,2);
    h[0]=h[1]=(CityI16)(top*8); h[2]=h[3]=(CityI16)((top+RISE)*8);
    if(q->x<-w*16) { e[0]=&c[1]; e[1]=&c[2]; e[2]=&r[1]; Slope(e,h,3,paint[2]); }
    if(q->x>w*16) { e[0]=&c[3]; e[1]=&c[0]; e[2]=&r[0]; Slope(e,h,3,paint[0]); }
    top=(CityI16)(streetUp-top*8);            /* of the eaves below the camera */
    if(MUL(top,w)>MUL(RISE*8,dz+w)) { e[0]=&c[0]; e[1]=&c[1]; e[2]=&r[1]; e[3]=&r[0]; Slope(e,h,4,slate ? GLASS2 : BRICK); }
    if(MUL(top,w)>MUL(RISE*8,w-dz)) { e[0]=&c[2]; e[1]=&c[3]; e[2]=&r[0]; e[3]=&r[1]; Slope(e,h,4,slate ? DARK : BRICK2); }
}

#define PALM_H 32
static void Tree(const Edge *e, CityU16 kind)
{
    CityI16 u=Unit(e),r=(CityI16)(u+(u>>1)),h=(CityI16)(u>>1),cx=e->lo.x,foot=e->lo.y;
    if(u<1) u=r=1;
    if(soft&ART_SPRITE) {
        CityI16 w=HIGH(MUL(kind ? 128 : 100,e->k)*2),n=(CityI16)(((CityU16)(w<2 ? 0 : w-2)*171U)>>9); ArtPlace at;      /* a third */
        if(n>=ART_SIZES) n=ART_SIZES-1;
        w=ArtWidth(n); at=ArtTree((CityU16)n);
        if(kind) {                            /* a palm: a high trunk that bends */
            CityI16 high=HIGH(MUL(PALM_H*8,e->k)*2),wide=(CityI16)(1+((u*5)>>4)),lean=(CityI16)(u>>1),i,parts=(CityI16)(u>5 ? 8 : 2),x,y=foot,to;
            if(u>2) { Dim(); Area((CityI16)(cx-h),(CityI16)(foot-(u>>3)),(CityI16)(cx+r),(CityI16)(foot+1+(u>>3))); Undim(); }
            for(i=1;i<=parts;i++,y=to) {
                to=(CityI16)(foot-(parts>2 ? (i*high)>>3 : (i*high)>>1)); x=(CityI16)(cx+(parts>2 ? (i*i*lean)>>6 : (i-1)*lean));
                if(i==3 && wide>3) wide--;
                if(to>=CITY_HEIGHT) continue;
                Color(BRICK2); Rect(x,to,(CityI16)(x+wide),y);
                if(wide>2) {                  /* the side in the sun, the scars of old leaves */
                    Color(PAVE); Rect(x,to,(CityI16)(x+(wide>>1)),y);
                    Color(SHADE); Rect(x,(CityI16)(y-1),(CityI16)(x+wide),y); Rect((CityI16)(x+1),(CityI16)((y+to)>>1),(CityI16)(x+wide),(CityI16)(((y+to)>>1)+1));
                }
            }
            Sprite(1,at.x,at.y,(CityI16)(cx+lean-(w>>1)+(wide>>1)),(CityI16)(foot-high-(w>>1)),w,w); return;
        }
        if(u>2) { Dim(); Area((CityI16)(cx-u),(CityI16)(foot-(u>>3)),(CityI16)(cx+r),(CityI16)(foot+1+(u>>3))); Undim(); }
        Color(BRICK2); Rect((CityI16)(cx-(u>>3)),(CityI16)(foot-r),(CityI16)(cx+1+(u>>3)),foot);
        Sprite(0,at.x,at.y,(CityI16)(cx-(w>>1)),(CityI16)(foot-u-w),w,w); return;
    }
    Color(BRICK2); Rect(cx,(CityI16)(foot-r),(CityI16)(cx+1+(u>>3)),foot); Color(LEAF); Rect((CityI16)(cx-u),(CityI16)(foot-r-u),(CityI16)(cx+u),(CityI16)(foot-u));       /* without the pictures */
}
/* A street lamp; the arm points to the street. */
static void Lamp(const Edge *e, CityU16 right)
{
    CityI16 x=e->lo.x,foot=e->lo.y,top=(CityI16)(foot-HIGH(MUL(27*8,e->k)*2)),w=(CityI16)(1+HIGH(MUL(5,e->k)*2)),a=HIGH(MUL(40,e->k)*2);
    Color(DARK); Rect(x,top,(CityI16)(x+w),foot);
    if(a<3) return;
    if(!right) a=(CityI16)-a;
    if(a>0) Rect(x,top,(CityI16)(x+a),(CityI16)(top+w)); else Rect((CityI16)(x+a),top,x,(CityI16)(top+w));
    Color(LIGHT); Rect((CityI16)(x+a-w),(CityI16)(top+w),(CityI16)(x+a+w),(CityI16)(top+2*w));
}
/* Squares of distances. A house comes out of the haze in steps: a shape in the colour
 * of the air, its own colour in haze with faint windows, its own colour, everything. */
#define AIR 129600L               /* 360 units */
#define HAZY 78400L               /* 280 */
#define FAINT 48400L              /* 220 */
static const Grid flats={EIGHTH(WIDE,4),4,0,2,4,4,8,14,DARK,GLASS2},
    glass={EIGHTH(SLIM,4),4,0,1,6,3,9,14,HAZE,GLASS},
    office={EIGHTH(WIDE,5),5,0,2,4,4,8,14,DARK,GLASS2},
    slim={EIGHTH(SLIM,3),3,0,2,4,4,8,14,DARK,GLASS2},
    shop={EIGHTH(WIDE,3),3,1,1,6,3,12,20,DARK,DARK},door={EIGHTH(WIDE,1),1,1,3,2,0,11,14,LIGHT,LIGHT},
    window={EIGHTH(COTTAGE,2),2,1,1,5,4,6,14,LIGHT,LIGHT},hut={EIGHTH(COTTAGE,1),1,1,0,8,0,10,14,LIGHT,LIGHT},gate={EIGHTH(WIDE,2),2,1,1,6,0,12,20,STONE2,SHADE};
/* What makes a house of its walls. The hotels at the beach (Art Deco, as in Miami Beach): a fin with neon in the middle
 * that rises over a stepped roof, stripes below the roof, a canopy over the door. The flats of the city: shops with an
 * awning in every other one. All: a darker foot. */
#define HOTEL(q) ((CityU16)(((q)->block[0]&63)-8)<8)
#define SHOPS(q) (!HOTEL(q) && ((q)->number&1))
static void Deco(const Cell *q, const Face *f, CityU16 count, CityU16 near)
{
    static const CityU8 neon[4]={RED,GLASS,BRICK,SKY},cloth[4]={RED,GLASS,LEAF,BRICK2},goods[4]={LIGHT,BRICK,STONE,HAZE};
    CityU16 i,k=(CityU16)(Number(q)&3),night=(CityU16)(mood==STREET_NIGHT); CityI16 h=(CityI16)(q->lot->h*8);
    for(i=0;i<count;i++,f++) {
        CityU16 dull=(CityU16)(f->side&1),glow=(CityU16)(night ? k&1 ? LIGHT : RED : dull ? BRICK2 : neon[k]);
        Aim(f,0,&door);
        if(HOTEL(q)) {
            if(near) { Pane(0,0,0,32,(CityI16)(h-40),(CityI16)(h-32),dull && !night ? STONE2 : glow); Pane(0,0,8,24,88,104,dull ? STONE2 : LIGHT); }
            Pane(0,0,10,22,h,(CityI16)(h+32),dull ? STONE2 : wall[q->lot->wall][1]);
            Pane(0,0,14,18,104,(CityI16)(h+72),night ? SHADE : dull ? STONE : LIGHT); Pane(0,0,15,17,near ? 120 : 104,(CityI16)(h+56),glow);
        } else if(near && SHOPS(q)) {
            CityU16 glass=(CityU16)(night ? LIGHT : dull ? DARK : GLASS2); Pane(0,0,1,12,8,72,glass); Pane(0,0,20,31,8,72,glass);
            Pane(0,0,2,6,8,40,night ? BRICK2 : dull ? STONE2 : goods[k]); Pane(0,0,22,29,8,28,night || dull ? BRICK2 : goods[(k+1)&3]);
            Pane(0,0,0,32,72,100,dull ? SHADE : cloth[k]); Pane(0,0,0,32,100,106,dull ? STONE2 : LIGHT);
        }
    }
}
/* After dark: the light of the street lamp on the wall behind it, round above. Corners: 1/32 of the wall, eighths of a unit. */
static void Glow(const Cell *q)
{
    static const CityU8 shape[3][8][2]={ {{0,0},{15,0},{14,96},{12,150},{9,188},{5,188},{2,150},{0,96}},{{0,0},{13,0},{12,90},{10,134},{8,160},{6,160},{4,134},{2,90}},{{2,0},{12,0},{11,70},{9,108},{8,128},{6,128},{5,108},{3,70}} };
    CityU16 i,j,k; const Face *f;
    for(i=0,f=q->lower;i<q->lowers;i++,f++) {
        if(!(f->side&2) || !(q->sides&(f->side&1 ? 1 : 4))) continue;
        Aim(f,0,&door); if(!aim.on) continue;
        for(k=(CityU16)(soft&ART_SOFT ? 0 : 1);k<2;k++) {
            FastPoint *p=quad.p; CityU8 n=0; const CityU8 (*form)[2]=shape[k && streetMany ? 2 : k];
            for(j=0;j<8;j++) {                /* what is behind the near plane is beside the picture */
                CityI16 u=form[j][0],s; CityI32 z=aim.w->from.z+(MUL(aim.pz,u)>>2),x; if(z<NEARZ) continue;
                x=aim.w->from.x+(MUL(aim.px,u)>>2); s=SCALE(z); p->x=(CityI16)(CITY_WIDTH/2+HIGH(MUL(x>>5,s)*2)); p->y=ROW(s,(CityI16)(UP(0)-form[j][1])); p++; n++;
            }
            if(n<3) break;
            Lit((CityU16)!k); Fill(n,LIT); Undim();
        }
    }
}
/* A function: the compiler fails on "condition ? 0 : &grid". */
static const Grid *Pick(const Grid *g, CityU16 leaveOut) { if(leaveOut) return 0; return g; }
/* Blocks differ by their place in the plan of the town. */
static void Roof(const Cell *q);
static void Building(const Cell *q)
{
    const Lot *l=q->lot; CityU16 simple=(CityU16)(q->depth>SIMPLE),rich=(CityU16)(!simple && !Without(PART_EXTRAS)),i,j; static Grid g; const Face *f;
    if(q->depth>AIR && l->kind!=HOUSE) {      /* the colour of the air */
        for(j=0;j<2;j++) for(i=0,f=j ? q->lower : q->upper;i<(j ? q->lowers : q->uppers);i++,f++) {
            quad.p[0]=f->a.lo; quad.p[1]=f->b.lo; quad.p[2]=f->b.hi; quad.p[3]=f->a.hi; Fill(4,f->side&1 ? GLASS : MIX_AIR);
        }
        return;
    }
    plaster=(CityU16)(rich && q->depth<RICH && (soft&ART_MIX)); deep=(CityU16)(rich ? q->depth<9000 ? 2 : 1 : 0); tall=(CityI16)(l->foot ? l->foot : l->h); shadow=Shadow(q); hazy=(CityU16)(q->depth>HAZY); if(!hazy && l->kind!=HOUSE && !Without(PART_EXTRAS)) { Stamp(AT_HOUSES); Roof(q); Stamp(AT_EXTRAS); }
    /* Seen from below: the upper part first, the lower one stands before its foot. */
    switch(l->kind) {
    case FLATS:
        g=flats; g.floors=(CityU8)(l->h/14); if(q->depth>FAINT) { g.color=l->wall==WALL_BRICK || l->wall==WALL_ROSE ? BRICK2 : STONE2; g.color2=g.color; }
        Walls(q->lower,q->lowers,0,l->wall,&g,0,1);
        if(!simple) { Strips(q->lower,q->lowers,0,2,wall[l->wall][2],SHADE); for(i=0;i<q->lowers;i++) Windows(&q->lower[i],0,&door,NOBAR); }
        if(!hazy && (!simple || HOTEL(q))) Deco(q,q->lower,q->lowers,(CityU16)!simple);
        if(simple) break;
        Strips(q->lower,q->lowers,(CityI16)(l->h-3),l->h,LIGHT,STONE2);
        if(!rich) break;
        for(j=14;j+10<l->h;j+=14) for(i=0,f=q->lower;i<q->lowers;i++,f++) Strip(f,(CityI16)j,(CityI16)(j+1),f->side&1 ? DARK : wall[l->wall][2]);     /* a ledge at every storey */
        Stamp(AT_HOUSES);
        for(i=0,f=q->lower;i<q->lowers;i++,f++) {
            Lived(f,0,&g,Number(q),3); Aim(f,0,&door);
            Pane(0,0,13,15,3,74,DARK); Pane(0,0,17,19,3,74,DARK);
        }
        Stamp(AT_EXTRAS);
        break;
    case TOWER:
        g=glass; g.floors=(CityU8)((l->h-l->foot)/14); if(l->wall==WALL_NAVY) { g.color=SKY; g.color2=GLASS2; } else if(hazy) g.color2=GLASS2;
        if(hazy) g.color=HAZE;
        i=plaster; plaster=0; glassy=(CityU16)(!hazy && mood!=STREET_NIGHT); tall=l->h; Walls(q->upper,q->uppers,l->foot,l->wall,&g,0,0); tall=l->foot; plaster=i; glassy=0;
        if(rich) for(i=0,f=q->upper;i<q->uppers;i++,f++) {      /* some panes are open or dark */
            CityU16 v=(CityU16)((Number(q)+f->side*11)*40503U);
            Aim(f,l->foot,&g); for(j=0;j<3;j++,v=(CityU16)(v*25173U+13849U)) Pane((CityU16)((v>>9)&3),(CityU16)(((v>>4)&255)*g.floors>>8),4,28,0,72,f->side&1 ? GLASS2 : j ? SKY : LIGHT);
        }
        Stamp(AT_EXTRAS);
        Walls(q->lower,q->lowers,0,WALL_STONE,Pick(&shop,hazy),0,1);
        if(!hazy) Strips(q->lower,q->lowers,16,20,RED,BRICK2);           /* a sign over the shops */
        Stamp(AT_HOUSES);
        if(rich) for(i=0,f=q->lower;i<q->lowers;i++,f++) {               /* and their goods */
            Aim(f,0,&shop); for(j=0;j<3;j++) { static const CityU8 goods[4]={BRICK,GLASS,STONE,LIGHT}; Pane(j,0,6,26,4,(CityI16)(24+((j&1)<<3)),goods[(Number(q)+j+f->side)&3]); }
        }
        Stamp(AT_EXTRAS);
        break;
    case OFFICE:
        g=slim; g.floors=(CityU8)((l->h-l->foot)/14); if(q->depth>FAINT) g.color=g.color2=STONE2;
        if(hazy) g.color2=GLASS2;
        tall=l->h; Walls(q->upper,q->uppers,l->foot,l->wall,&g,0,1); tall=l->foot;
        i=g.color; j=g.color2; g=office; g.color=(CityU8)i; g.color2=(CityU8)j; g.floors=(CityU8)(l->foot/14); Walls(q->lower,q->lowers,0,l->wall,&g,Pick(&door,simple),1);
        if(rich) for(i=0,f=q->lower;i<q->lowers;i++,f++) { Lived(f,0,&g,Number(q),3); Aim(f,0,&door); Pane(0,0,13,15,3,74,DARK); Pane(0,0,17,19,3,74,DARK); }
        Stamp(AT_EXTRAS);
        if(!simple) Strips(q->lower,q->lowers,(CityI16)(l->foot-3),l->foot,l->wall==WALL_CONCRETE ? LIGHT : PAVE,SHADE);
        break;
    case SHED:
        Walls(q->lower,q->lowers,0,l->wall,Pick(&gate,hazy),0,0); Stamp(AT_EXTRAS);
        if(!simple) Strips(q->lower,q->lowers,(CityI16)(l->h-2),l->h,LIGHT,STONE2);
        break;
    case HOUSE:
        House(q);                             /* before the walls: seen from below or above the eaves */
        Walls(q->lower,q->lowers,0,l->wall,Pick(&window,hazy),0,1);
        if(rich && q->depth<RICH) for(i=0,f=q->lower;i<q->lowers;i++,f++) {      /* glass in the frames */
            Aim(f,0,&window); for(j=0;j<2;j++) { Pane(j,0,6,13,5,43,DARK); Pane(j,0,15,22,5,43,DARK); }
            Aim(f,0,&hut); Pane(0,0,14,18,0,80,f->side&1 ? BRICK2 : RED); Pane(0,0,17,18,36,42,LIGHT);      /* a door and its knob */
        }
        Stamp(AT_EXTRAS);
        break;
    default: break;
    }
    if(plaster && mood==STREET_NIGHT && l->kind<HOUSE && (soft&ART_SHADE)) Glow(q);
    hazy=0;
}
static const CityI16 parkTree[4][2]={ {-31,-29},{30,-26},{29,30},{-27,31} };
static void Park(const Cell *q)
{
    Edge e[4]; CityU16 i,j,n; const Edge *o[4];
    for(i=0;i<4;i++) {                        /* far to near */
        Move(&e[i].s,&q->m,parkTree[i][0],parkTree[i][1]); if(!q->flat) Level(Lie(q,parkTree[i][0],parkTree[i][1]));
        Uprights(&e[i],1); j=i;
        while(j && o[j-1]->s.z<e[i].s.z) { o[j]=o[j-1]; --j; }
        o[j]=&e[i];
    }
    for(n=0;n<4;n++) if(o[n]->k && o[n]->s.z>28*256L) Tree(o[n],(CityU16)(o[n]==&e[1] || o[n]==&e[3]));
}
/* What stands on a roof, before the walls: they hide its foot. */
static Spot chimney;              /* from the middle of a block, turned */
static void Roof(const Cell *q)
{
    const Lot *l=q->lot; CityU16 i,n=(CityU16)(l->kind==FLATS ? 2 : 1); Edge e; CityI16 w,x,top;
    for(i=0;i<n;i++) {
        e.s=q->m;
        if(n==2) { if(i) { e.s.x+=chimney.x; e.s.z+=chimney.z; } else { e.s.x-=chimney.x; e.s.z-=chimney.z; } }
        Uprights(&e,1); if(!e.k) continue;
        x=e.lo.x; e.hi.y=ROW(e.k,UP(l->h)); if(e.hi.y<=0) continue;
        if(l->kind==TOWER) {                  /* a mast */
            top=ROW(e.k,UP(l->h+RISE)); w=(CityI16)(1+HIGH(MUL(3,e.k)*2)); Color(DARK); Rect(x,top,(CityI16)(x+w),e.hi.y);
            Color(RED); Rect(x,top,(CityI16)(x+w),(CityI16)(top+w)); continue;
        }
        w=HIGH(MUL(l->kind==FLATS ? 16 : 60,e.k)*2); top=ROW(e.k,UP(l->h+(l->kind==FLATS ? 7 : 6)));
        Color(l->kind==FLATS ? BRICK2 : STONE2); Rect((CityI16)(x-w),top,(CityI16)(x+w+1),e.hi.y);
        Color(DARK); Rect((CityI16)(x-w),top,(CityI16)(x+w+1),(CityI16)(top+1+(w>>3)));
    }
}
/* Two people walk to and fro on two sides of a block. */
static CityU16 walked;
CityU16 streetFacing;             /* direction of the camera, 1024 a turn */
static CityU16 downs,down[FALLEN];        /* those who were run over are not on their way: Fallen.man */
static void FindMan(const Cell *q, Man *to, CityU16 i, CityU16 cull)
{
    CityU16 side=ManSide(Number(q),i),t=ManStep(Number(q),i,walked),k; CityI16 a=ManAlong(t),b=(CityI16)(side&1 ? -PATH : PATH),h; Edge e;
    to->k=0; for(k=0;k<downs;k++) if(down[k]==(CityU16)((q->block-cityTown)|i)) return;
    if(side&2) Move(&e.s,&q->m,a,b); else Move(&e.s,&q->m,b,a);
    if(e.s.z<18*256L || (e.s.z<27*256L && e.s.x<5*256L && e.s.x>-5*256L)) return;
    Uprights(&e,1); h=HIGH(MUL(MAN,e.k)*2); if(e.lo.x<-h || e.lo.x>CITY_WIDTH+h) return;
    if(cull && Hidden((CityI16)(e.lo.x-h),(CityI16)(e.lo.x+h),(CityI16)(e.lo.y-h-1),(CityI16)(e.lo.y+2+(h>>2)))) return;
    to->x=e.lo.x; to->y=e.lo.y; to->k=e.k; if(e.s.z>65535L) e.s.z=65535L;
    to->z=(CityU16)e.s.z; to->look=(CityU16)((((side&2 ? 256 : 0)+(t<52 ? 0 : 512)-streetFacing)&1023)|((t&7)<<10));       /* a step a unit: the feet stay where they are */
}
static void PutMan(const Man *m, CityU16 kind, CityU16 clothes)
{
    CityI16 h; if(Person(m->x,m->y,m->z,(CityU16)(m->look&1023),(CityU16)(m->look>>10),kind,clothes)) return;
    h=HIGH(MUL(MAN,m->k)*2); Color(DARK); Rect((CityI16)(m->x-(h>>3)),(CityI16)(m->y-h),(CityI16)(m->x+1+(h>>3)),m->y);
}
struct Other streetOther[OTHERS]; CityI16 streetUnder;
/* Run over: flies or lies, or walks back; see Traffic of ground.c. */
static void Victim(const struct Other *o)
{
    Edge e; Man m; CityU16 kind=(CityU16)(o->type-CAR_TYPES); CityI16 w; e.s=o->s; Uprights(&e,1); if(!e.k || e.lo.x<-40 || e.lo.x>CITY_WIDTH+40) return;
    m.x=e.lo.x; m.y=e.lo.y; m.k=e.k; m.z=(CityU16)(e.s.z>65535L ? 65535L : e.s.z); m.look=(CityU16)(o->yaw|((walked&3)<<11));
    if(kind>=3) { PutMan(&m,(CityU16)(kind-3),o->paint); return; }
    if(Lying(m.x,m.y,m.z,o->yaw,kind,o->paint)) return;
    w=(CityI16)(1+HIGH(MUL(MAN,e.k))); Color(BRICK2); Rect((CityI16)(m.x-w),(CityI16)(m.y-1-(w>>2)),(CityI16)(m.x+w),m.y);
}
static void Autos(CityI16 a) { for(;a>=0;a=other[a].next) { Level(other[a].up); if(other[a].type>=CAR_TYPES) Victim(&other[a]); else Vehicle(&other[a].s,other[a].yaw,other[a].type,other[a].paint,0,0,0); } }

static CityI16 near[(2*RING+1)*(2*RING+1)][2];
/* The blocks that can be in view, for every 16th of a turn, near ones first; 255 ends. */
#define SECTORS 16
#define SECTOR 48
static CityU8 sector[SECTORS][SECTOR];
static void Sectors(void)
{
    CityU16 s,i,a,n,seen; CityI16 k,x,z,sx,cx,fx,fz,low,high,left,right; CityU8 *to;
    for(s=0;s<SECTORS;s++) {
        for(i=n=0,to=sector[s];i<(2*RING+1)*(2*RING+1);i++) {
            fx=(CityI16)(near[i][0]*BLOCK); fz=(CityI16)(near[i][1]*BLOCK);
            for(seen=0,a=s*64U;a<=s*64U+64 && !seen;a+=16) {
                sx=CitySine((CityU16)(a&1023)); cx=CitySine((CityU16)((a+256)&1023)); low=left=right=32767; high=-32767;
                for(k=0;k<4;k++) {            /* the camera in the corners of the middle block */
                    CityI16 px=(CityI16)(fx+(k&1 ? BLOCK/2+1 : -BLOCK/2-1)),pz=(CityI16)(fz+(k&2 ? BLOCK/2+1 : -BLOCK/2-1)),w;
                    x=(CityI16)((MUL(px,cx)-MUL(pz,sx))>>8); z=(CityI16)((MUL(px,sx)+MUL(pz,cx))>>8);
                    if(z<low) low=z;
                    if(z>high) high=z;
                    w=(CityI16)(MUL(z,164)>>8);
                    if(x-w<left) left=(CityI16)(x-w);
                    if(-x-w<right) right=(CityI16)(-x-w);
                }
                /* 30 more: the way of the farthest block between two of these angles */
                seen=(CityU16)(high>16-REACH-30 && low<SIGHT+30 && left<ASIDE+40 && right<ASIDE+40);
            }
            if(seen && n<SECTOR-1) { *to++=(CityU8)i; n++; }
        }
        *to=255;
    }
}
static CityI32 colX[2*RING+1],colZ[2*RING+1]; 
/* Middle block, and the steps to the others, 1/16 units; the offsets are used by the assembly. */
static struct { CityI16 x,z,smallX[2*RING+1],smallZ[2*RING+1]; } field;
#ifdef CITY_PALM
void StreetNear(const CityU8 *from, CityU8 *to, const void *field, CityI16 (*near)[2]);
#endif
void StreetInit(void)
{
    CityU16 i,j,n=0; CityI16 gx,gz;
    for(i=32;i<FARTHEST;i++) inverse[i]=(CityI16)(CITY_FOCAL*8192UL/i);
    TrapInit(&trap); RoughInit();
    for(gz=-RING;gz<=RING;gz++) for(gx=-RING;gx<=RING;gx++) {
        CityI16 d=(CityI16)(gx*gx+gz*gz);
        for(j=n;j && near[j-1][0]*near[j-1][0]+near[j-1][1]*near[j-1][1]>d;j--) { near[j][0]=near[j-1][0]; near[j][1]=near[j-1][1]; }
        near[j][0]=gx; near[j][1]=gz; n++;
    }
    Sectors();
}
/* Does its ground rise by not more than one level? */
static CityU16 Gentle(const Cell *q)
{
    CityU16 i; CityI16 low=q->h[0],high=low; for(i=1;i<4;i++) { if(q->h[i]<low) low=q->h[i]; if(q->h[i]>high) high=q->h[i]; }
    return (CityU16)(high-low<=24);
}
#define THINGS 22500L              /* 150 units */
#define THING_LEFT(q) ((CityU16)((q)->sides&4 && (!((q)->sides&1) || (q)->number&2)))
#define PALM(q) ((CityU16)((q)->lot->kind==BEACH || (q)->number&3))      /* the others have a round crown */
void StreetBegin(const CityU8 *palette)
{
    CityU16 i,j;
    static CityU8 made[17];                   /* the colours stay the same nearly always */
    for(i=0;i<16 && made[i]==palette[i];i++) { }
    if(i<16 || made[16]!=(CityU8)(soft*4+1+mood)) { for(i=0;i<16;i++) made[i]=palette[i]; made[16]=(CityU8)(soft*4+1+mood); for(i=0;i<COLORS;i++) {
        j=(CityU16)(i<16 ? i : mix[i-16][soft ? 0 : 2]); if(mood==STREET_NIGHT && j==LIGHT && i>=16) j=STONE; tint[i].fore=(CityU16)((palette[j]<<8)|palette[j]);
        j=(CityU16)(i<16 ? i : mix[i-16][1]); if(mood==STREET_NIGHT && j==LIGHT && i>=16 && i!=MIX_PEACH) j=STONE2;
        tint[i].back=(CityU16)((palette[j]<<8)|palette[j]);
    } if(streetMany) ManyTints(); }
    Painted(); lastColor=99; trap.room=mqFree; trap.failed=0; trap.phase=0; dim=0;
    baseRow=(CityU16)(mqBase/CITY_WIDTH);
    if(soft) { Put(GE10,CHECKER); Put(GE11,CHECKER); Put(GE04,(CityU32)((ART_KEY<<8)|ART_KEY)); Put(GE00,GE_MIX); }
}
CityU16 StreetDraw(const Car *car, CityU16 cull, const CityU8 *palette)
{
    CityU16 i,j,n,angle,drawn=0; CityI16 rx,rz,gx,gz,v,low=0; CityI32 cx,cz; Spot m,tree[2],lamp; Cell *q,**at; const CityU8 *seen;
    StreetBegin(palette);
    angle=(CityU16)((car->view>>8)&1023); sn=CitySine(angle); cs=CitySine((CityU16)(angle+256));
    cx=car->x+car->slideX*16L-(MUL(car->back,sn)>>4); cz=car->z+car->slideZ*16L-(MUL(car->back,cs)>>4);
    Turn(&turnLot,LOT); Turn(&turnWide,WIDE); Turn(&turnSlim,SLIM); Turn(&turnCottage,COTTAGE);
    m.x=m.z=0; Move(&tree[0],&m,TREE,TREE); Move(&tree[1],&m,TREE,-TREE); Move(&lamp,&m,LAMP,-20); Move(&chimney,&m,14,8);
    under=CityHeight(car->x,car->z); Level(0);
    HORIZON=LEVEL_HORIZON; bob=0;
    if(moving) {                              /* the nose goes down at the brakes; the wheels go over the joints of the road */
        HORIZON=(CityI16)(LEVEL_HORIZON-(car->nod+8)/16);
        if(!car->foot && car->speed>900 && !((car->path>>12)&56)) bob=1;
    }
    walked=ManWalked(car->clock); downs=0; { CityU16 k; for(k=0;k<FALLEN;k++) if(car->fallen[k].state) down[downs++]=car->fallen[k].man; }
    streetFacing=(CityU16)((car->view>>8)&1023);
    streetRow24=(CityI32)HORIZON<<24; raised=0; Stamp(AT_SETUP); if(!Without(PART_SKY)) Sky(angle,(CityI16)(5+(under*5>>7)));
    Stamp(AT_SKY); if(TEXTURED && !(soft&ART_GRAIN) && !Without(PART_GRAINS)) Rough(car->view,car->path,car->back,GE_COPY);
    Stamp(AT_GRAINS);
    gx=(CityI16)((cx+BLOCK/2*256L)>>15); gz=(CityI16)((cz+BLOCK/2*256L)>>15);
    rx=(CityI16)((gx*(BLOCK*256L)-cx)>>4); rz=(CityI16)((gz*(BLOCK*256L)-cz)>>4);        /* middle block from the camera */
    m.x=(MUL(rx,cs)-MUL(rz,sn))>>4; m.z=(MUL(rx,sn)+MUL(rz,cs))>>4;
    for(i=0,v=-RING*BLOCK;i<2*RING+1;i++,v=(CityI16)(v+BLOCK)) {
        colX[i]=MUL(v,cs); colZ[i]=MUL(v,sn); field.smallX[i]=(CityI16)(colX[i]>>4); field.smallZ[i]=(CityI16)(colZ[i]>>4);
    }
    field.x=(CityI16)(m.x>>4); field.z=(CityI16)(m.z>>4);
#ifndef CITY_PALM
    for(i=j=0;i<(2*RING+1)*(2*RING+1);i++) {          /* does the list of the sector leave out nothing? */
        CityI16 dx=near[i][0],dz=near[i][1],z=(CityI16)(field.z+field.smallZ[dx+RING]+field.smallX[dz+RING]),x=(CityI16)(field.x+field.smallX[dx+RING]-field.smallZ[dz+RING]); const CityU8 *p=sector[angle>>6];
        if(z<(16-REACH)*16 || z>SIGHT*16 || (x<0 ? -x : x)-ASIDE*16>(CityI16)(MUL(z,164)>>8)) continue;
        while(*p!=255 && *p!=i) p++;
        assert(*p==i);
    }
#endif
    seen=sector[angle>>6];
#ifdef CITY_PALM
    { static CityU8 few[(2*RING+1)*(2*RING+1)+1]; StreetNear(seen,few,&field,near); seen=few; }
#endif
    for(n=0,q=cell;(i=*seen)!=255 && n<CELLS;seen++,q++) {
        CityI16 dx=near[i][0],dz=near[i][1]; Cell **to;
#ifndef CITY_PALM
        {
            CityI16 z=(CityI16)(field.z+field.smallZ[dx+RING]+field.smallX[dz+RING]),x; if(z<(16-REACH)*16 || z>SIGHT*16) { q--; continue; }
            x=(CityI16)(field.x+field.smallX[dx+RING]-field.smallZ[dz+RING]); if(x<0) x=(CityI16)-x;
            if(x-ASIDE*16>(CityI16)(MUL(z,164)>>8)) { q--; continue; }
        }
#endif
        q->m.z=m.z+colZ[dx+RING]+colX[dz+RING]; q->m.x=m.x+colX[dx+RING]-colZ[dz+RING];
        q->x=(CityI16)(rx+dx*(BLOCK*16)); q->z=(CityI16)(rz+dz*(BLOCK*16));
        q->depth=MUL(q->x>>4,q->x>>4)+MUL(q->z>>4,q->z>>4);
        {
            const CityU8 *b=BLOCK_AT(gx+dx,gz+dz),*w=BLOCK_AT(gx+dx-1,gz+dz),*s=BLOCK_AT(gx+dx,gz+dz-1); CityI16 *h=q->h;
            q->block=b; q->lot=BlockLot(b); q->side=BlockTree(b); q->number=ManNumber(b); q->sides=(CityU8)(((b[0]>>6)&3)|((w[0]>>4)&4)|((s[0]>>4)&8));
            h[2]=(CityI16)(BlockHeight(b)-under); h[3]=(CityI16)(BlockHeight(w)-under); h[1]=(CityI16)(BlockHeight(s)-under);
            h[0]=(CityI16)(BlockHeight(BLOCK_AT(gx+dx-1,gz+dz-1))-under);
            q->flat=(CityU8)(h[0]==h[1] && h[1]==h[2] && h[2]==h[3]); q->up=q->flat ? h[0] : (CityI16)((h[0]+h[1]+h[2]+h[3])>>2);
            if(h[0]<-40 || h[2]<-40) low=1;
            q->beside=0;
            if(q->sides==15 && q->flat && !q->up) {        /* a plain one reaches less far */
                CityI16 z=(CityI16)(q->m.z>>4),x=(CityI16)(q->m.x>>4); if(x<0) x=(CityI16)-x;
                if(z<(16-90)*16 || x-107*16>(CityI16)(MUL(z,164)>>8)) q->beside=1;       /* with the shadow of its house */
            }
        }
        for(j=n++,to=line+j;j && to[-1]->depth>q->depth;j--,to--) to[0]=to[-1];
        *to=q; q->cars[0]=q->cars[1]=-1;
    }
    streetFar.turn(low);
    Stamp(AT_FIND); BEAT;
    /* Near to far: what can be seen? */
    { struct Rows *c=cov; for(j=COLS;j;j--,c++) c->top=c->base=0; }
    for(at=line,i=n;i;i--) {
        const Lot *l; CityI16 x0,x1,top,base,t; Bounds b;
        q=*at++; l=q->lot; q->lowers=q->uppers=q->showHouse=q->showGround=q->shade=q->things=0; if(q->beside) continue;
        streetFar.plot(q,&b);
        if(q->flat) { top=ROW(b.k0,UP(0)); base=ROW(b.k1,UP(0)); if(top>base) { t=top; top=base; base=t; } }
        else for(j=0,top=32767,base=-32767;j<q->corners;j++) if(q->ground[j].k) { t=q->ground[j].lo.y; if(t<top) top=t; if(t>base) base=t; }
        q->showGround=(CityU8)(b.behind || !cull || !Hidden(b.x0,b.x1,top,base));
        Level(q->up);
        /* The long shadow of its house reaches 34 units beyond it, and may be seen without it. */
        if(q->depth<SIMPLE && l->kind<PARK && mood!=STREET_NIGHT) {
            CityI32 z=q->m.z-90*256L; q->shade=1;
            if(!q->showGround && z>=NEARZ) {
                CityI16 k=SCALE(z),u=HIGH(MUL(36*8,k)*2),low=(CityI16)(ROW(k,UP(0))+(q->flat ? 0 : HIGH(MUL(40,k)*2)));
                if(Hidden((CityI16)(b.x0-u),(CityI16)(b.x1+u),top,low>base ? low : base)) q->shade=0;
            }
        }
        if(!q->showGround && !q->shade) {          /* does anything on it stand out? */
            CityI16 u=(CityI16)(HIGH(MUL(64,b.k1)*2)+4); t=(CityI16)(l->h+RISE); if(t<40) t=40;
            t=UP(t); if(!q->flat) t=(CityI16)(t-48);
            if(Hidden((CityI16)(b.x0-u),(CityI16)(b.x1+u),(CityI16)(ROW(t<0 ? b.k1 : b.k0,t)-1),(CityI16)(base+2))) {
                continue;
            }
        }
        if(q->depth<=90000L && l->kind!=PARK && l->kind!=WATER && !Without(PART_TREES)) {
            const Spot *o=&tree[q->side>0 ? 0 : 1]; Edge *r=q->tree; CityI32 x=o->x,z=o->z; CityI16 u;
            r[0].s.x=q->m.x+x; r[0].s.z=q->m.z+z; r[1].s.x=q->m.x-x; r[1].s.z=q->m.z-z;
            if(q->flat) Uprights(r,2); else { Level(Lie(q,TREE,q->side)); Uprights(r,1); Level(Lie(q,-TREE,(CityI16)-q->side)); Uprights(r+1,1); }
            for(j=1;j<3;j++,r++) {
                CityI16 side;
                if(r->s.z<28*256L && (r->s.z<22*256L || (r->s.x<8*256L && r->s.x>-8*256L))) continue;        /* between the camera and the player */
                u=(CityI16)(Unit(r)+1); side=(CityI16)(2*u+(u>>1)); if(!cull && (r->lo.x<-side || r->lo.x>CITY_WIDTH+side)) continue;
                if(!cull || !Hidden((CityI16)(r->lo.x-side),(CityI16)(r->lo.x+side),(CityI16)(r->lo.y-10*u-1),(CityI16)(r->lo.y+2+(u>>3)))) q->things|=(CityU8)j;
            }
        }
        if(q->depth<=SIMPLE && (q->sides&5) && !Without(PART_TREES)) {
            Edge *r=q->lamp; CityI32 x=lamp.x,z=lamp.z; CityI16 u,wide;
            r[0].s.x=q->m.x+x; r[0].s.z=q->m.z+z; r[1].s.x=q->m.x-x; r[1].s.z=q->m.z-z;
            if(q->flat) Uprights(r,2); else { Level(Lie(q,LAMP,-20)); Uprights(r,1); Level(Lie(q,-LAMP,20)); Uprights(r+1,1); }
            for(j=4;j<12;j=(CityU16)(j+4),r++) {
                if(!(q->sides&(j==4 ? 1 : 4))) continue;       /* no street there */
                if(r->s.z<28*256L && (r->s.z<17*256L || (r->s.x<3*256L && r->s.x>-3*256L))) continue;
                u=Unit(r); wide=(CityI16)(2*u+3); if(mood==STREET_NIGHT) wide=(CityI16)(wide+2*u);        /* with its light on the road */
                if(!cull && (r->lo.x<-wide-1 || r->lo.x>CITY_WIDTH+wide+1)) continue;
                if(!cull || !Hidden((CityI16)(r->lo.x-wide),(CityI16)(r->lo.x+wide),(CityI16)(r->lo.y-7*u-7),(CityI16)(r->lo.y+1+(mood==STREET_NIGHT ? u : 0)))) q->things|=(CityU8)j;
            }
        }
        if(q->depth<THINGS && l->kind<HOUSE && (q->sides&5) && !Without(PART_TREES)) {      /* a thing at the edge of the pavement, on the side of a lamp */
            Edge *r=&q->thing; CityU16 left=THING_LEFT(q); CityI16 u;
            Move(&r->s,&q->m,left ? -40 : 40,left ? -4 : 4); if(!q->flat) Level(Lie(q,left ? -40 : 40,left ? -4 : 4)); Uprights(r,1); Level(q->up); u=(CityI16)(Unit(r)+2);
            if(r->s.z>(r->s.x<11*256L && r->s.x>-11*256L ? 44*256L : 22*256L) && r->lo.x>-u && r->lo.x<CITY_WIDTH+u && (!cull || !Hidden((CityI16)(r->lo.x-2*u),(CityI16)(r->lo.x+2*u),(CityI16)(r->lo.y-3*u),(CityI16)(r->lo.y+u)))) q->things|=128;
        }
        if(l->kind==PARK || HasLandmark(l)) q->things|=64;      /* its trees may stand out where its grass is hidden */
        if(l->kind==PARK || l->kind==WATER || l->kind==GREEN) continue;
        Level(q->up);
        if(l->kind!=HOUSE && q->depth<SIMPLE && !Without(PART_PEOPLE)) for(j=0;j<2;j++) { q->man[j].k=0; FindMan(q,&q->man[j],j,cull); if(q->man[j].k) q->things|=(CityU8)(16<<j); }
        if(l->kind==BEACH) continue;
        Level(q->up); v=(CityI16)(l->kind==HOUSE ? COTTAGE : WIDE);
        if((q->x>>4)<v && (q->x>>4)>-v && (q->z>>4)<v && (q->z>>4)>-v) { q->shade=0; continue; }        /* the camera is inside */
        Square(q->corner,&q->m,l->kind==HOUSE ? &turnCottage : &turnWide,&b);
        if(!q->flat) for(j=0;j<4;j++) if(q->corner[j].k) q->corner[j].lo.y=ROW(q->corner[j].k,UP(0)-((q->h[j]-q->up)*41>>6));
        Heights(q->corner,4,0,(CityI16)(l->foot ? l->foot : l->h));
        x0=b.x0; x1=b.x1; t=(CityI16)UP(l->h+RISE);       /* with what is on the roof */
        top=ROW(b.k1,t); if(t>0) top=ROW(b.k0,t);
        base=(CityI16)(ROW(UP(0)>0 ? b.k1 : b.k0,UP(0))+(q->flat ? 0 : HIGH(MUL(40,b.k1)*2)));
        if(!b.behind && cull && Hidden(x0,x1,(CityI16)(top-1),(CityI16)(base+1))) continue;
        if(!b.behind && (x1<=0 || x0>=CITY_WIDTH)) continue;
        q->showHouse=1; drawn++;
        q->lowers=Faces(q->lower,q->corner,q,v,0,(CityI16)(l->foot ? l->foot : l->h),(CityU16)(cull && !HOTEL(q)));       /* a fin stands out above a hidden wall */
        if(l->foot) {
            Edge u[4]; Square(u,&q->m,&turnSlim,&b); Heights(u,4,l->foot,l->h);
            q->uppers=Faces(q->upper,u,q,SLIM,l->foot,l->h,cull);
        }
        for(j=0;j<q->lowers;j++) Cover(&q->lower[j].a,&q->lower[j].b);
        for(j=0;j<q->uppers;j++) Cover(&q->upper[j].a,&q->upper[j].b);
    }
    Stamp(AT_SEE); BEAT;
    /* Far to near: the ground, then everything that stands on it. */
    for(i=n;i;) {
        static const CityU8 floor[WATER+1]={PAVE,PAVE,PAVE,GRASS,PAVE,GRASS,GRASS,MIX_SAND,MIX_SEA}; CityU16 kind; CityI16 kerb=0;
        q=line[--i]; if(!Without(PART_GROUND)) streetFar.streets(q,cull);
        kind=q->lot->kind; if(kind==GREEN && q->lot->foot) kind=SHED;      /* paved */
        if(!q->showGround) continue;
        if(q->depth<12100 && kind<=GREEN) { if(!Without(PART_GROUND)) streetFar.lay(q,STONE2,0); kerb=10; }      /* the kerb, then the pavement above it */
        if(!Without(PART_GROUND)) streetFar.lay(q,(soft&ART_GRAIN) && kind>=BEACH ? kind==WATER ? GLASS : mood==STREET_NIGHT ? PAVE : LIGHT : floor[kind],kerb);        /* with grain a flat colour */
        raised=kerb; Level(q->up);
        if(q->depth<RICH && kind<PARK && kind!=HOUSE && !Without(PART_SLABS)) { Stamp(AT_GROUND); streetFar.slabs(q); Stamp(AT_SLABS); }
        if(kind==PARK) { if(q->flat && !Without(PART_GROUND)) {       /* a pond, not on a slope */
            Edge p[4]; Turned pond; Bounds b; Turn(&pond,20); Square(p,&q->m,&pond,&b); Ground(p,4,GLASS); } }
        if(kind==HOUSE && (q->number&1) && q->depth<RICH && (q->flat || Gentle(q))) {      /* a pool beside the house, with its edge */
            Edge p[4]; CityI16 u=(CityI16)(q->number&2 ? 27 : -43); CityU16 c; Level(Lie(q,(CityI16)(u+8),0));
            for(c=0;c<2;c++,u++) { CityI16 z=(CityI16)(c ? 11 : 12),w=(CityI16)(c ? 14 : 16); Move(&p[0].s,&q->m,u,(CityI16)-z); Move(&p[1].s,&q->m,(CityI16)(u+w),(CityI16)-z); Move(&p[2].s,&q->m,(CityI16)(u+w),z); Move(&p[3].s,&q->m,u,z); Uprights(p,4); Ground(p,4,c ? GLASS : STONE); }
        }
        raised=0;
    }
    Stamp(AT_GROUND);
    if(TEXTURED && (soft&ART_GRAIN) && !Without(PART_GRAINS)) { Rough(car->view,car->path,car->back,GE_XOR); Stamp(AT_GRAINS); }        /* on all of it */
    if(!Without(PART_MARKS)) for(i=0;i<n && line[i]->depth<SIMPLE;i++) streetFar.marks(line[i],cull);
    if(mood==STREET_NIGHT) streetFar.lights(n);
    Stamp(AT_MARKS); BEAT;
    if(!Without(PART_SHADOWS)) for(i=n;i;) {      /* on the marks, too */
        q=line[--i]; if(!q->shade || q->lot->kind>=PARK) continue;
        raised=(CityI16)(q->depth<12100 ? 10 : 0); Level(q->up); streetFar.shadow(q); raised=0;
    }
    Stamp(AT_SHADOWS);
    streetFar.others(car,cull,cx,cz,angle,n); Stamp(AT_TRAFFIC);
    for(i=n;i;) {
        CityU16 things,late=0;                /* late: what stands before the house */
        BEAT; q=line[--i]; things=q->things; if(q->cars[0]>=0) { Stamp(AT_TREES); Autos(q->cars[0]); Stamp(AT_CARS); }
        if(q->lot->kind>=BEACH && !Without(PART_TREES)) {      /* flat ones: what stands in the sand or at the sea */
            if(q->lot->kind==WATER) { if(q->sides || q->corners>4) streetFar.shore(q); } else if(q->depth<SIMPLE) streetFar.shades(q);
        }
        if(things&12) {
            if(things&4) { if(q->x<-WIDE*16 || q->z>WIDE*16) late=4; else Lamp(&q->lamp[0],(CityU16)(cs>0)); }
            if(things&8) { if(q->x>WIDE*16 || q->z<-WIDE*16) late|=8; else Lamp(&q->lamp[1],(CityU16)(cs<0)); }
        }
        if(things&128) { if(THING_LEFT(q) ? q->x>WIDE*16 || q->z<-WIDE*16 : q->x<-WIDE*16 || q->z>WIDE*16) late|=128; else Thing(&q->thing,(CityU16)(q->number>>2),0); }
        Level(q->up);
        if(q->lot->kind==PARK) { if((things&64) && !Without(PART_TREES)) Park(q); }
        else {
            if(things&3) {
                if(things&1) { if(q->x<-WIDE*16 || (q->side>0 ? q->z<-WIDE*16 : q->z>WIDE*16)) late|=1; else Tree(&q->tree[0],PALM(q)); }
                if(things&2) { if(q->x>WIDE*16 || (q->side>0 ? q->z>WIDE*16 : q->z<-WIDE*16)) late|=2; else Tree(&q->tree[1],1); }
            }
            if(things&48) for(j=0;j<2;j++) if(things&(16<<j)) {     /* on a side that faces the camera? */
                CityU16 side=ManSide(Number(q),j); CityI16 where=side&2 ? q->z : q->x;
                if(side&1 ? where>WIDE*16 : where<-WIDE*16) late|=(CityU16)(16<<j); else PutMan(&q->man[j],ManKind(Number(q),j),ManClothes(Number(q),j));
            }
            if(q->showHouse && !Without(PART_HOUSES)) { Stamp(AT_TREES); Level(q->up); Building(q); Stamp(AT_HOUSES); }
            if((things&64) && !Without(PART_HOUSES)) { streetFar.landmark(q,car->clock); Level(q->up); }
            if(late&~12) {
                for(j=0;j<2;j++) if(late&(16<<j)) PutMan(&q->man[j],ManKind(Number(q),j),ManClothes(Number(q),j));
                if(late&1) Tree(&q->tree[0],PALM(q));
                if(late&2) Tree(&q->tree[1],1);
            }
        }
        if(late&4) Lamp(&q->lamp[0],(CityU16)(cs>0));
        if(late&8) Lamp(&q->lamp[1],(CityU16)(cs<0));
        if(late&128) Thing(&q->thing,(CityU16)(q->number>>2),0);
        if(q->cars[1]>=0) { Stamp(AT_TREES); Autos(q->cars[1]); Stamp(AT_CARS); }
        if(trap.failed || mqFailed) { mqFailed=1; break; }
    }
    Stamp(AT_TREES); BEAT; Level(0);
    m.x=-((MUL(car->slideX,cs)-MUL(car->slideZ,sn))>>4); m.z=car->back*16L-((MUL(car->slideX,sn)+MUL(car->slideZ,cs))>>4);
    if(!Without(PART_CARS|PART_OWN)) {
        if(car->foot) {
            CityI16 turn=(CityI16)(((car->heading-car->view)>>8)&1023); if(turn>511) turn=(CityI16)(turn-1024);
            if(!Player(&m,turn,car->speed ? (CityU16)(car->path>>13)&7 : 8)) {
                Edge e; Man p; e.s=m; Uprights(&e,1); p.x=e.lo.x; p.y=e.lo.y; p.k=e.k; p.z=0; p.look=0; PutMan(&p,0,0);
            }
        }
        else {
            CityU16 yaw=(CityU16)(((car->heading-car->view)>>8)&1023),still=(CityU16)(car->back==streetFar.kind(car->type)->back && !car->slideX && !car->slideZ);
            CityI16 turn;
            if(mood==STREET_NIGHT) streetFar.beam(car,&m);
            Stamp(AT_CARS); if(still) yaw=(CityU16)((yaw+2)&1020);
            turn=(CityI16)(yaw<512 ? yaw : (CityI16)yaw-1024);
            Vehicle(&m,yaw,car->type,car->paint,car->braking,(CityU16)(still && turn>=-KEPT_TURN && turn<=KEPT_TURN),(CityI16)bob);
        }
    }
    Stamp(AT_OWN);
    mqFree=trap.room;
    return drawn;
}
/* Called from main.c and profile.c, which are linked behind this file: at its end they
 * are within reach of a short call. */
const StreetRgb *StreetColors(void) { return rgb[mood]; }
void StreetMood(CityU16 m) { if(m!=mood) ForgetCars(); mood=m; }
void StreetCamera(CityU16 on) { moving=on; }
void StreetSoft(CityU16 flags, CityU32 page0, CityU32 page1)
{
    CityU16 before=soft; soft=(CityU16)(flags&ART_MIX ? flags : 0); if(soft!=before) ForgetCars();
    artRow[0]=(CityU16)(page0/CITY_WIDTH); artRow[1]=(CityU16)(page1/CITY_WIDTH);
}
void StreetRoad(CityU32 page) { roadRow=(CityU16)(page==0xFFFFFFFFUL ? 0 : page/CITY_WIDTH); }
void StreetKeep(CityU32 page, CityU8 *screen) { KeepCars(page,screen); artRow[2]=(CityU16)(page/CITY_WIDTH); }
void StreetLeave(CityU16 parts) { leave=parts; }
void StreetProbe(StreetPhase f) { probe=f; }
