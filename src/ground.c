/* The ground of the town: pavements, grass, sand, the sea, streets on a slope, and what is painted on them. */
#include "cell.h"
#include "mq.h"
#include "car.h"
#include "props.h"
/* A line one pixel wide, drawn by the chip, between LINES_ON and LINES_OFF. It is cut off here: the chip of the m130
 * leaves out lines that end to the right of the picture. */
#define LINES_ON do { Put(GE05,0UL); Put(GE06,((CityU32)(CITY_HEIGHT-1)<<16)|(CITY_WIDTH-1)); Put(GE00,GE_LINE); } while(0)
#define LINES_OFF Put(GE00,GE_MIX)
static void Line(CityI16 x0, CityI16 y0, CityI16 x1, CityI16 y1)
{
    CityU16 major,minor,quadrant=0,i; CityI16 dx=(CityI16)(x1-x0),dy=(CityI16)(y1-y0);
    if((CityU16)x0>=CITY_WIDTH || (CityU16)x1>=CITY_WIDTH || (CityU16)y0>=CITY_HEIGHT || (CityU16)y1>=CITY_HEIGHT) {
        if((x0<0 && x1<0) || (y0<0 && y1<0) || (x0>=CITY_WIDTH && x1>=CITY_WIDTH) || (y0>=CITY_HEIGHT && y1>=CITY_HEIGHT)) return;
        if(dx>1500 || dx<-1500 || dy>1500 || dy<-1500) return;
        for(i=2;;) {                          /* both ends, first the second one */
            if(x1<0) { y1=(CityI16)(y1-DIV(MUL(x1,dy),dx)); x1=0; } else if(x1>=CITY_WIDTH) { y1=(CityI16)(y1-DIV(MUL(x1-(CITY_WIDTH-1),dy),dx)); x1=CITY_WIDTH-1; }
            if(y1<0) { x1=(CityI16)(x1-DIV(MUL(y1,dx),dy)); y1=0; } else if(y1>=CITY_HEIGHT) { x1=(CityI16)(x1-DIV(MUL(y1-(CITY_HEIGHT-1),dx),dy)); y1=CITY_HEIGHT-1; }
            if((CityU16)x1>=CITY_WIDTH) return;
            { CityI16 v=x0; x0=x1; x1=v; v=y0; y0=y1; y1=v; }
            if(!--i) break;
        }
        dx=(CityI16)(x1-x0); dy=(CityI16)(y1-y0);
    }
    /* The number of the direction: 0 1 2 3 7 6 5 4, from +x to +y to -x; beyond that the same with -y. */
    if(dy<0) { dy=(CityI16)-dy; quadrant=7; }
    if(dx<0) { dx=(CityI16)-dx; quadrant^=3; }
    if(dy>dx) { major=(CityU16)dy; minor=(CityU16)dx; quadrant^=1; } else { major=(CityU16)dx; minor=(CityU16)dy; }
    if(trap.room<3) Room();
    trap.room=(CityU16)(trap.room-3);
    MQ_W(GE03,SWAPPED((CityU16)y0)); MQ_W(GE03+2,SWAPPED(minor));
    x1=(CityI16)LINE_ERROR(major); y1=(CityI16)LINE_LENGTH(major); MQ_W(GE01,SWAPPED((CityU16)x1)); MQ_W(GE01+2,SWAPPED((CityU16)y1));
    major=LINE_MAJOR(major,quadrant); MQ_W(GE02,SWAPPED((CityU16)x0)); MQ_W(GE02+2,SWAPPED(major));
}
/* Places n lines on the screen, their feet on the ground. */
/* Marks on the road, for the streets along z (0) and x (1). Everything is turned once
 * a picture: centres from the middle of the block, corners from those of the mark. */
typedef struct { CityI32 ax,az,bx,bz; } Mark;
static Spot dash[2][4],zebra[2][2],stripe[2]; static Mark dashes[2],stripes[2];
static void TurnMark(Mark *m, CityI16 hx, CityI16 hz)       /* half units */
{
    CityI32 xc=MUL(hx,cs)>>1,xs=MUL(hx,sn)>>1,zc=MUL(hz,cs)>>1,zs=MUL(hz,sn)>>1;
    m->ax=xc+zs; m->az=xs-zc; m->bx=xc-zs; m->bz=xs+zc;
}
static void TurnMarks(void)
{
    static const Spot zero={0,0}; CityU16 i; CityI16 at;
    for(i=0,at=-26;i<4;i++,at=(CityI16)(at+18)) { Move(&dash[0][i],&zero,BLOCK/2,at); Move(&dash[1][i],&zero,at,BLOCK/2); }
    for(i=0,at=-44;i<2;i++,at=44) { Move(&zebra[0][i],&zero,BLOCK/2,at); Move(&zebra[1][i],&zero,at,BLOCK/2); }
    Move(&stripe[0],&zero,6,0); Move(&stripe[1],&zero,0,6);
    TurnMark(&dashes[0],2,10); TurnMark(&dashes[1],10,2); TurnMark(&stripes[0],3,8); TurnMark(&stripes[1],8,3);
}
#ifdef CITY_PALM
/* The four corners of a mark right into the polygon; 0: one is behind the near plane.
 * lift: twice "raised". */
