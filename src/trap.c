#include "trap.h"
static CityU16 inverse[256];
void TrapInit(Trap *t)
{
    CityU16 i;
    for(i=3;i<256;i++) inverse[i]=(CityU16)(65536UL/i);
    t->inverse=inverse; t->phase=0;
}
CityI32 TrapSlope(CityI16 dx, CityI16 dy)
{
    CityU16 m,q; CityU32 v;
    if(!dx) return 0;
    if(dy<3) return dy==1 ? (CityI32)dx*65536 : (CityI32)dx*32768;
    m=(CityU16)(dx<0 ? -dx : dx);
    if(dy<256 && m<128) return (CityI32)dx*(CityI16)inverse[dy]; q=(CityU16)(m/(CityU16)dy); m=(CityU16)(m-q*dy);
    v=((CityU32)q<<16)+((CityU32)m<<16)/(CityU16)dy;
    return dx<0 ? -(CityI32)v : (CityI32)v;
}
#ifdef CITY_PALM
/* Rows (Tin inside the screen, Tcl clipped): d0 d1 edges, d2 d3 steps, d4 row << 8,
 * a4 last row, a1 first row of the open rectangle, a2 a3 its left and right side,
 * a0 = GE01, a6 = the Trap. A5 is not touched. Writing the long at GE01+4 (GE02)
 * starts the fill. */
