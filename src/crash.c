#include "bump.h"

/* Cars that bump into each other or into a wall, and people run over. Two rigid bodies, seen from above: they meet at one
 * point and exchange as much momentum there as throws them apart with a third of their speed; what does not go through the
 * middle of a car also turns it. Then the tyres brake it. A car of the traffic keeps its place on the rails of car.c;
 * a Shove says how far beside it stands. When it has come to rest, its driver needs a moment and steers back. */
typedef struct { CityI32 x,z; CityU16 heading; CityI16 vx,vz,spin; const CarType *t; } Solid;
/* 16 / mass, a saloon is 1; and the square of the radius of gyration, (length^2 + width^2) / 12, 1/16 units. */
static const CityU8 light[CAR_TYPES]={16,17,11,16,13,5,5};
static const CityU16 gyration[CAR_TYPES]={11821,11622,13481,14664,15476,33750,32026};
#define SPIN_OWN 1300             /* the own car turns less: the camera has to follow */
#define SPIN_MOST 2400            /* 1/256 of the unit of a heading a tick, 330 degrees a second */
#define SPEED_MOST 7000
/* Speed at r/16 units from the middle of a car that turns: spin * r / 163 (2 pi / 262144 / 16 * 4096). */
#define LEVER 163
#define GRIP 15                   /* what the tyres take a tick, 0.8 g of this world */
#define GRIP_SPIN 36
/* In the second part of the program (front.h): most pictures need nothing of it. No tables in functions. */
static CityI16 Limit(CityI32 v, CityI16 most) FRONT;
static CityI16 Size(CityI16 v) FRONT;
static void Load(const Car *c, CityU16 who, Solid *s) FRONT;
static void Store(Car *c, CityU16 who, const Solid *s) FRONT;
static CityU16 Impulse(Solid *a, CityI16 ca, Solid *b, CityI16 cb, CityI16 nx, CityI16 nz) FRONT;
static Shove *Take(Car *c, CityU16 who) FRONT;
static CityU16 IsDown(const Car *c, CityU16 man) FRONT;
static void ManAt(CityU16 man, CityU16 clock, CityU16 *x, CityU16 *z) FRONT;
static void Throw(Fallen *f, const Solid *s, CityI16 u, CityI16 fast) FRONT;
static CityU16 InWay(const Solid *s, CityU16 x, CityU16 z, CityI16 *u) FRONT;
static void Brake(CityI16 *vx, CityI16 *vz, CityI16 less) FRONT;
static void Slide(Car *c, Shove *v, CityI16 n) FRONT;
static void Start(Car *c, Shove *s) FRONT;
static CityI16 Limit(CityI32 v, CityI16 most) { return (CityI16)(v>most ? most : v<-most ? -most : v); }
static CityI16 Size(CityI16 v) { return (CityI16)(v<0 ? -v : v); }
Shove *CrashFind(const Car *c, CityU16 who)
{
    CityU16 i; const Shove *s=c->shove;
    if(c->loose) for(i=0;i<SHOVES;i++,s++) if(s->state && s->who==who) return (Shove *)s;
    return 0;
}
void CrashDrop(Car *c, CityU16 who) { Shove *s=CrashFind(c,who); if(s) { s->state=SHOVE_NONE; c->loose--; } }
static Shove *Take(Car *c, CityU16 who)       /* a place for it; 0: too many, it stands like a wall */
{
    CityU16 i; Shove *s=CrashFind(c,who); if(s) return s;
    for(i=0,s=c->shove;i<SHOVES;i++,s++) if(!s->state) {
        s->who=(CityU8)who; s->state=SHOVE_STANDS; s->x=s->z=s->turn=s->vx=s->vz=s->spin=0; s->time=0; c->loose++; return s;
    }
    return 0;
}
static void Load(const Car *c, CityU16 who, Solid *s)
{
    CityI16 speed=0; const Shove *v;
    s->vx=s->vz=s->spin=0;
    if(who==OWN_CAR) { s->x=c->x; s->z=c->z; s->heading=(CityU16)(c->heading>>8); s->t=CarKind(c->type); s->vx=c->pushX; s->vz=c->pushZ; s->spin=c->spin; speed=c->speed; }
    else {
        if(who<TRAFFIC) { s->heading=TrafficPlace(c,who,&s->x,&s->z); s->t=CarKind(CarTraffic(who)); if((c->going>>who)&1) speed=TRAFFIC_SPEED*256; }
        else { const Parked *p=&c->parked[who-TRAFFIC]; s->x=p->x; s->z=p->z; s->heading=p->heading; s->t=CarKind(p->type); }
        v=CrashFind(c,who); if(v && v->state==SHOVE_SLIDES) { s->vx=v->vx; s->vz=v->vz; s->spin=v->spin; speed=0; }
    }
    if(speed) { s->vx=(CityI16)(s->vx+(MUL(speed,CitySine(s->heading))>>8)); s->vz=(CityI16)(s->vz+(MUL(speed,CitySine((CityU16)(s->heading+256)))>>8)); }
}
static void Store(Car *c, CityU16 who, const Solid *s)
{
    CityI16 sn,cs,along; Shove *v; CityI32 x,z;
    if(who==OWN_CAR) {                        /* its wheels roll ahead; the rest is a skid */
        sn=CitySine(s->heading); cs=CitySine((CityU16)(s->heading+256)); along=(CityI16)((MUL(s->vx,sn)+MUL(s->vz,cs))>>8);
        c->x=s->x&PLACE_MASK; c->z=s->z&PLACE_MASK; c->speed=Limit(along,SPEED_MOST); c->spin=Limit(s->spin,SPIN_OWN);
        c->pushX=(CityI16)(s->vx-(MUL(along,sn)>>8)); c->pushZ=(CityI16)(s->vz-(MUL(along,cs)>>8)); return;
    }
    v=Take(c,who); if(!v) return;
    if(who<TRAFFIC) {
        CityU16 heading=TrafficPlace(c,who,&x,&z); v->x=(CityI16)(v->x+(CarApart(s->x,x)>>4)); v->z=(CityI16)(v->z+(CarApart(s->z,z)>>4));
        v->turn=(CityI16)((((v->turn+s->heading-heading)+512)&1023)-512); c->going&=(CityU16)~(1U<<who);
    } else { Parked *p=&c->parked[who-TRAFFIC]; p->x=s->x&PLACE_MASK; p->z=s->z&PLACE_MASK; p->heading=(CityU16)(s->heading&1023); }
    v->vx=Limit(s->vx,SPEED_MOST); v->vz=Limit(s->vz,SPEED_MOST); v->spin=Limit(s->spin,SPIN_MOST); v->state=SHOVE_SLIDES;
}
/* a is hit in the direction n (256 = 1), b the other way; b = 0: a wall. ca, cb: how far n passes the middles, 1/16 units. */
static CityU16 Impulse(Solid *a, CityI16 ca, Solid *b, CityI16 cb, CityI16 nx, CityI16 nz)
{
    CityI32 v,d,j; CityI16 k; CityU16 i=a->t->type,ia=light[i],ga=gyration[i],ib=0,gb=1;
    v=((MUL(a->vx,nx)+MUL(a->vz,nz))>>8)+MUL(a->spin,ca)/LEVER; d=ia*(256+(MUL(ca,ca)<<8)/ga);
    if(b) { i=b->t->type; ib=light[i]; gb=gyration[i]; v-=((MUL(b->vx,nx)+MUL(b->vz,nz))>>8)+MUL(b->spin,cb)/LEVER; d+=ib*(256+(MUL(cb,cb)<<8)/gb); }
    if(v>=0) return 0;
    if(v<-20000) v=-20000;                    /* they part already; and never more than 32 bits hold */
    j=-v*(v<-400 ? 5500 : 4096)/d;            /* a third of the speed comes back; when only leaning, nothing */
    k=(CityI16)(j*ia>>4); a->vx=(CityI16)(a->vx+(MUL(nx,k)>>8)); a->vz=(CityI16)(a->vz+(MUL(nz,k)>>8)); a->spin=Limit(a->spin+MUL(k,ca)*LEVER/(CityI32)ga,SPIN_MOST);
    if(b) { k=(CityI16)(j*ib>>4); b->vx=(CityI16)(b->vx-(MUL(nx,k)>>8)); b->vz=(CityI16)(b->vz-(MUL(nz,k)>>8)); b->spin=Limit(b->spin-MUL(k,cb)*LEVER/(CityI32)gb,SPIN_MOST); }
    return (CityU16)-v;
}
CityU16 CrashCars(Car *c, CityU16 one, CityU16 two)
{
    Solid a,b; CityI32 ax,az; CityI16 half,at=0,best=0,nx=0,nz=0,bx=0,bz=0,sa,ka,sb,kb,part; CityU16 k,n,hard,fixed;
    Load(c,one,&a); Load(c,two,&b); ax=CarApart(a.x,b.x); az=CarApart(a.z,b.z);
    if(ax>42*256L || ax<-42*256L || az>42*256L || az<-42*256L) return 0;
    if(a.t->front>b.t->front) { Solid s=a; a=b; b=s; k=one; one=two; two=k; ax=-ax; az=-az; }
    /* The shorter one as discs as wide as it is, the other one as a rectangle. */
    sa=CitySine(a.heading); ka=CitySine((CityU16)(a.heading+256)); sb=CitySine(b.heading); kb=CitySine((CityU16)(b.heading+256));
    half=(CityI16)(a.t->front-a.t->wide); n=(CityU16)(half>150 ? 3 : 2);
    for(k=0;k<n;k++) {
        CityI16 h=(CityI16)(k==2 ? 0 : k ? -half : half),dx=(CityI16)((ax>>4)+(MUL(h,sa)>>8)),dz=(CityI16)((az>>4)+(MUL(h,ka)>>8)),
            u=(CityI16)((MUL(dx,kb)-MUL(dz,sb))>>8),w=(CityI16)((MUL(dx,sb)+MUL(dz,kb))>>8),wide=(CityI16)(b.t->wide+a.t->wide-Size(u)),along=(CityI16)(b.t->front+a.t->wide-Size(w));
        if(wide<=0 || along<=0) continue;
        if(wide<=along) { if(wide<=best) continue; best=wide; nx=(CityI16)(u<0 ? -kb : kb); nz=(CityI16)(u<0 ? sb : -sb); }
        else { if(along<=best) continue; best=along; nx=(CityI16)(w<0 ? -sb : sb); nz=(CityI16)(w<0 ? -kb : kb); }
        at=h; bx=(CityI16)(dx-(MUL(nx,a.t->wide)>>8)); bz=(CityI16)(dz-(MUL(nz,a.t->wide)>>8));
    }
    if(!best) return 0;
    fixed=0; if(one!=OWN_CAR && !Take(c,one)) fixed=1;
    if(two!=OWN_CAR && !Take(c,two)) fixed|=2;
    if(fixed==3) return 0;
    at=(CityI16)(MUL(at,(MUL(ka,nx)-MUL(sa,nz))>>8)>>8); bz=(CityI16)((MUL(bz,nx)-MUL(bx,nz))>>8);
    /* Apart: the heavier one gives way less. */
    if(fixed&2) { hard=Impulse(&a,at,0,0,nx,nz); part=best; }
    else if(fixed) { hard=Impulse(&b,bz,0,0,(CityI16)-nx,(CityI16)-nz); part=0; }
    else { k=light[a.t->type]; hard=Impulse(&a,at,&b,bz,nx,nz); part=(CityI16)(MUL(best,k)/(CityI16)(k+light[b.t->type])); }
    a.x+=MUL(nx,part)>>4; a.z+=MUL(nz,part)>>4; part=(CityI16)(best-part); b.x-=MUL(nx,part)>>4; b.z-=MUL(nz,part)>>4;
    if(!(fixed&1)) Store(c,one,&a);
    if(!(fixed&2)) Store(c,two,&b);
    return (CityU16)(hard+1);
}
CityU16 CrashWall(Car *c, CityU16 who, CityI32 dx, CityI32 dz)
{
    Solid a; CityI16 nx=0,nz=0,h,sn,cs; CityU16 hard; CityI32 ax=dx<0 ? -dx : dx,az=dz<0 ? -dz : dz;
    if(ax>az) nx=(CityI16)(dx<0 ? -256 : 256); else nz=(CityI16)(dz<0 ? -256 : 256);
    Load(c,who,&a); sn=CitySine(a.heading); cs=CitySine((CityU16)(a.heading+256));
    /* The end that points to the wall has hit it. */
    h=(CityI16)(a.t->front-a.t->wide); if(MUL(sn,nx)+MUL(cs,nz)>0) h=(CityI16)-h;
    h=(CityI16)(MUL(h,(MUL(cs,nx)-MUL(sn,nz))>>8)>>8); hard=Impulse(&a,h,0,0,nx,nz); if(hard) Store(c,who,&a);
    return hard;
}
/* ---- people ---- */
static CityU16 IsDown(const Car *c, CityU16 man) { CityU16 i; for(i=0;i<FALLEN;i++) if(c->fallen[i].state && c->fallen[i].man==man) return 1; return 0; }
/* Where one of the two of a block walks, 1/16 units. */
static void ManAt(CityU16 man, CityU16 clock, CityU16 *x, CityU16 *z)
{
    CityU16 number=ManNumber(cityTown+(man&~1U)),t=ManStep(number,man&1,ManWalked(clock)),side=ManSide(number,man&1); CityI16 a=ManAlong(t),b=(CityI16)(side&1 ? -PATH : PATH);
    *x=(CityU16)((((man>>1)&31)*BLOCK+(side&2 ? a : b))<<4); *z=(CityU16)(((man>>6)*BLOCK+(side&2 ? b : a))<<4);
}
static void Throw(Fallen *f, const Solid *s, CityI16 u, CityI16 fast)        /* ahead and to the side it was hit from */
{
    CityI16 k=(CityI16)(u<0 ? -(fast>>1) : fast>>1);
    f->vx=(CityI16)(s->vx-(s->vx>>2)+(MUL(k,CitySine((CityU16)(s->heading+256)))>>8)); f->vz=(CityI16)(s->vz-(s->vz>>2)-(MUL(k,CitySine(s->heading))>>8));
    f->vy=(CityI16)(700+(fast>>3)); if(f->up<8) f->up=8;
    f->turn=(CityU16)((s->heading+(u<0 ? 400 : 624))&1023); f->state=FALLEN_FLIES; f->time=0;
}
/* Does it stand in the way of this car? *u: how far on the right. */
static CityU16 InWay(const Solid *s, CityU16 x, CityU16 z, CityI16 *u)
{
    CityI16 dx=(CityI16)(CityU16)(x-(CityU16)((CityU32)s->x>>4)),dz=(CityI16)(CityU16)(z-(CityU16)((CityU32)s->z>>4)),sn,cs,w;
    if(dx>400 || dx<-400 || dz>400 || dz<-400) return 0;
    sn=CitySine(s->heading); cs=CitySine((CityU16)(s->heading+256)); *u=(CityI16)((MUL(dx,cs)-MUL(dz,sn))>>8); w=(CityI16)((MUL(dx,sn)+MUL(dz,cs))>>8);
    return (CityU16)(Size(*u)<s->t->wide+20 && Size(w)<s->t->front+16);
}
CityU16 CrashPeople(Car *c, CityU16 who)
{
    Solid s; CityI16 fast,u; CityU16 i,k,x,z,man,hit=0; const CityU8 *b; Fallen *f;
    Load(c,who,&s); fast=Size(s.vx); u=Size(s.vz); fast=(CityI16)(fast>u ? fast+(u>>1) : u+(fast>>1)); if(fast<600) return 0;
    for(i=0,f=c->fallen;i<FALLEN;i++,f++) if(f->state==FALLEN_WALKS && InWay(&s,f->x,f->z,&u)) { Throw(f,&s,u,fast); hit++; }
    b=CityBlock((CityI16)((s.x+BLOCK/2*256L)>>15),(CityI16)((s.z+BLOCK/2*256L)>>15)); if(!HasPeople(BlockLot(b)->kind)) return hit;
    for(i=0;i<2;i++) {
        man=(CityU16)((b-cityTown)|i); ManAt(man,c->clock,&x,&z); if(!InWay(&s,x,z,&u) || IsDown(c,man)) continue;
        for(k=0,f=0;k<FALLEN;k++) {           /* a free place, or that of the one who has been down longest */
            Fallen *g=&c->fallen[k]; if(!g->state) { f=g; break; }
            if(g->state!=FALLEN_FLIES && (!f || g->state>f->state || (g->state==f->state && g->time<f->time))) f=g;
        }
        if(!f) continue;
        f->x=x; f->z=z; f->up=0; f->man=man; Throw(f,&s,u,fast); hit++;
    }
    return hit;
}
/* ---- what goes on by itself ---- */
static void Brake(CityI16 *vx, CityI16 *vz, CityI16 less)
{
    CityI16 x=Size(*vx),z=Size(*vz),v=(CityI16)(x>z ? x+(z>>2)+(z>>3) : z+(x>>2)+(x>>3));
    if(v<=less) { *vx=*vz=0; return; }
    *vx=(CityI16)(*vx-(CityI16)(MUL(*vx,less)/v)); *vz=(CityI16)(*vz-(CityI16)(MUL(*vz,less)/v));
}
static void Slide(Car *c, Shove *v, CityI16 n)
{
    Solid s; CityU16 who=v->who,i,column,row; CityI32 dx,dz,x,z,ox,oz,wx=0,wz=0; CityI16 half,room; CityU8 state;
    Load(c,who,&s); s.x+=MUL(s.vx,n)>>4; s.z+=MUL(s.vz,n)>>4; s.heading=(CityU16)((s.heading+(CityU16)(MUL(s.spin,n)>>8))&1023);
    Brake(&s.vx,&s.vz,(CityI16)((GRIP+((Size(s.vx)+Size(s.vz))>>8))*n)); s.spin=CarToward(s.spin,0,(CityI16)(GRIP_SPIN*n));
    half=(CityI16)(s.t->front-s.t->wide); room=(CityI16)((s.t->wide>>4)+1); dx=MUL(half,CitySine(s.heading))>>4; dz=MUL(half,CitySine((CityU16)(s.heading+256)))>>4;
    for(i=0;i<3;i++) {                        /* both ends, its middle last: never inside a wall */
        ox=x=s.x+dx; oz=z=s.z+dz; if(CarWalls(&x,&z,(CityI16)(room+1),room,(CityU16)(i==2))) { s.x+=x-ox; s.z+=z-oz; wx+=x-ox; wz+=z-oz; }
        if(i) dx=dz=0; else { dx=-dx; dz=-dz; }
    }
    Store(c,who,&s); if(wx || wz) CrashWall(c,who,wx,wz);
    column=(CityU16)((s.x>>15)&31); row=(CityU16)((s.z>>15)&31);
    for(i=0;i<OWN_CAR;i++) {
        if(i==who) continue;
        if(i<TRAFFIC) { const Mover *m=&c->traffic[i]; if(m->column==NOWHERE || ((m->column-column+2)&31)>=5 || ((m->row-row+2)&31)>=5) continue; }
        else if(c->parked[i-TRAFFIC].type==NO_CAR) continue;
        CrashCars(c,who,i);
    }
    CrashPeople(c,who);
    if(!v->vx && !v->vz && !v->spin) {
        state=SHOVE_STANDS; v->time=(CityU16)(110+who*13); v->state=state; if(who>=TRAFFIC) CrashDrop(c,who);
    }
}
void CrashMove(Car *c, CityI16 n)
{
    CityU16 i; Fallen *f; CityI32 x,z,ox,oz;
    if(c->pushX || c->pushZ) Brake(&c->pushX,&c->pushZ,(CityI16)(26*n));
    c->spin=CarToward(c->spin,0,(CityI16)(GRIP_SPIN*n));
    if(c->loose) for(i=0;i<SHOVES;i++) if(c->shove[i].state==SHOVE_SLIDES) Slide(c,&c->shove[i],n);
    for(i=0,f=c->fallen;i<FALLEN;i++,f++) if(f->state==FALLEN_FLIES) {
        ox=x=((CityI32)f->x<<4)+(MUL(f->vx,n)>>4); oz=z=((CityI32)f->z<<4)+(MUL(f->vz,n)>>4);
        if(CarWalls(&x,&z,2,3,1)) { if(x!=ox) f->vx=(CityI16)-(f->vx>>2); if(z!=oz) f->vz=(CityI16)-(f->vz>>2); }
        f->x=(CityU16)(x>>4); f->z=(CityU16)(z>>4); f->up=(CityI16)(f->up+(MUL(f->vy,n)>>8));
        if(f->up>0) { f->vy=(CityI16)(f->vy-19*n); f->turn=(CityU16)((f->turn+3*n)&1023); continue; }
        f->up=0; f->vy=(CityI16)(f->vy<-500 ? -(f->vy>>2) : 0); if(f->vy) { f->up=1; f->vx=(CityI16)(f->vx-(f->vx>>2)); f->vz=(CityI16)(f->vz-(f->vz>>2)); }
        Brake(&f->vx,&f->vz,(CityI16)(45*n)); if(!f->vx && !f->vz && !f->vy) { f->state=FALLEN_LIES; f->time=(CityU16)(450+(f->man&7)*40); }
    }
}
/* A driver who got over the fright: as far along the street as the car stands now, if nobody is there. */
static void Start(Car *c, Shove *s)
{
    Mover *m=&c->traffic[s->who]; const Mover *o=c->traffic; CityU16 i,way=(CityU16)((m->way+m->turn)&3); CityI16 on=(CityI16)(m->at-carAcross[m->turn]),along,to,gap;
    if(on>=0) {
        along=way&1 ? s->x : s->z; if(way&2) along=(CityI16)-along;
        to=(CityI16)(on+along); if(to<0) to=0;
        if(to>STREET-WAIT(s->who)-1) to=(CityI16)(STREET-WAIT(s->who)-1);
        for(i=0;i<TRAFFIC;i++,o++) if(i!=s->who && o->column==m->column && o->row==m->row && ((o->way+o->turn)&3)==way) {
            gap=(CityI16)(o->at-carAcross[o->turn]-to); if(Size(gap)<LONG(i)+LONG(s->who)+15*16) to=on;
        }
        m->at=(CityI16)(m->at+to-on); to=(CityI16)(to-on); if(way&2) to=(CityI16)-to;
        if(way&1) s->x=(CityI16)(s->x-to); else s->z=(CityI16)(s->z-to);
    }
    /* Across the street, or far away from it: it stays where it is till nobody sees it. */
    s->state=(CityU8)(Size(s->turn)>240 || Size(s->x)>26*16 || Size(s->z)>26*16 ? SHOVE_WRECK : SHOVE_BACK);
}
void CrashBack(Car *c, Shove *s, CityU16 way, CityI16 step, CityU16 ticks)
{
    CityI16 sn=CitySine((CityU16)(way<<8)),cs=CitySine((CityU16)((way+1)<<8)),u=(CityI16)((MUL(s->x,cs)-MUL(s->z,sn))>>8);
    s->turn=CarToward(s->turn,(CityI16)(u>40 ? -64 : u<-40 ? 64 : 0),(CityI16)(ticks*3));
    step>>=1; s->x=CarToward(s->x,0,step); s->z=CarToward(s->z,0,step); if(!s->x && !s->z && !s->turn) CrashDrop(c,s->who);
}
void CrashWait(Car *c, CityU16 ticks)
{
    CityU16 i,x,z; Shove *s; Fallen *f; CityI16 dx,dz,step=(CityI16)(ticks*2); CityI32 px,pz;
    if(c->loose) for(i=0,s=c->shove;i<SHOVES;i++,s++) if(s->state==SHOVE_STANDS) { if(s->time>ticks) s->time=(CityU16)(s->time-ticks); else if(s->who>=TRAFFIC) CrashDrop(c,s->who); else Start(c,s); }
    for(i=0,f=c->fallen;i<FALLEN;i++,f++) {
        if(!f->state) continue;
        dx=(CityI16)(CityU16)(f->x-(CityU16)((CityU32)c->x>>4)); dz=(CityI16)(CityU16)(f->z-(CityU16)((CityU32)c->z>>4));
        if(dx>320*16 || dx<-320*16 || dz>320*16 || dz<-320*16) { f->state=FALLEN_NONE; continue; }
        if(f->state==FALLEN_LIES) { if(f->time>ticks) f->time=(CityU16)(f->time-ticks); else f->state=FALLEN_WALKS; continue; }
        if(f->state!=FALLEN_WALKS) continue;
        /* Back to where it would be now, twice as fast as it walks; around the house if need be. */
        ManAt(f->man,c->clock,&x,&z); dx=(CityI16)(CityU16)(x-f->x); dz=(CityI16)(CityU16)(z-f->z);
        if(Size(dx)<=step && Size(dz)<=step) { f->state=FALLEN_NONE; continue; }
        if(Size(dx)>step) { f->x=(CityU16)(f->x+(dx<0 ? -step : step)); } else { f->x=x; }
        if(Size(dz)>step) { f->z=(CityU16)(f->z+(dz<0 ? -step : step)); } else { f->z=z; }
        f->turn=(CityU16)(Size(dx)<=step ? dz<0 ? 512 : 0 : Size(dz)<=step ? dx<0 ? 768 : 256 : dx<0 ? dz<0 ? 640 : 896 : dz<0 ? 384 : 128);
        px=(CityI32)f->x<<4; pz=(CityI32)f->z<<4; if(CarWalls(&px,&pz,1,2,0)) { f->x=(CityU16)(px>>4); f->z=(CityU16)(pz>>4); }
        if(++f->time>1500) f->state=FALLEN_NONE;       /* it does not find the way */
    }
}