CityU16 StreetMark(const Spot *s, const Mark *m, FastPoint *p, const CityI16 *inverse, CityU16 lift);
#endif
static void PutCut(const Spot *s, const Mark *m, CityU16 color)     /* a part lies behind the near plane */
{
    Edge e[4];
    e[0].s.x=s->x-m->bx; e[0].s.z=s->z-m->bz; e[1].s.x=s->x+m->ax; e[1].s.z=s->z+m->az;
    e[2].s.x=s->x+m->bx; e[2].s.z=s->z+m->bz; e[3].s.x=s->x-m->ax; e[3].s.z=s->z-m->az;
    Uprights(e,4); Ground(e,4,color);
}
static void PutMark(const Spot *s, const Mark *m, CityU16 color)
{
#ifdef CITY_PALM
    if(StreetMark(s,m,quad.p,inverse,(CityU16)(raised<<1))) { Fill(4,color); return; }
#endif
    PutCut(s,m,color);
}
/* Joints between the slabs of a pavement: across it eleven on each side, 8 units apart, and one along its middle.
 * Here x and z are in 1/128 units, so that 16 bits are enough. */
static CityI16 slabX[2],slabZ[2],stepX[2],stepZ[2];      /* from the middle of the block to a side, along it from joint to joint */
static void TurnSlabs(void)
{
    slabX[0]=(CityI16)(MUL(36,cs)>>1); slabZ[0]=(CityI16)(MUL(36,sn)>>1); slabX[1]=(CityI16)-slabZ[0]; slabZ[1]=slabX[0];
    stepX[0]=(CityI16)(sn*-4); stepZ[0]=(CityI16)(cs*4); stepX[1]=stepZ[0]; stepZ[1]=(CityI16)-stepX[0];
}
#define FARLINE 84
#define SLAB_K(z) (inverse[(CityU16)(z)>>6])
#define SLAB_X(x,k) ((CityI16)(CITY_WIDTH/2+(HIGH(MUL(x,k))>>3)))
static void Slabs(const Cell *q)
{
    CityU16 side,way,i; CityI16 mx,mz,x,z,dx,dz,hx,hz,ax,ka,kb,x0,x1,y0,y1,up=0,rise=0,h;
    if(!(soft&ART_LINE)) return;
    if(q->m.z<-90*256L || q->m.x>150*256L || q->m.x<-150*256L) return;
    mx=(CityI16)(q->m.x>>1); mz=(CityI16)(q->m.z>>1);
    Color(STONE2); LINES_ON;
    for(side=0;side<4;side++) {
        way=(CityU16)(side&1);
        if(side&2) { x=(CityI16)(mx-slabX[way]); z=(CityI16)(mz-slabZ[way]); } else { x=(CityI16)(mx+slabX[way]); z=(CityI16)(mz+slabZ[way]); }
        if(z<-44*128 || z>120*128 || x>110*128 || x<-110*128) continue;
        dx=stepX[way]; dz=stepZ[way]; hx=stepX[way^1]; hz=stepZ[way^1];         /* 8 units across */
        if(q->flat) up=(CityI16)(streetUp-raised);
        else {                                /* from one end of the side to the other, in 1/32 */
            CityI16 far=(CityI16)(side&2 ? -36 : 36); h=way ? Lie(q,-40,far) : Lie(q,far,-40);
            up=(CityI16)((EYE*8-raised-h)*32); h=(CityI16)(h-(way ? Lie(q,40,far) : Lie(q,far,40))); rise=(CityI16)(h*32/10);
        }
        if(q->flat) {                         /* along the middle; what lies behind the near plane is cut off */
            CityI16 ex=(CityI16)(5*dx+(dx>>1)),ez=(CityI16)(5*dz+(dz>>1)),xa=(CityI16)(x-ex),za=(CityI16)(z-ez),xb=(CityI16)(x+ex),zb=(CityI16)(z+ez);
            if(za>=NEARZ/2 || zb>=NEARZ/2) {
                if(za<NEARZ/2) { xa=(CityI16)(xb+DIV(MUL(xa-xb,zb-NEARZ/2),zb-za)); za=NEARZ/2; } else if(zb<NEARZ/2) { xb=(CityI16)(xa+DIV(MUL(xb-xa,za-NEARZ/2),za-zb)); zb=NEARZ/2; }
                ka=SLAB_K(za); kb=SLAB_K(zb); Line(SLAB_X(xa,ka),ROW(ka,up),SLAB_X(xb,kb),ROW(kb,up));
            }
        }
        x=(CityI16)(x-5*dx); z=(CityI16)(z-5*dz); h=up;
        for(i=11;i;i--,x=(CityI16)(x+dx),z=(CityI16)(z+dz),up=(CityI16)(up+rise)) {
            if(z>FARLINE*128 || z-(hz<0 ? -hz : hz)<NEARZ/2) continue;
            ax=(CityI16)(x<0 ? -x : x); if(ax-8*128>(z>>1)+(z>>3)) continue;
            ka=SLAB_K(z-hz); kb=SLAB_K(z+hz); x0=SLAB_X(x-hx,ka); x1=SLAB_X(x+hx,kb); h=q->flat ? up : (CityI16)(up>>5);
            y0=ROW(ka,h); y1=ROW(kb,h); Line(x0,y0,x1,y1);
        }
    }
    LINES_OFF;
}
/* ---- the ground of a block ---- from its middle, turned with the camera once a picture: 44, 64, 84 units
 * to both sides, columns and rows -84 -64 -44 44 64 84 */
static Spot grid[6][6],mid[3];         /* mid: the middles of the streets on the east and north side and of the crossing */
#define GRID(x,z) grid[(x)<0 ? (x)+3 : (x)+2][(z)<0 ? (z)+3 : (z)+2]
static void TurnGrid(void)
{
    static const CityI8 at[6]={LOT-BLOCK,-BLOCK/2,-LOT,LOT,BLOCK/2,BLOCK-LOT}; CityU16 i,j; CityI32 v[12],x,z; Spot *to=grid[0]; const CityI32 *o;
    for(i=0;i<6;i++) { v[i]=MUL(at[i],cs); v[i+6]=MUL(at[i],sn); }
    mid[0].x=v[4]; mid[0].z=v[10]; mid[1].x=-v[10]; mid[1].z=v[4]; mid[2].x=v[4]-v[10]; mid[2].z=v[10]+v[4];
    for(i=0;i<6;i++) for(x=v[i],z=v[i+6],j=6,o=v;j;j--,to++,o++) { to->x=x-o[6]; to->z=z+*o; }
}
/* What the traffic leaves on a street: a dark strip in the middle of each lane, covers of the sewers, and a line to
 * stop at before a crossing. */