__asm__("
    .text
    .even
    .globl TrapPoly
TrapPoly:
    moveml %d3-%d7/%a2-%a4/%a6,%sp@-
    moveal %sp@(40),%a6
    moveal %sp@(44),%a0
    moveq  #0,%d4
    clrw   %d7
    moveb  %a0@(1),%d7
    addql  #2,%a0
    movel  %a0,%a6@(28)
    moveal %a0,%a2
    movew  %a0@+,%d0
    movew  %d0,%d1
    movew  %a0@+,%d2
    movew  %d2,%d3
    subqw  #2,%d7
Tpo_box:
    movew  %a0@+,%d5
    cmpw   %d0,%d5
    bges   Tpo_b1
    movew  %d5,%d0
    bras   Tpo_b2
Tpo_b1:
    cmpw   %d1,%d5
    bles   Tpo_b2
    movew  %d5,%d1
Tpo_b2:
    movew  %a0@+,%d5
    cmpw   %d2,%d5
    bges   Tpo_b3
    movew  %d5,%d2
    lea    %a0@(-4),%a2
    bras   Tpo_b4
Tpo_b3:
    cmpw   %d3,%d5
    bles   Tpo_b4
    movew  %d5,%d3
Tpo_b4:
    dbra   %d7,Tpo_box
    movel  %a0,%a6@(32)
    movew  #160,%d5
    cmpw   %d5,%d2
    bgew   Tpo_end
    cmpw   %d5,%d0
    bgew   Tpo_end
    tstw   %d1
    blew   Tpo_end
    tstw   %d3
    blew   Tpo_end
    cmpw   %d2,%d3
    beqw   Tpo_end
    clrw   %d6
    tstw   %d0
    bmis   Tpo_in
    cmpw   %d5,%d1
    bgts   Tpo_in
    moveq  #1,%d6
Tpo_in:
    movew  %d6,%a6@(52)
    movew  %d2,%d4
    bpls   Tpo_y
    clrw   %d4
Tpo_y:
    cmpw   %d5,%d3
    bles   Tpo_l
    movew  %d5,%d3
Tpo_l:
    movew  %d3,%a6@(50)
    movel  %a2,%a6@(36)
    movel  %a2,%a6@(40)
    bsrw   Tpo_left
    bsrw   Tpo_right
Tpo_loop:
    moveq  #0,%d5
    movew  %a6@(44),%d5
    cmpw   %a6@(46),%d5
    bles   Tpo_s1
    movew  %a6@(46),%d5
Tpo_s1:
    cmpw   %a6@(50),%d5
    bles   Tpo_s2
    movew  %a6@(50),%d5
Tpo_s2:
    movew  %d5,%a6@(48)
    movel  %a6@(8),%d0
    orl    %a6@(12),%d0
    beqw   Tpo_rect
    lslw   #8,%d4
    lslw   #8,%d5
    moveal %d5,%a4
    tstw   %a6@(52)
    beqs   Tpo_clip
    bsrw   Tin
    braw   Tpo_next
Tpo_clip:
    bsrw   Tcl
Tpo_next:
    movew  %a6@(48),%d4
    cmpw   %a6@(50),%d4
    bges   Tpo_end
    cmpw   %a6@(44),%d4
    blts   Tpo_n1
    bsrw   Tpo_left
Tpo_n1:
    cmpw   %a6@(46),%d4
    blts   Tpo_loop
    bsrw   Tpo_right
    bras   Tpo_loop
Tpo_end:
    moveml %sp@+,%d3-%d7/%a2-%a4/%a6
    rts

Tpo_rect:
    tstw   %a6@(52)
    beqs   Tpo_r1
    clrw   %d0
    moveb  %a6@,%d0
    clrw   %d1
    moveb  %a6@(4),%d1
    bras   Tpo_r3
Tpo_r1:
    movew  %a6@,%d0
    bpls   Tpo_r2
    clrw   %d0
Tpo_r2:
    movew  %a6@(4),%d1
    cmpiw  #160,%d1
    bles   Tpo_r3
    movew  #160,%d1
Tpo_r3:
    subw   %d0,%d1
    bles   Tpo_next
    subqw  #2,%a6@(24)
    bpls   Tpo_r4
    tstl   %a6@(60)
    beqs   Tpo_full
    subqw  #2,%a6@(68)
    bpls   Tpo_phase
    bsrw   Trap_room
Tpo_phase:
    lea    0x1F040204,%a0
    subw   %d4,%d5
    lslw   #8,%d1
    movew  %d1,%a0@
    lslw   #8,%d5
    movew  %d5,%a0@(2)
    movew  %d0,%d1
    andiw  #7,%d1
    lslw   #5,%d1
    lslw   #8,%d0
    orw    %d1,%d0
    movew  %d0,%a0@(4)
    movew  %d4,%d1
    andiw  #7,%d1
    lslw   #5,%d1
    lslw   #8,%d4
    orw    %d1,%d4
    movew  %d4,%a0@(6)
    braw   Tpo_next
Tpo_full:
    bsrw   Trap_room
Tpo_r4:
    lea    0x1F040204,%a0
    subw   %d4,%d5
    lslw   #8,%d1
    movew  %d1,%a0@
    lslw   #8,%d5
    movew  %d5,%a0@(2)
    lslw   #8,%d0
    movew  %d0,%a0@(4)
    lslw   #8,%d4
    movew  %d4,%a0@(6)
    braw   Tpo_next

Tpo_left:
    moveal %a6@(36),%a2
Tpo_l1:
    moveal %a2,%a3
    addql  #4,%a2
    cmpal  %a6@(32),%a2
    bnes   Tpo_l2
    moveal %a6@(28),%a2
Tpo_l2:
    movew  %a2@(2),%d5
    cmpw   %d4,%d5
    bles   Tpo_l1
    movel  %a2,%a6@(36)
    movew  %d5,%a6@(44)
    bsrs   Tpo_edge
    movel  %d0,%a6@
    movel  %d2,%a6@(8)
    rts
Tpo_right:
    moveal %a6@(40),%a2
Tpo_t1:
    moveal %a2,%a3
    cmpal  %a6@(28),%a2
    bnes   Tpo_t2
    moveal %a6@(32),%a2
Tpo_t2:
    subql  #4,%a2
    movew  %a2@(2),%d5
    cmpw   %d4,%d5
    bles   Tpo_t1
    movel  %a2,%a6@(40)
    movew  %d5,%a6@(46)
    bsrs   Tpo_edge
    movel  %d0,%a6@(4)
    movel  %d2,%a6@(12)
    rts

Tpo_edge:
    movew  %a3@,%d0
    swap   %d0
    movew  #0xFC00,%d0
    moveq  #0,%d2
    movew  %a2@,%d2
    subw   %a3@,%d2
    beqs   Tpo_e4
    subw   %a3@(2),%d5
    cmpiw  #256,%d5
    bccs   Tpo_far
    addw   %d5,%d5
    cmpiw  #6,%d5
    bcss   Tpo_near
    movew  %d2,%d6
    bpls   Tpo_e1
    negw   %d6
Tpo_e1:
    cmpiw  #128,%d6
    bccs   Tpo_long
    moveal %a6@(56),%a0
    muls   %a0@(0,%d5:w),%d2
Tpo_e2:
    movew  %d4,%d5
    subw   %a3@(2),%d5
    beqs   Tpo_e4
    movel  %d2,%d1
    swap   %d1
    muls   %d5,%d1
    swap   %d1
    clrw   %d1
    addl   %d1,%d0
    movew  %d2,%d1
    mulu   %d5,%d1
    addl   %d1,%d0
Tpo_e4:
    tstw   %a6@(52)
    beqs   Tpo_e5
    lsll   #8,%d0
    lsll   #8,%d2
Tpo_e5:
    rts
Tpo_near:
    swap   %d2
    clrw   %d2
    subqw  #2,%d5
    beqs   Tpo_e2
    asrl   #1,%d2
    bras   Tpo_e2
Tpo_long:
    lsrw   #1,%d5
Tpo_far:
    movew  %d2,%d6
    bpls   Tpo_f1
    negw   %d2
Tpo_f1:
    divu   %d5,%d2
    moveq  #0,%d1
    movew  %d2,%d1
    clrw   %d2
    divu   %d5,%d2
    swap   %d1
    movew  %d2,%d1
    movel  %d1,%d2
    tstw   %d6
    bpls   Tpo_e2
    negl   %d2
    bras   Tpo_e2

Tin:
    moveml %a6@,%d0-%d3
    movel  #0xFF000000,%d5
    lea    0x1F040204,%a0
    movel  %d0,%d6
    andl   %d5,%d6
    movel  %d1,%d7
    andl   %d5,%d7
    bras   Tin_open
Tin_same:
    addl   %d2,%d0
    addl   %d3,%d1
    addw   #256,%d4
    cmpw   %a4,%d4
    beqs   Tin_flush
    movel  %d0,%d6
    andl   %d5,%d6
    movel  %d1,%d7
    andl   %d5,%d7
    cmpl   %a2,%d6
    bnes   Tin_flush
    cmpl   %a3,%d7
    beqs   Tin_same
Tin_flush:
    cmpal  %a2,%a3
    blss   Tin_next
    subqw  #2,%a6@(24)
    bmis   Tin_wait
Tin_send:
    subal  %a2,%a3
    subal  %a1,%a3
    addal  %d4,%a3
    movel  %a3,%a0@
    addal  %a1,%a2
    movel  %a2,%a0@(4)
Tin_next:
    cmpw   %a4,%d4
    beqw   Tin_done
Tin_open:
    moveal %d6,%a2
    moveal %d7,%a3
    moveal %d4,%a1
    bras   Tin_same
Tin_full:
    bsrw   Trap_room
    bras   Tin_send
Tin_wait:
    tstl   %a6@(60)
    beqs   Tin_full
    subqw  #2,%a6@(68)
    bpls   Tin_phase
    bsrw   Trap_room
Tin_phase:
    subal  %a2,%a3
    subal  %a1,%a3
    addal  %d4,%a3
    movel  %a3,%a0@
    addal  %a1,%a2
    movel  %d6,%sp@-
    movel  %a2,%d6
    andil  #0x07000700,%d6
    lsrl   #3,%d6
    addal  %d6,%a2
    movel  %sp@+,%d6
    movel  %a2,%a0@(4)
    bras   Tin_next
Tin_done:
    moveml %d0-%d1,%a6@
    rts

Tcl:
    moveml %a6@,%d0-%d3
    movew  #160,%d5
    lea    0x1F040204,%a0
    braw   Tcl_first
Tcl_same:
    addl   %d2,%d0
    addl   %d3,%d1
    addw   #256,%d4
    cmpw   %a4,%d4
    beqs   Tcl_flush
    movel  %d0,%d6
    swap   %d6
    tstw   %d6
    bpls   Tcl_a
    clrw   %d6
Tcl_a:
    movel  %d1,%d7
    swap   %d7
    cmpw   %d5,%d7
    bles   Tcl_b
    movew  %d5,%d7
Tcl_b:
    cmpw   %a2,%d6
    bnes   Tcl_flush
    cmpw   %a3,%d7
    beqs   Tcl_same
Tcl_flush:
    exg    %d6,%a2
    exg    %d7,%a3
    subw   %d6,%d7
    bles   Tcl_next
    subqw  #2,%a6@(24)
    bmis   Tcl_wait
Tcl_send:
    lslw   #8,%d7
    swap   %d7
    clrw   %d7
    addl   %d4,%d7
    subl   %a1,%d7
    movel  %d7,%a0@
    lslw   #8,%d6
    swap   %d6
    clrw   %d6
    addl   %a1,%d6
    movel  %d6,%a0@(4)
Tcl_next:
    moveal %d4,%a1
    cmpw   %a4,%d4
    bnes   Tcl_same
    moveml %d0-%d1,%a6@
    rts
Tcl_full:
    bsrw   Trap_room
    bras   Tcl_send
Tcl_wait:
    tstl   %a6@(60)
    beqs   Tcl_full
    subqw  #2,%a6@(68)
    bpls   Tcl_phase
    bsrw   Trap_room
Tcl_phase:
    lslw   #8,%d7
    swap   %d7
    clrw   %d7
    addl   %d4,%d7
    subl   %a1,%d7
    movel  %d7,%a0@
    lslw   #8,%d6
    swap   %d6
    clrw   %d6
    addl   %a1,%d6
    movel  %d6,%d7
    andil  #0x07000700,%d7
    lsrl   #3,%d7
    addl   %d7,%d6
    movel  %d6,%a0@(4)
    braw   Tcl_next
Tcl_first:
    movel  %d0,%d6
    swap   %d6
    tstw   %d6
    bpls   Tcl_c
    clrw   %d6
Tcl_c:
    movel  %d1,%d7
    swap   %d7
    cmpw   %d5,%d7
    bles   Tcl_d
    movew  %d5,%d7
Tcl_d:
    moveaw %d6,%a2
    moveaw %d7,%a3
    moveal %d4,%a1
    braw   Tcl_same

    .globl Trap_room
| Waits for the FIFO and takes two places; a6 = the Trap, keeps all other registers.
| While there is a phase the count in left holds and room stays below 0.
Trap_room:
    moveml %d0-%d1,%sp@-
    movel  #200000,%d1
Trm_poll:
    movew  0x1F040004,%d0
    lsrw   #8,%d0
    andiw  #31,%d0
    cmpiw  #8,%d0
    bccs   Trm_ok
    addql  #1,%a6@(64)
    subql  #1,%d1
    bnes   Trm_poll
    movew  #1,%a6@(26)
    moveq  #16,%d0
Trm_ok:
    subqw  #2,%d0
    movew  %d0,%a6@(68)
    tstl   %a6@(60)
    beqs   Trm_end
    moveq  #0,%d0
Trm_end:
    movew  %d0,%a6@(24)
    moveml %sp@+,%d0-%d1
    rts
");
#else
static void Rows(Trap *t)
{
    CityI32 a,b,pa=0,pb=0; CityU32 y=t->y,top=y;
    for(;;) {
        if(t->in) { a=(CityI32)(((unsigned long)t->x[0]>>24)&255); b=(CityI32)(((unsigned long)t->x[1]>>24)&255); }
        else {
            a=t->x[0]>>16; b=t->x[1]>>16;
            if(a<0) a=0;
            if(b>160) b=160;
        }
        if(y==t->y) { pa=a; pb=b; }
        if(y==t->end || a!=pa || b!=pb) {
            if(pb>pa) {
                if(t->room<2) { MQRoom(); t->room=mqFree; }
                t->room-=2;
                MQ_W(GE01,(CityU16)((pb-pa)<<8)); MQ_W(GE01+2,(CityU16)(y-top));
                MQ_W(GE02,(CityU16)(pa<<8|(t->phase ? (pa&7)<<5 : 0))); MQ_W(GE02+2,(CityU16)(top|(t->phase ? (top>>3)&0xE0 : 0)));
            }
            pa=a; pb=b; top=y;
        }
        if(y==t->end) return;
        t->x[0]=(CityI32)((CityU32)t->x[0]+(CityU32)t->step[0]);
        t->x[1]=(CityI32)((CityU32)t->x[1]+(CityU32)t->step[1]);
        y+=256;
    }
}
static void Edge(Trap *t, int side, CityI16 y)
{
    const FastPoint *a,*v=t->at[side];
    do {
        a=v;
        if(side) { if(v==t->first) v=t->last; --v; } else if(++v==t->last) v=t->first;
    } while(v->y<=y);
    t->at[side]=v; t->until[side]=v->y;
    t->step[side]=TrapSlope((CityI16)(v->x-a->x),(CityI16)(v->y-a->y));
    t->x[side]=(CityI32)((CityU32)((CityI32)a->x*65536+TRAP_UP)+(CityU32)t->step[side]*(CityU32)(y-a->y));
    if(t->in) { t->x[side]=(CityI32)((CityU32)t->x[side]<<8); t->step[side]=(CityI32)((CityU32)t->step[side]<<8); }
}
void TrapPoly(Trap *t, const FastPoly *q)
{
    const FastPoint *v=q->p,*top=v; CityI16 min=v->y,max=v->y,left=v->x,right=v->x,y;
    t->first=v; t->last=v+q->n;
    for(;v<t->last;v++) {
        if(v->y<min) { min=v->y; top=v; }
        if(v->y>max) max=v->y;
        if(v->x<left) left=v->x;
        if(v->x>right) right=v->x;
    }
    if(min>=CITY_HEIGHT || max<=0 || min==max || right<=0 || left>=CITY_WIDTH) return;
    t->in=(CityU16)(left>=0 && right<=CITY_WIDTH);
    y=(CityI16)(min<0 ? 0 : min); t->limit=(CityI16)(max>CITY_HEIGHT ? CITY_HEIGHT : max);
    t->at[0]=t->at[1]=top; Edge(t,0,y); Edge(t,1,y);
    for(;;) {
        t->stop=t->until[0]<t->until[1] ? t->until[0] : t->until[1];
        if(t->stop>t->limit) t->stop=t->limit;
        t->y=(CityU32)y<<8; t->end=(CityU32)t->stop<<8;
        Rows(t);
        y=t->stop; if(y>=t->limit) return;
        if(t->until[0]<=y) Edge(t,0,y);
        if(t->until[1]<=y) Edge(t,1,y);
    }
}
#endif
