/* What all pictures are made of: colours, rectangles, polygons on the ground. Behind street.c in the
 * program, so that ground.c, too, reaches it with short calls. */
#include "cell.h"
#include "mq.h"
struct Tint tint[COLORS+2]; CityU16 lastColor,soft,baseRow,dim,roadRow=0,artRow[3];
FastPoly quad;
/* After waiting for the chip. */
void Room(void) { MQRoom(); trap.room=mqFree; }

#ifdef CITY_PALM
/* Both colour registers at once. The memory of the Palm is slow: few accesses count. */
__asm__("
    .text
    .even
    .globl NewColor
NewColor:
    movew  %sp@(4),%d0
    movew  %d0,lastColor@END.w(%a5)
    lslw   #3,%d0
    lea    streetTrap@END.w(%a5),%a1
    subqw  #2,%a1@(24)
    bcss   Ncl_wait
Ncl_send:
    lea    tint@END.w(%a5),%a0
    addaw  %d0,%a0
    lea    0x1F040248,%a1
    movel  %a0@+,%a1@+
    movel  %a0@,%a1@
    rts
Ncl_wait:
    exg    %a1,%a6
    bsrw   Trap_room
    exg    %a1,%a6
    bras   Ncl_send
");
#else
void NewColor(CityU16 c)
{
    lastColor=c;
    if(trap.room<2) Room();
    trap.room=(CityU16)(trap.room-2); MQ_W(GE12,tint[c].fore); MQ_W(GE12+2,0); MQ_W(GE13,tint[c].back); MQ_W(GE13+2,0);
}
#endif
#ifdef CITY_PALM
__asm__("
    .text
    .even
    .globl Rect
Rect:
    movew  %sp@(4),%d0
    bpls   Rct_a
    clrw   %d0
Rct_a:
    movew  %sp@(8),%d1
    cmpiw  #160,%d1
    bles   Rct_b
    movew  #160,%d1
Rct_b:
    subw   %d0,%d1
    bles   Rct_end
    lslw   #8,%d0
    swap   %d0
    lslw   #8,%d1
    swap   %d1
    movew  %sp@(6),%d0
    bpls   Rct_c
    clrw   %d0
Rct_c:
    movew  %sp@(10),%d1
    cmpiw  #160,%d1
    bles   Rct_d
    movew  #160,%d1
Rct_d:
    subw   %d0,%d1
    bles   Rct_end
    lslw   #8,%d0
    lslw   #8,%d1
    lea    streetTrap@END.w(%a5),%a1
    subqw  #2,%a1@(24)
    bmis   Rct_wait
Rct_send:
    lea    0x1F040204,%a0
    movel  %d1,%a0@+
    movel  %d0,%a0@
Rct_end:
    rts
Rct_wait:
    tstl   %a1@(60)
    beqs   Rct_full
    subqw  #2,%a1@(68)
    bpls   Rct_phase
Rct_full:
    exg    %a1,%a6
    bsrw   Trap_room
    exg    %a1,%a6
    tstl   %a1@(60)
    beqs   Rct_send
Rct_phase:
    lea    0x1F040204,%a0
    movel  %d1,%a0@+
    movel  %d0,%d1
    andil  #0x07000700,%d1
    lsrl   #3,%d1
    orl    %d1,%d0
    movel  %d0,%a0@
    rts
");
#else
void Rect(CityI16 x0, CityI16 y0, CityI16 x1, CityI16 y1)
{
    if(x0<0) x0=0;
    if(y0<0) y0=0;
    if(x1>CITY_WIDTH) x1=CITY_WIDTH;
    if(y1>CITY_HEIGHT) y1=CITY_HEIGHT;
    x1=(CityI16)(x1-x0); y1=(CityI16)(y1-y0);
    if(x1<=0 || y1<=0) return;
    if(trap.room<2) Room();
    trap.room=(CityU16)(trap.room-2);
    MQ_W(GE01,(CityU16)x1<<8); MQ_W(GE01+2,(CityU16)y1<<8);
    MQ_W(GE02,((CityU16)x0<<8)|(trap.phase ? (x0&7)<<5 : 0)); MQ_W(GE02+2,((CityU16)y0<<8)|(trap.phase ? (y0&7)<<5 : 0));
}
#endif
#ifdef CITY_PALM
__asm__("
    .text
    .even
    .globl StreetUpright
StreetUpright:
    movel  %d3,%sp@-
    moveal %sp@(8),%a0
    movew  %sp@(12),%d3
    moveal %sp@(14),%a1
    subqw  #1,%d3
Tup_next:
    movel  %a0@(4),%d0
    cmpil  #4096,%d0
    blts   Tup_behind
    lsrl   #6,%d0
    andiw  #0xFFFE,%d0
    movew  %a1@(0,%d0:w),%d1
    movew  %d1,%a0@(16)
    movel  %a0@,%d0
    asrl   #5,%d0
    muls   %d1,%d0
    addl   %d0,%d0
    swap   %d0
    addiw  #80,%d0
    movew  %d0,%a0@(8)
    movew  %d0,%a0@(12)
    muls   streetUp@END.w(%a5),%d1
    addl   %d1,%d1
    swap   %d1
    addw   streetHorizon@END.w(%a5),%d1
    movew  %d1,%a0@(10)
Tup_step:
    lea    %a0@(18),%a0
    dbra   %d3,Tup_next
    movel  %sp@+,%d3
    rts
Tup_behind:
    clrw   %a0@(16)
    bras   Tup_step
");
#else
void Uprights(Edge *e, CityI16 n)
{
    for(;n;n--,e++) {
        if(e->s.z<NEARZ) { e->k=0; continue; }
        e->k=SCALE(e->s.z);
        e->lo.x=e->hi.x=(CityI16)(CITY_WIDTH/2+HIGH(MUL(e->s.x>>5,e->k)*2)); e->lo.y=ROW(e->k,UP(0));
    }
}
#endif
void Move(Spot *to, const Spot *from, CityI16 x, CityI16 z)
{
    to->x=from->x+MUL(x,cs)-MUL(z,sn); to->z=from->z+MUL(x,sn)+MUL(z,cs);
}
/* Every row is a rectangle of its own: patterns need their phase. */
void Phased(void)
{
    if(!(soft&ART_ANCHOR)) { TrapPoly(&trap,&quad); return; }
    PHASE_ON; TrapPoly(&trap,&quad); PHASE_OFF;
}
void Fill(CityU8 n, CityU16 color)
{
    quad.n=n; if(dim==1) { TrapPoly(&trap,&quad); return; }
    Color(color); if((color>=16 && soft && tint[color].fore!=tint[color].back) || dim) Phased(); else TrapPoly(&trap,&quad);
}
/* A rectangle in any colour, mixed ones too. */
void Area(CityI16 x0, CityI16 y0, CityI16 x1, CityI16 y1)
{
    if((!dim && tint[lastColor].fore==tint[lastColor].back) || dim==1 || !(soft&ART_ANCHOR)) { Rect(x0,y0,x1,y1); return; }
    PHASE_ON; Rect(x0,y0,x1,y1); PHASE_OFF;
}
/* Between these and Undim everything that is drawn changes the pixels that are there. Dots: every second one becomes
 * dark. Lit: all, or for a soft edge every second one, get the bit SHADED, twice makes no difference; the colour of a
 * polygon does not matter then. Dim is a
 * shadow: this bit by day; after dark it means light, and shadows are dots, as where the chip cannot do the other. */
void Dots(void) { dim=(CityU16)(soft&ART_DIM); if(dim) { Color(DARK); Put(GE00,GE_DIM); } else Color(SHADE); }
void Lit(CityU16 edge)
{
    if(streetMany) { dim=1; tint[LIT].fore=(CityU16)(edge ? 0x2020 : 0x3030); NewColor(LIT); Put(GE00,GE_SHADE); return; }      /* a real half shade */
    dim=(CityU16)(edge ? 2 : 1); tint[LIT].fore=(SHADED<<8)|SHADED; NewColor(LIT); if(edge) Put(GE00,GE_SOFT); else Put(GE00,GE_SHADE);
}
void Dim(void) { if((soft&ART_SHADE) && mood!=STREET_NIGHT) Lit(0); else if(streetMany) Color(SHADE); else Dots(); }
void Undim(void) { if(dim) Put(GE00,GE_MIX); dim=0; }
/* Corners of a square around a spot, in the order of the ground plan. The offsets of
 * the usual sizes are made once a picture. */
void Turn(Turned *t, CityI16 w) { CityI32 a=MUL(w,cs),b=MUL(w,sn); t->d=a+b; t->e=a-b; }
/* The offsets are used by the assembly. */
#ifndef CITY_PALM
void Square(Edge *c, const Spot *m, const Turned *t, Bounds *b)
{
    CityI32 d=t->d,e=t->e,x=m->x,z=m->z; CityU16 i;
    c[0].s.x=x-e; c[0].s.z=z-d; c[1].s.x=x+d; c[1].s.z=z-e; c[2].s.x=x+e; c[2].s.z=z+d; c[3].s.x=x-d; c[3].s.z=z+e;
    Uprights(c,4); b->x0=b->k0=32767; b->x1=-32767; b->k1=b->behind=0;
    for(i=0;i<4;i++,c++) {
        if(!c->k) { b->behind=1; continue; }
        if(c->k<b->k0) b->k0=c->k;
        if(c->k>b->k1) b->k1=c->k;
        if(c->lo.x<b->x0) b->x0=c->lo.x;
        if(c->lo.x>b->x1) b->x1=c->lo.x;
    }
}
#endif
void Heights(Edge *c, CityI16 n, CityI16 foot, CityI16 top)
{
    CityI16 f=UP(foot),t=UP(top);
    for(;n;n--,c++) if(c->k) { if(foot) c->lo.y=ROW(c->k,f); c->hi.y=ROW(c->k,t); }
}
/* Where the way from a (behind) to b (in front) crosses the near plane. */
void Cut(Edge *out, const Edge *a, const Edge *b)
{
    CityI16 n=(CityI16)((NEARZ-a->s.z)>>4),d=(CityI16)((b->s.z-a->s.z)>>4);
    if(d<1) d=1;
    out->s.x=a->s.x+(CityI32)(CityI16)(MUL((b->s.x-a->s.x)>>4,n)/d)*16; out->s.z=NEARZ;
    Uprights(out,1);
}
/* A polygon on the ground or "raised" eighths of a unit above it, clipped if necessary. */
CityI16 raised;
static void Flat(CityU16 i, const Edge *e)
{
    quad.p[i]=e->lo; if(raised) quad.p[i].y=(CityI16)(quad.p[i].y-HIGH(MUL(raised,e->k)*2));
}
void Ground(const Edge *c, CityU8 n, CityU16 color)
{
    CityU16 i,m=0,behind=0; Edge e; const Edge *a,*b; FastPoint *p;
    if(!raised) {                             /* mostly nothing has to be cut */
        for(a=c,p=quad.p,i=n;i && a->k;i--,a++) *p++=a->lo;
        if(!i) { Fill(n,dim ? lastColor : color); return; }
    }
    if(raised) { for(i=0;i<n;i++) if(c[i].k) Flat(i,&c[i]); else behind++; }
    else for(i=0;i<n;i++) if(c[i].k) quad.p[i]=c[i].lo; else behind++;
    if(behind==n) return;
    if(behind) for(i=0;i<n;i++) {
        a=&c[i]; b=&c[i+1<n ? i+1 : 0];
        if(a->k) Flat(m++,a);
        if(!a->k && b->k) { Cut(&e,a,b); Flat(m++,&e); } else if(a->k && !b->k) { Cut(&e,b,a); Flat(m++,&e); }
    } else m=n;
    Fill((CityU8)m,dim ? lastColor : color);
}
/* The same for a roof: every corner has its own height. */
void Slope(const Edge *const *c, const CityI16 *h, CityU8 n, CityU16 color)
{
    CityU16 i,j,m=0; Edge e; const Edge *a,*b; CityI16 t;
    for(i=0;i<n;i++) {
        j=(CityU16)(i+1<n ? i+1 : 0); a=c[i]; b=c[j];
        if(a->k) { quad.p[m].x=a->lo.x; quad.p[m++].y=ROW(a->k,streetUp-h[i]); }
        if((a->k!=0)==(b->k!=0)) continue;
        if(a->k) { Cut(&e,b,a); t=(CityI16)(streetUp-h[j]+(CityI32)(h[j]-h[i])*((NEARZ-b->s.z)>>4)/((a->s.z-b->s.z)>>4)); }
        else { Cut(&e,a,b); t=(CityI16)(streetUp-h[i]+(CityI32)(h[i]-h[j])*((NEARZ-a->s.z)>>4)/((b->s.z-a->s.z)>>4)); }
        quad.p[m].x=e.lo.x; quad.p[m++].y=ROW(e.k,t);
    }
    if(m>2) Fill((CityU8)m,color);
}

/* A picture from a page of art.c, w by h pixels. */
void Sprite(CityU16 kind, CityU16 sx, CityU16 sy, CityI16 x, CityI16 y, CityI16 w, CityI16 h)
{
    CityU16 at;
    if(x<0) { sx=(CityU16)(sx-x); w=(CityI16)(w+x); x=0; }
    if(y<0) { sy=(CityU16)(sy-y); h=(CityI16)(h+y); y=0; }
    if(x+w>CITY_WIDTH) w=(CityI16)(CITY_WIDTH-x);
    if(y+h>CITY_HEIGHT) h=(CityI16)(CITY_HEIGHT-y);
    if(w<=0 || h<=0) return;
    sy=(CityU16)(artRow[kind]+sy); at=(CityU16)(baseRow+y);
    if(trap.room<7) Room();
    Put(GE0B,0UL); Put(GE00,GE_SPRITE);
    trap.room=(CityU16)(trap.room-3);
    MQ_W(GE03,sx<<8); MQ_W(GE03+2,SWAPPED(sy)); MQ_W(GE01,(CityU16)w<<8); MQ_W(GE01+2,(CityU16)h<<8);
    MQ_W(GE02,(CityU16)x<<8); MQ_W(GE02+2,SWAPPED(at));
    Put(GE0B,mqBase); Put(GE00,GE_MIX);
}
/* Height at x, z of a block, units from its middle; the middle itself is "up". */
CityI16 Lie(const Cell *q, CityI16 x, CityI16 z)
{
    CityI16 u,v,a,b;
    if(q->flat) return q->up;
    u=(CityI16)((x+LOT)*3); v=(CityI16)((z+LOT)*3); u=u<0 ? 0 : u>264 ? 264 : u; v=v<0 ? 0 : v>264 ? 264 : v;      /* of 264 */
    a=(CityI16)(q->h[0]+DIV(MUL(q->h[1]-q->h[0],u),264)); b=(CityI16)(q->h[3]+DIV(MUL(q->h[2]-q->h[3],u),264));
    return (CityI16)(a+DIV(MUL(b-a,v),264));
}