#define WORN 90                   /* units: farther away they are too thin */
static Spot lane[2],sewer[2],halt[2]; static Mark lanes[2],halts[2];
static void TurnWear(void)
{
    static const Spot zero={0,0};
    Move(&lane[0],&zero,10,0); Move(&lane[1],&zero,0,10); Move(&sewer[0],&zero,BLOCK/2+4,14); Move(&sewer[1],&zero,-10,BLOCK/2-5);
    Move(&halt[0],&zero,9,37); Move(&halt[1],&zero,37,-9);
    TurnMark(&lanes[0],6,76); TurnMark(&lanes[1],76,6); TurnMark(&halts[0],16,2); TurnMark(&halts[1],2,16);
}
static void Disc(CityI16 x, CityI16 y, CityI16 w, CityI16 h)      /* seen flat; from its upper edge */
{
    CityI16 a=(CityI16)(w>>1),b=(CityI16)(w-(w>>3)),d=(CityI16)(h>>2);
    Rect((CityI16)(x-w),(CityI16)(y+d),(CityI16)(x+w),(CityI16)(y+h-d)); if(!d) return;
    Rect((CityI16)(x-a),y,(CityI16)(x+a),(CityI16)(y+h)); if(d>1) Rect((CityI16)(x-b),(CityI16)(y+(d>>1)),(CityI16)(x+b),(CityI16)(y+h-(d>>1)));
}
static void Wear(const Cell *q)
{
    CityU16 way; Spot s; Edge e[2]; CityI32 x,z,ax; CityI16 w,h,y;
    if(!q->flat || q->up) return;
    for(way=0;way<2;way++) {
        if(!((q->sides>>way)&1)) continue;
        x=q->m.x+mid[way].x; z=q->m.z+mid[way].z; ax=x<0 ? -x : x;
        if(z<-40*256L || z>(WORN+40)*256L || ax-44*256L>(z>>1)+(z>>3)) continue;
        if(streetMany && mood!=STREET_NIGHT) { Lit(1); s.x=x-lane[way].x; s.z=z-lane[way].z; PutMark(&s,&lanes[way],LIT); s.x=x+lane[way].x; s.z=z+lane[way].z; PutMark(&s,&lanes[way],LIT); }
        else if(!streetMany) Dots();          /* after dark the light would show dots */
        if(dim>1) {                           /* without the phase: the dots follow the edge of the strip */
            CityU16 was=dim; dim=0; Color(SHADE); Put(GE10,0x44114411UL); Put(GE11,0x44114411UL);
            s.x=x-lane[way].x; s.z=z-lane[way].z; PutMark(&s,&lanes[way],SHADE); s.x=x+lane[way].x; s.z=z+lane[way].z; PutMark(&s,&lanes[way],SHADE);
            Put(GE10,CHECKER); Put(GE11,CHECKER); dim=was; }
        Undim();
        s.x=q->m.x+sewer[way].x; s.z=q->m.z+sewer[way].z; if(s.z<20*256L || s.z>WORN*256L) continue;
        e[0].s=e[1].s=s; e[0].s.z-=2*256L; e[1].s.z+=2*256L; Uprights(e,2); y=e[1].lo.y; h=(CityI16)(e[0].lo.y-y); w=HIGH(MUL(17,e[0].k)*2); x=e[0].lo.x; if(h<1) h=1;
        if(x+w<0 || x-w>=CITY_WIDTH) continue;
        Color(DARK); Disc((CityI16)x,y,w,h); if(h>4) { Color(ROAD); Disc((CityI16)x,(CityI16)(y+1),(CityI16)(w-1),(CityI16)(h-2)); Color(SHADE); Disc((CityI16)x,(CityI16)(y+2),(CityI16)(w-3),(CityI16)(h-3)); }
    }
}
static const CityU8 *Beside(const CityU8 *b, CityI16 dx, CityI16 dz) { CityI16 k=(CityI16)((b-cityTown)>>1); return BLOCK_AT((k&31)+dx,(k>>5)+dz); }
/* Middle lines and crossings on the two streets at +x and +z of a block. */
static void Marks(const Cell *q, CityU16 cull)
{
    CityU16 way,i,other; Edge e; CityI16 u,h0,h1; CityI32 x,z; const Spot *s;
    Wear(q);
    for(way=0;way<2;way++) {
        if(!((q->sides>>way)&1)) continue;
        /* All of it lies within 60 units of the middle of the street. */
        z=q->m.z+mid[way].z; if(z<-36*256L) continue;
        x=q->m.x+mid[way].x; if(x<0) x=-x;
        if(x-110*256L>(z>>1)+(z>>3)+(z>>4)) continue;
        h0=q->h[way ? 3 : 1]; h1=q->h[2]; Level(h0);
        for(i=4,s=dash[way];i;i--,s++) {
            z=q->m.z+s->z; if(z<24*256L || z>280*256L) continue;
            x=q->m.x+s->x; e.s.x=x; e.s.z=z;
            if(x<0) x=-x;
            if(x-6*256>(z>>1)+(z>>3)+(z>>4)) continue;         /* beside the picture */
            if(h0!=h1) Level(h0+((h1-h0)*(5-(CityI16)i)+2)/5);
            Uprights(&e,1); u=(CityI16)(HIGH(MUL(48,e.k)*2)+2);
            if(cull && Hidden((CityI16)(e.lo.x-u),(CityI16)(e.lo.x+u),(CityI16)(e.lo.y-u),(CityI16)(e.lo.y+u))) continue;
            if(e.k<5200) { Color(LIGHT); Rect(e.lo.x,e.lo.y,(CityI16)(e.lo.x+2),(CityI16)(e.lo.y+1)); }
            else PutMark(&e.s,&dashes[way],LIGHT);
        }
        for(i=2,s=zebra[way];i;i--,s++) {
            z=q->m.z+s->z; if(z<20*256L || z>120*256L) continue;
            x=q->m.x+s->x; e.s.x=x; e.s.z=z;
            if(x<0) x=-x;
            if(x-21*256>(z>>1)+(z>>3)+(z>>4)) continue;
            /* Only where another street crosses: beside this block or beyond the street. */
            if(way) other=(CityU16)((q->sides&(i==2 ? 4 : 1)) || Beside(q->block,(CityI16)(i==2 ? -1 : 0),1)[0]&BLOCK_EAST);
            else other=(CityU16)((q->sides&(i==2 ? 8 : 2)) || Beside(q->block,1,(CityI16)(i==2 ? -1 : 0))[0]&BLOCK_NORTH);
            if(!other) continue;
            Level(i==2 ? h0 : h1); Uprights(&e,1); u=(CityI16)(HIGH(MUL(160,e.k)*2)+2);
            if(!cull || !Hidden((CityI16)(e.lo.x-u),(CityI16)(e.lo.x+u),(CityI16)(e.lo.y-u),(CityI16)(e.lo.y+u))) {
                e.s.x-=(stripe[way].x*5)>>1; e.s.z-=(stripe[way].z*5)>>1;
                for(u=0;u<6;u++,e.s.x+=stripe[way].x,e.s.z+=stripe[way].z) PutMark(&e.s,&stripes[way],LIGHT);
            }
            if(z>WORN*256L) continue;         /* where the lane that comes to the crossing has to stop */
            e.s.x=q->m.x+mid[way].x; e.s.z=q->m.z+mid[way].z;
            if(i==2) { e.s.x-=halt[way].x; e.s.z-=halt[way].z; } else { e.s.x+=halt[way].x; e.s.z+=halt[way].z; }
            if(e.s.z<20*256L) continue;
            Uprights(&e,1); u=(CityI16)(HIGH(MUL(72,e.k)*2)+2);
            if(cull && Hidden((CityI16)(e.lo.x-u),(CityI16)(e.lo.x+u),(CityI16)(e.lo.y-u),(CityI16)(e.lo.y+u))) continue;
            PutMark(&e.s,&halts[way],LIGHT);
        }
    }
}
static void Point(Edge *e, const Cell *q, CityI16 x, CityI16 z)       /* 1, 2, 3: 44, 64, 84; negative: the other side */
{
    const Spot *s=&GRID(x,z); e->s.x=q->m.x+s->x; e->s.z=q->m.z+s->z;
}
static void Plot(Cell *q, Bounds *b)
{
    CityU16 i,n; Edge *e=q->ground;
    if(q->sides==15) { Level(q->up); Square(e,&q->m,&turnLot,b); for(i=0;i<4;i++) q->at[i]=(CityU8)i; q->corners=4; if(q->flat) return; }
    else {
        CityU16 cuts=CityCuts(q->block);
        for(i=n=0;i<4;i++) {
            CityU16 right=(CityU16)(i==1 || i==2),up=(CityU16)(i>1); CityI16 x=(CityI16)((q->sides>>(right ? 0 : 2))&1 ? 1 : 2),z=(CityI16)((q->sides>>(up ? 1 : 3))&1 ? 1 : 2);
            if(((cuts>>i)&1) && n+3-i<7) {
                CityU16 first=(CityU16)((i&1)==0);          /* on the side x = +-64 */
                Point(&e[n],q,(CityI16)(right ? 1+first : -1-(CityI16)first),(CityI16)(up ? 2-first : (CityI16)first-2)); q->at[n++]=(CityU8)i; first^=1;
                Point(&e[n],q,(CityI16)(right ? 1+first : -1-(CityI16)first),(CityI16)(up ? 2-first : (CityI16)first-2)); q->at[n++]=(CityU8)i;
            } else { Point(&e[n],q,(CityI16)(right ? x : -x),(CityI16)(up ? z : -z)); q->at[n++]=(CityU8)i; }
        }
        q->corners=(CityU8)n; Level(q->up); Uprights(e,(CityI16)n);
        b->x0=b->k0=32767; b->x1=-32767; b->k1=b->behind=0;
        for(i=0;i<n;i++,e++) {
            if(!e->k) { b->behind=1; continue; }
            if(e->k<b->k0) b->k0=e->k;
            if(e->k>b->k1) b->k1=e->k;
            if(e->lo.x<b->x0) b->x0=e->lo.x;
            if(e->lo.x>b->x1) b->x1=e->lo.x;
        }
    }
    if(q->flat) return;
    for(i=0,e=q->ground,n=q->corners;i<n;i++,e++) if(e->k) e->lo.y=ROW(e->k,EYE*8-q->h[q->at[i]]);
}
/* Fills it; lift: eighths of a unit above the ground. */
static void Lay(const Cell *q, CityU16 color, CityI16 lift)
{
    const Edge *e[7]; CityI16 h[7]; CityU16 i;
    if(q->flat) { Level(q->up); raised=lift; Ground(q->ground,q->corners,color); raised=0; return; }
    Level(0); for(i=0;i<q->corners;i++) { e[i]=&q->ground[i]; h[i]=(CityI16)(q->h[q->at[i]]+lift); }
    Slope(e,h,q->corners,color);
}
/* The streets at +x and +z of a block and the crossing between them, where they are not part of the level
 * surface that is drawn first, or where something lower may have been drawn over that. */
#define NEARROAD (36*256L)
static CityU16 uneven; static CityI16 nearK;          /* scale at NEARROAD */
/* Four of the points of Streets, their heights a at the first and last, b at the others. */
static void Piece(const Edge *const *e, const CityI16 *h, CityU16 cull)
{
    CityU16 i; CityI16 x0=32767,x1=-32767,y0=32767,y1=-32767,x,y,k; const Edge *p; FastPoint *to=quad.p;
    /* Close by the surface with its texture stays: its rows lie a little higher or lower, that is not seen. */
    for(i=0;i<4;i++,to++) {
        p=e[i]; k=p->k; if(!k) {
            for(i=0;i<4;i++) { p=e[i]; if(p->s.z<NEARROAD && p->s.z>-NEARROAD*2 && p->s.x<NEARROAD*2 && p->s.x>-NEARROAD*2) return; }
            Slope(e,h,4,ROAD); return;
        }
        x=p->lo.x; if(k>nearK && x>-170 && x<330) return;
        y=ROW(k,(CityI16)(streetUp-h[i])); to->x=x; to->y=y;
        if(x<x0) x0=x;
        if(x>x1) x1=x;
        if(y<y0) y0=y;
        if(y>y1) y1=y;
    }
    if(x1<=0 || x0>=CITY_WIDTH || y0>=CITY_HEIGHT || y0==y1 || (cull && Hidden(x0,x1,(CityI16)(y0-1),(CityI16)(y1+1)))) return;
    Fill(4,ROAD);
}
/* Is a piece around mid[i], its heights from low to high, surely not to be seen? The circle around it lies beside
 * or behind the picture, or nearer walls cover it. Much quicker than to turn and place its corners. */
static CityU16 Away(const Cell *q, CityU16 i, CityI16 low, CityI16 high)
{
    const Spot *m=&mid[i]; CityI32 x=q->m.x+m->x,z=q->m.z+m->z,r=i==2 ? 29*256L : 49*256L; CityI16 near,far,x0,x1,top,base,k,a;
    if(z<NEARZ-r) return 1;
    if((x<0 ? -x : x)-r-(r>>2)>(z>>1)+(z>>3)+(z>>6)) return 1;
    z-=r; if(z<NEARZ) return 0;
    near=SCALE(z); z+=r<<1; far=SCALE(z); low=(CityI16)(EYE*8-low); high=(CityI16)(EYE*8-high);
    x-=r; k=x<0 ? near : far; a=(CityI16)(x>>5); x0=(CityI16)(CITY_WIDTH/2-1+HIGH(MUL(a,k)*2));
    x+=r<<1; k=x>0 ? near : far; a=(CityI16)(x>>5); x1=(CityI16)(CITY_WIDTH/2+2+HIGH(MUL(a,k)*2));
    k=high>0 ? far : near; top=(CityI16)(ROW(k,high)-1); k=low>0 ? near : far; base=(CityI16)(ROW(k,low)+2);
    return Hidden(x0,x1,top,base);
}
static void Streets(const Cell *q, CityU16 cull)
{
    static const CityU8 at[8]={3*6+2,5*6+2,3*6+3,5*6+3,2*6+3,2*6+5,3*6+5,5*6+5};      /* places in grid */
    Edge p[8]; const Spot *g=grid[0],*s; const Edge *e[4]; CityI16 h[4],n=q->h[2],a=q->h[1],b=q->h[3]; CityU16 i,j,last,east=(CityU16)(q->sides&1),north=(CityU16)(q->sides&2),cross;
    if(!uneven && !n && !a && !b) return;
    cross=(CityU16)((east|north) || (Beside(q->block,0,1)[0]&BLOCK_EAST) || (Beside(q->block,1,0)[0]&BLOCK_NORTH)); if(!cross) return;
    if(cull) {
        if(east && Away(q,0,a<n ? a : n,a<n ? n : a)) east=0;
        if(north && Away(q,1,b<n ? b : n,b<n ? n : b)) north=0;
        cross=(CityU16)!Away(q,2,n,n); if(!cross && !east && !north) return;
    }
    i=(CityU16)(east|cross ? 0 : 2); last=(CityU16)(north|cross ? 8 : 4);
    { CityI32 x=q->m.x,z=q->m.z; Edge *to=p+i; for(j=i;j<last;j++,to++) { s=g+at[j]; to->s.x=x+s->x; to->s.z=z+s->z; } }
    Level(0); h[2]=n; Uprights(p+i,(CityU16)(last-i));
    if(east) { e[0]=&p[0]; e[1]=&p[1]; e[2]=&p[3]; e[3]=&p[2]; h[0]=h[1]=a; h[3]=n; Piece(e,h,cull); }
    if(north) { e[0]=&p[4]; e[1]=&p[2]; e[2]=&p[6]; e[3]=&p[5]; h[0]=h[3]=b; h[1]=n; Piece(e,h,cull); }
    if(cross) { e[0]=&p[2]; e[1]=&p[3]; e[2]=&p[7]; e[3]=&p[6]; h[0]=h[1]=h[3]=n; Piece(e,h,cull); }
}
/* A wall between two points of the ground, eighths of a unit above their heights. */
static void Fence(const Edge *a, const Edge *b, CityI16 ha, CityI16 hb, CityI16 low, CityI16 high, CityU16 color)
{
    const Edge *e[4]; CityI16 h[4]; Edge p[2]; p[0]=*a; p[1]=*b;
    e[0]=e[3]=&p[0]; e[1]=e[2]=&p[1]; h[0]=(CityI16)(ha+low); h[1]=(CityI16)(hb+low); h[2]=(CityI16)(hb+high); h[3]=(CityI16)(ha+high);
    Slope(e,h,4,color);
}
/* The sea meets a street: a low white wall; seen from the water also the edge of the bridge and its pillars. */
static void Shore(const Cell *q)
{
    static const CityU8 side[4]={8,1,2,4}; CityU16 i,j; const Edge *a,*b; CityI16 ha,hb,x; CityU16 inside;
    Level(0);
    for(i=0;i<q->corners;i++) {
        j=(CityU16)(i+1<q->corners ? i+1 : 0); if(q->at[i]!=q->at[j] && !(q->sides&side[q->at[i]])) continue;
        a=&q->ground[i]; b=&q->ground[j]; if(a->s.z<NEARZ && b->s.z<NEARZ) continue;
        ha=q->h[q->at[i]]; hb=q->h[q->at[j]];
        /* The block lies to the left of the way from a to b: does the camera, too? */
        inside=(CityU16)(MUL(a->s.x>>5,b->s.z>>5)>MUL(b->s.x>>5,a->s.z>>5));
        if(inside) { const Edge *c=a; a=b; b=c; x=ha; ha=hb; hb=x; if((q->up || ha || hb) && ha+hb>0) Fence(a,b,ha,hb,-28,0,STONE2); }
        Fence(a,b,ha,hb,0,24,LIGHT);
    }
}
/* Sunshades in the sand. */
static void Shades(const Cell *q)
{
    static const CityI8 spot[4][2]={{-24,-12},{-20,26},{6,-30},{10,8}}; static const CityU8 cloth[4]={RED,LIGHT,GLASS,BRICK}; CityU16 i; Edge e; CityI16 w,h;
    if(q->number&1) { Move(&e.s,&q->m,-6,36); Level(Lie(q,-6,36)); Uprights(&e,1); if(e.k && e.s.z>20*256L && e.lo.x>-40 && e.lo.x<CITY_WIDTH+40) Thing(&e,LIFEGUARD,(CityU16)(q->number>>1)); }
    for(i=0;i<4;i++) {
        Move(&e.s,&q->m,spot[i][0],spot[i][1]); if(e.s.z<20*256L) continue;
        Level(Lie(q,spot[i][0],spot[i][1])); Uprights(&e,1); w=HIGH(MUL(44,e.k)*2); h=HIGH(MUL(64,e.k)*2); if(e.lo.x+2*w<0 || e.lo.x-2*w>CITY_WIDTH || w<2) continue;
        if(Sunshade(e.lo.x,e.lo.y,(CityU16)(e.s.z>65535L ? 65535L : e.s.z),(CityU16)((q->number+i)*160-streetFacing),(CityU16)((i+q->number)&3))) continue;
        Color(DARK); Rect(e.lo.x,(CityI16)(e.lo.y-h),(CityI16)(e.lo.x+1+(w>>4)),e.lo.y); h=(CityI16)(e.lo.y-h);
        Color(cloth[(i+q->number)&3]); Rect((CityI16)(e.lo.x-w),h,(CityI16)(e.lo.x+w+1),(CityI16)(h+1+(w>>2))); Rect((CityI16)(e.lo.x-(w>>1)),(CityI16)(h-1-(w>>3)),(CityI16)(e.lo.x+(w>>1)+1),h);
    }
}
/* What stands on a block without a house: the big wheel turns once in 40 seconds. */
#define SPOKES 12
static void Tall(const Cell *q, CityU32 clock)
{
    static const CityU8 cabins[4]={RED,LIGHT,GLASS2,LIGHT}; Edge e; CityU16 i,far=(CityU16)(q->depth>78400L),a; CityI16 x[SPOKES+1],y[SPOKES+1],cx,cy,u,wide=cs;
    e.s=q->m; Level(q->up); Uprights(&e,1); if(!e.k) return;
    if(q->lot->wall!=WHEEL) { Landmark(&e,q->lot->wall,cs,far); return; }
    cx=e.lo.x; cy=ROW(e.k,UP(48)); u=(CityI16)(HIGH(MUL(38,e.k)*2)+1); if(wide<0) wide=(CityI16)-wide;
    for(i=0,a=(CityU16)((clock>>2)&1023);i<SPOKES;i++,a=(CityU16)(a+1024/SPOKES)) {
        x[i]=(CityI16)(cx+HIGH(MUL(MUL(CitySine(a),wide)>>8,e.k)*5>>1)); y[i]=(CityI16)(cy-HIGH(MUL(CitySine((CityU16)(a+256)),e.k)*5>>1));
    }
    x[SPOKES]=x[0]; y[SPOKES]=y[0];
    LINES_ON; Color(far ? GLASS : mood==STREET_NIGHT ? LIGHT : BRICK2); for(i=0;i<SPOKES;i++) Line(x[i],y[i],x[i+1],y[i+1]);
    if(!far) { Color(STONE); for(i=0;i<SPOKES/2;i++) Line(x[i],y[i],x[i+SPOKES/2],y[i+SPOKES/2]); }
    Color(far ? GLASS : STONE2); a=(CityU16)HIGH(MUL(MUL(200,wide)>>8,e.k)*2); Line(cx,cy,(CityI16)(cx-(CityI16)a),e.lo.y); Line(cx,cy,(CityI16)(cx+(CityI16)a),e.lo.y); LINES_OFF;
    for(i=0;i<SPOKES;i++) { Color(far ? GLASS : cabins[i&3]); Rect((CityI16)(x[i]-(u>>1)),y[i],(CityI16)(x[i]+u-(u>>1)),(CityI16)(y[i]+u)); }
}
static void Shadow(const Cell *q)
{
    Edge e[6]; const Edge *c=q->corner; CityI16 h=(CityI16)(q->lot->foot ? q->lot->foot : q->lot->h),x=(CityI16)(h>>1),z; CityI32 ax,az;
    if(x>34) x=34;                            /* not over the whole street */
    z=(CityI16)(x>>2);
    ax=MUL(x,cs)-MUL(z,sn); az=MUL(x,sn)+MUL(z,cs);
    e[0]=c[0]; e[1]=c[1]; e[5]=c[3];
    e[2].s.x=c[1].s.x+ax; e[2].s.z=c[1].s.z+az; e[3].s.x=c[2].s.x+ax; e[3].s.z=c[2].s.z+az;
    e[4].s.x=c[3].s.x+ax; e[4].s.z=c[3].s.z+az;
    Uprights(&e[2],3); if(streetMany && q->depth<RICH) Lit(1); else Dim();
    if(streetMany ? q->depth<RICH : dim>1 && q->depth<RICH) {      /* its edge is soft: around it half shade, or every fourth pixel only */
        Edge o[6]; CityI32 bx=MUL(4,cs)-MUL(2,sn),bz=MUL(4,sn)+MUL(2,cs),dx=MUL(4,cs)+MUL(2,sn),dz=MUL(4,sn)-MUL(2,cs);
        o[0]=c[0]; o[1]=c[1]; o[5]=c[3]; o[2].s.x=e[2].s.x+dx; o[2].s.z=e[2].s.z+dz; o[3].s.x=e[3].s.x+bx; o[3].s.z=e[3].s.z+bz; o[4].s.x=e[4].s.x+bx; o[4].s.z=e[4].s.z+bz;
        Uprights(&o[2],3); if(streetMany) { Ground(o,6,LIT); Undim(); Dim(); } else { Put(GE10,0x44114411UL); Put(GE11,0x44114411UL); Ground(o,6,SHADE); Put(GE10,CHECKER); Put(GE11,CHECKER); }
    }
    Ground(e,6,SHADE); Undim();
}
/* After dark: the light under the lamps, eight corners; around it a soft edge. */
static void Pool(CityI16 x, CityI16 y, CityI16 w, CityI16 h)
{
    FastPoint *p=quad.p; CityI16 u=(CityI16)((w>>1)-(w>>4)),v=(CityI16)((h>>1)-(h>>4));
    p[0].x=(CityI16)(x-w); p[0].y=(CityI16)(y+v); p[1].x=(CityI16)(x-u); p[1].y=(CityI16)(y+h); p[2].x=(CityI16)(x+u); p[2].y=(CityI16)(y+h); p[3].x=(CityI16)(x+w); p[3].y=(CityI16)(y+v);
    p[4].x=(CityI16)(x+w); p[4].y=(CityI16)(y-v); p[5].x=(CityI16)(x+u); p[5].y=(CityI16)(y-h); p[6].x=(CityI16)(x-u); p[6].y=(CityI16)(y-h); p[7].x=(CityI16)(x-w); p[7].y=(CityI16)(y-v); Fill(8,lastColor);
}
static void Lights(CityU16 n)
{
    CityU16 i,j,k;
    if(!(soft&ART_SHADE)) return;
    for(k=(CityU16)(soft&ART_SOFT ? 0 : 1);k<2;k++) {
        Lit((CityU16)!k);
        for(i=0;i<n;i++) if(streetLine[i]->things&12) for(j=0;j<2;j++) if(streetLine[i]->things&(4<<j)) {
            const Edge *e=&streetLine[i]->lamp[j]; CityI16 a=HIGH(MUL(40,e->k)*2),x,w,h; if(a<(k ? 3 : 8)) continue;
            x=(CityI16)(((j ? cs<0 : cs>0) ? a : -a)+e->lo.x); w=(CityI16)(a+(a>>1)); h=(CityI16)((a>>2)+(a>>4)); if(k && streetMany) { w=(CityI16)(w-(w>>2)); h=(CityI16)(h-(h>>2)); } if(!k) { w=(CityI16)(w+(w>>2)); h=(CityI16)(h+(h>>2)+1); }
            if(x+w>0 && x-w<CITY_WIDTH) Pool(x,e->lo.y,w,h);
        }
        Undim();
    }
}
/* The headlights of the own car at m: on everything that is already in the picture, so before the car itself. Points
 * on the ground: units to the left or right, units ahead of the middle of the car. */
static void Beam(const Car *car, const Spot *m)
{
    static const CityI16 far[3][8][2]={ {{-8,10},{8,10},{32,58},{42,104},{30,156},{-22,146},{-34,98},{-26,54}},{{-5,10},{5,10},{25,56},{34,102},{23,146},{-17,136},{-27,94},{-20,52}},
        {{-5,10},{5,10},{19,48},{24,84},{15,114},{-9,108},{-18,78},{-14,45}} };      /* the last with many colours: brighter near the car */
    Edge e[8]; CityU16 i,k,turn=(CityU16)(((car->heading-car->view)>>8)&1023); CityI16 s=CitySine(turn),c=CitySine((CityU16)(turn+256));
    if(!(soft&ART_SHADE)) return;
    for(k=(CityU16)(soft&ART_SOFT ? 0 : 1);k<2;k++) {
        for(i=0;i<8;i++) { const CityI16 *p=far[k && streetMany ? 2 : k][i]; e[i].s.x=m->x+MUL(p[0],c)+MUL(p[1],s); e[i].s.z=m->z+MUL(p[1],c)-MUL(p[0],s); }
        Uprights(e,8); Lit((CityU16)!k); Ground(e,8,LIT); Undim();
    }
}
/* ---- the other cars ---- */
/* Hangs every other car on the block at whose turn it is drawn: after everything
 * behind it, before everything that can stand in front of it. */
static void Traffic(const Car *car, CityU16 cull, CityI32 cx, CityI32 cz, CityU16 angle, CityU16 n)
{
    CityU16 i,j,way,yaw; CityI32 x,z,clear=(car->foot ? 24*16L : CarKind(car->type)->back-CarKind(car->type)->front-16)*16L; CityI16 px,pz,along,across,*last; const CarType *t;
    if(Without(PART_CARS) || !n) return;
    for(i=0;i<OTHERS;i++) {
        Cell *best=0; CityU16 after=1; const Fallen *f=0;
        if(i<TRAFFIC) { if(car->traffic[i].column==NOWHERE) continue; yaw=TrafficPlace(car,i,&x,&z); }
        else if(i<TRAFFIC+PARKED) {
            const Parked *p=&car->parked[i-TRAFFIC]; if(p->type==NO_CAR) continue;
            x=p->x; z=p->z; yaw=p->heading;
        } else {
            f=&car->fallen[i-TRAFFIC-PARKED]; if(!f->state) continue;
            x=(CityI32)f->x<<4; z=(CityI32)f->z<<4; yaw=f->turn;
        }
        /* beside a street along z or along x? */
        along=(CityI16)(((CityU16)((CityU32)x>>1)&0x3FFF)-0x2000); across=(CityI16)(((CityU16)((CityU32)z>>1)&0x3FFF)-0x2000);
        if(along<0) along=(CityI16)-along;    /* the farther from the middle of a street, the greater */
        if(across<0) across=(CityI16)-across;
        way=0; if(across<along) way=256;
        /* The town is 65536 sixteenths wide: 16 bits go the short way around it. */
        px=(CityI16)(CityU16)((CityU32)(x-cx)>>4); pz=(CityI16)(CityU16)((CityU32)(z-cz)>>4); if(px>SIGHT*16 || px<-SIGHT*16 || pz>SIGHT*16 || pz<-SIGHT*16) continue;
        other[i].s.z=(MUL(px,sn)+MUL(pz,cs))>>4; if(other[i].s.z<6*256L) continue;
        other[i].s.x=(MUL(px,cs)-MUL(pz,sn))>>4;
        x=other[i].s.x<0 ? -other[i].s.x : other[i].s.x; if(x-20*256L>(other[i].s.z+18*256L)*41/64) continue;
        yaw=(CityU16)((yaw-angle)&1023); other[i].yaw=yaw; other[i].up=(CityI16)(CityHeight(px*16L+cx,pz*16L+cz)-under); Level(other[i].up);
        if(f) {
            CityU16 number=ManNumber(cityTown+(f->man&~1U)); if(other[i].s.z<16*256L) continue;
            other[i].type=(CityU8)(CAR_TYPES+ManKind(number,f->man&1)+(f->state==FALLEN_WALKS ? 3 : 0)); other[i].paint=(CityU8)ManClothes(number,f->man&1); other[i].up=(CityI16)(other[i].up+(f->up>>1)); Level(other[i].up);
        } else if(i<TRAFFIC) { other[i].type=(CityU8)CarTraffic(i); other[i].paint=(CityU8)CarCoat(i); }
        else { other[i].type=car->parked[i-TRAFFIC].type; other[i].paint=car->parked[i-TRAFFIC].paint; }
        t=CarKind(f ? CAR_SALOON : other[i].type);
        if(f) { }
        else if(other[i].s.z<clear) {         /* between the camera and the player: left out */
            CityI16 a=CitySine(yaw),b=CitySine((CityU16)(yaw+256)); if(a<0) a=(CityI16)-a;
            if(b<0) b=(CityI16)-b;
            if(x<((MUL(t->wide+4,b)+MUL(t->front+6,a))>>4)+256) continue;
            if(other[i].s.z+((MUL(t->front+6,b)+MUL(t->wide+4,a))>>4)<20*256L) continue;       /* nearly passed */
        } else if(cull) {
            Edge e; CityI16 u; e.s=other[i].s; Uprights(&e,1);
            x=other[i].s.z-t->front*16L; if(x<16*256L) x=16*256L;                  /* as large as its nearest corner */
            u=(CityI16)(HIGH(MUL((t->front>>1)+12,SCALE(x))*2)+3);
            if(Hidden((CityI16)(e.lo.x-u),(CityI16)(e.lo.x+u),(CityI16)(e.lo.y-u),(CityI16)(e.lo.y+u))) continue;
        }
        /* The wall toward the car parts the block into two sides. With the camera on the
         * side of the car it is drawn after the block, otherwise before it. */
        for(j=0;j<n;j++) {
            Cell *q=streetLine[j]; CityI16 camera;
            along=(CityI16)(way ? px-q->x : pz-q->z); across=(CityI16)(way ? pz-q->z : px-q->x);
            if(along>64*16 || along<-64*16 || across>100*16 || across<-100*16) continue;
            camera=way ? q->z : q->x;
            if(across<0) across=(CityI16)-across; else camera=(CityI16)-camera;
            if(across>WIDE*16) across=WIDE*16;
            if(camera<across) { best=q; after=0; } else if(!best) best=q;
        }
        if(!best) { if(other[i].s.z>60*256L) continue; best=streetLine[0]; }
        for(last=&best->cars[after];*last>=0 && other[*last].s.z>other[i].s.z;last=&other[*last].next) { }
        other[i].next=*last; *last=(CityI16)i;
    }
}
static void TurnAll(CityI16 low)
{
    TurnGrid(); nearK=SCALE(NEARROAD);
    uneven=(CityU16)low;
    if(!Without(PART_MARKS)) { TurnMarks(); TurnWear(); }
    if(!Without(PART_SLABS)) TurnSlabs();
}
StreetFar streetFar={TurnAll,Plot,Streets,Lay,Slabs,Shadow,Marks,Shore,Shades,Tall,Lights,Beam,TrafficPlace,CarKind,CarTraffic,CarCoat,Traffic};
