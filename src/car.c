#include "bump.h"

/* As the models in models/cars.c, for driving, for bumping into each other and for the simple cars of auto.c. 1 unit = 21 cm:
 * a saloon is 4.6 m long, 1.75 m wide and 1.4 m high. */
static const CarType types[CAR_TYPES]={
    {67,-176,176, 8,35, {59,-122,82},{46,-72,20}, 54,31, {2,14,3,14}, CAR_SALOON,0,0, 4900,26,15,60,900,42*16},          /* 120 units/s, 91 km/h */
    {75,-171,171, 6,31, {61,-102,88},{42,-32,24}, 44,17, {3,13,3,14}, CAR_SPORTS,CAR_WING,3, 6200,40,24,75,1000,42*16},
    {74,-187,187, 9,42, {73,-186,136},{65,-180,70}, 78,34, {11,15,8,14}, CAR_VAN,0,1, 4100,20,10,50,780,44*16},
    {72,-197,197, 8,36, {63,-130,78},{50,-82,20}, 55,32, {2,14,3,14}, CAR_TAXI,CAR_SIGN,2, 4900,28,16,62,900,42*16},
    {75,-202,202, 12,41, {69,-42,74},{57,-28,30}, 69,36, {2,12,3,14}, CAR_PICKUP,0,3, 4500,22,13,55,840,44*16},
    {94,-304,304, 20,129, {92,-302,122},{91,-300,118}, 130,56, {15,15,15,15}, CAR_TRUCK,0,0, 3700,14,7,44,560,62*16},
    {92,-296,296, 20,118, {90,-290,120},{88,-280,110}, 120,60, {15,15,15,15}, CAR_GARBAGE,0,4, 3300,13,7,44,560,62*16}
};
const CarType *CarKind(CityU16 type) { return &types[type<CAR_TYPES ? type : 0]; }
#define TURN_FULL 1500            /* speed at which the wheels turn the car fully */
CityI32 CarApart(CityI32 a, CityI32 b)
{
    a=(a-b)&PLACE_MASK; return a>PLACE_MASK/2 ? a-PLACE_MASK-1 : a;
}
/* In 1/16 units the town is 65536 wide: 16-bit differences go the short way around it. */
#define SHORT(a,b) ((CityI16)(CityU16)((CityU32)((a)-(b))>>4))

/* ---- traffic ---- all lengths in 1/16 units */
CityU16 CarTraffic(CityU16 i) { static const CityU8 kind[TRAFFIC]={CAR_SALOON,CAR_TAXI,CAR_VAN,CAR_PICKUP,CAR_SPORTS,CAR_GARBAGE,CAR_TAXI,CAR_TRUCK,CAR_SALOON,CAR_SPORTS}; return kind[i]; }
CityU16 CarCoat(CityU16 i) { static const CityU8 coat[TRAFFIC]={3,2,1,6,5,4,2,0,1,7}; return coat[i]; }
/* The way over a crossing: straight on, a quarter circle of 11 or one of 29 units. */
CityI16 carAcross[4]={2*EDGE,276,0,729};
CityU16 TrafficPlace(const Car *c, CityU16 i, CityI32 *x, CityI32 *z)
{
    const Mover *m=&c->traffic[i]; CityI16 u,v,k,s,on=(CityI16)(m->at-carAcross[m->turn]); CityU16 way=m->way,angle=0; CityI32 px,pz;
    /* u: to the right, v: ahead of the middle of the crossing, seen in direction "way" */
    if(on>=0) { way=(CityU16)((way+m->turn)&3); u=SIDE; v=(CityI16)(EDGE+on); }
    else if(!m->turn || m->at<0) { u=SIDE; v=(CityI16)(m->at-EDGE); }
    else {
        k=(CityI16)(m->turn==1 ? EDGE-SIDE : EDGE+SIDE); angle=(CityU16)(m->turn==1 ? MUL(m->at,237)>>8 : MUL(m->at,90)>>8);     /* 256: the whole turn */
        s=(CityI16)(MUL(k,CitySine(angle))>>8); u=(CityI16)(k-(MUL(k,CitySine((CityU16)(angle+256)))>>8));
        v=(CityI16)(s-EDGE); if(m->turn==1) u=(CityI16)(SIDE+u); else { u=(CityI16)(SIDE-u); angle=(CityU16)-angle; }
    }
    px=(m->column*(CityI32)BLOCK+BLOCK/2)*16; pz=(m->row*(CityI32)BLOCK+BLOCK/2)*16;
    switch(way) {
    case 0: px+=u; pz+=v; break;
    case 1: px+=v; pz-=u; break;
    case 2: px-=u; pz-=v; break;
    default: px-=v; pz+=u; break;
    }
    angle=(CityU16)((way<<8)+angle);
    if(c->loose) { const Shove *w=CrashFind(c,i); if(w) { px+=w->x; pz+=w->z; angle=(CityU16)(angle+w->turn); } }
    *x=(px<<4)&PLACE_MASK; *z=(pz<<4)&PLACE_MASK; return (CityU16)(angle&1023);
}
static CityU16 Dice(Car *c) { c->dice=(CityU16)(c->dice*25173U+13849U); return (CityU16)(c->dice>>7); }
/* Straight on mostly, never back; the long ones to the right only where there is no other way. */
static CityU8 Turning(Car *c, const Mover *m, CityU16 who)
{
    CityU16 w=CityWays(m->column,m->row),d=Dice(c)&7,i,t; static const CityU8 first[8]={0,0,0,1,1,3,0,3};
    for(i=0,t=first[d];i<8;i++,t=(CityU16)((t+1)&3)) if(t!=2 && ((w>>((m->way+t)&3))&1) && (t!=1 || i>3 || LONG(who)<250)) return (CityU8)t;
    return 0;                                 /* the map has no dead ends */
}
/* Is another car on this crossing or about to enter it, or right behind it in the street this one turns into? A long
 * one that turns right swings into the other lane there: nobody may wait in it. */
static CityU16 Taken(const Car *c, CityU16 i)
{
    const Mover *m=&c->traffic[i],*o=c->traffic; CityU16 j,out=(CityU16)((m->way+m->turn)&3); CityI16 on;
    for(j=0;j<TRAFFIC;j++,o++) {
        if(j==i || o->column==NOWHERE) continue;
        if(m->turn==1 && LONG(i)>=250 && ((o->way+o->turn)&3)==(out^2) && o->column==((m->column+(out&1 ? out&2 ? 31 : 1 : 0))&31) && o->row==((m->row+(out&1 ? 0 : out&2 ? 31 : 1))&31)
            && carAcross[o->turn]+STREET-o->at<WAIT(j)+50*16) return 1;
        if(o->column!=m->column || o->row!=m->row) continue;
        on=(CityI16)(o->at-carAcross[o->turn]);
        if(on<LONG(j) || (on<LONG(i)+LONG(j)+14*16 && ((o->way+o->turn)&3)==out)) return 1;
    }
    return 0;
}
/* Four blocks away, where nothing can be seen yet: mostly ahead of the player, else beside. */
static void Appear(Car *c, CityU16 i)
{
    CityU16 d=Dice(c),side=(CityU16)(((c->view>>16)+((c->view>>15)&1)+(d&3 ? 0 : d&4 ? 1 : 3))&3); CityI16 a=(CityI16)(((d>>3)&3)+((d>>5)&3)-3),b=(CityI16)(side&2 ? -4 : 4); CityI32 x,z,u,v; Mover n;
    if(side&1) { CityI16 k=a; a=b; b=k; }
    n.column=(CityU8)((a+(CityI16)(c->x>>15))&31); n.row=(CityU8)((b+(CityI16)(c->z>>15))&31);
    n.way=(CityU8)((d>>7)&3); if(!((CityWays(n.column,n.row)>>(n.way^2))&1)) return;       /* where it comes from */
    n.turn=Turning(c,&n,i); n.at=0; c->traffic[i]=n; if(Taken(c,i)) { c->traffic[i].column=NOWHERE; return; }
    TrafficPlace(c,i,&x,&z);                  /* one that waits there already? */
    for(d=0;d<TRAFFIC;d++) if(d!=i && c->traffic[d].column!=NOWHERE) {
        TrafficPlace(c,d,&u,&v); a=SHORT(x,u); b=SHORT(z,v);
        if(a<42*16 && a>-42*16 && b<42*16 && b>-42*16) { c->traffic[i].column=NOWHERE; return; }
    }
}
/* One car at a time on a crossing; in a street they keep apart, and wait for the player and for cars
 * left in their way. */
/* What the others need to know of a car: its crossing as one number, the street it takes from there, how far it is in it. */
static struct Known { CityU16 at,out,way; CityI16 on,from; } known[TRAFFIC];
#define CROSSING(column,row) ((CityU16)(((CityU16)(column)<<8)|(row)))
static void Know(const Mover *m, struct Known *k)
{
    k->at=CROSSING(m->column,m->row); k->out=(CityU16)((m->way+m->turn)&3); k->way=m->way; k->from=m->at; k->on=(CityI16)(m->at-carAcross[m->turn]);
}
/* Only what is near counts at every picture. From two blocks away on a car moves at every other picture, twice as far; more
 * than BEHIND in the back of the player, where he sees it only after turning round, it leaves and comes again elsewhere. */
#define BEHIND 110
static void TrafficMove(Car *c, CityI16 ticks)
{
    struct { CityI16 x,z,front,wide; } thing[PARKED+SHOVES+1],*t; struct Known *a,*b; CityU16 things=1,ahead,column=(CityU16)(c->x>>15),row=(CityU16)(c->z>>15);
    CityU16 i,j,way,stop,both; CityI16 step,end,x,z,u,v; CityI32 px,pz; Mover *m=c->traffic,next; const Parked *p; Shove *w;
    CityI16 sn=CitySine((CityU16)(c->view>>8)),cs=CitySine((CityU16)((c->view>>8)+256));
    both=(CityU16)(ticks+c->late); if(both>25) both=25;
    c->late=(CityU16)ticks; c->beat^=1; c->going=0;
    /* The player and the cars that stand, 1/16 units: how near may a bumper come? */
    thing[0].x=(CityI16)(CityU16)((CityU32)c->x>>4); thing[0].z=(CityI16)(CityU16)((CityU32)c->z>>4);
    thing[0].front=(CityI16)(c->foot ? 11*16 : types[c->type].front+12*16); thing[0].wide=(CityI16)(c->foot ? 8*16 : 13*16);
    for(j=0,p=c->parked,t=thing+1;j<PARKED;j++,p++) if(p->type!=NO_CAR) {
        t->x=(CityI16)(CityU16)((CityU32)p->x>>4); t->z=(CityI16)(CityU16)((CityU32)p->z>>4); t->front=(CityI16)(types[p->type].front+4*16); t->wide=10*16; t++; things++;
    }
    if(c->loose) for(j=0,w=c->shove;j<SHOVES;j++,w++) if(w->state && w->who<TRAFFIC) {       /* and those that were pushed out of their lane */
        TrafficPlace(c,w->who,&px,&pz); t->x=(CityI16)(CityU16)((CityU32)px>>4); t->z=(CityI16)(CityU16)((CityU32)pz>>4); t->front=(CityI16)(LONG(w->who)+4*16); t->wide=10*16; t++; things++;
    }
    for(i=0,a=known;i<TRAFFIC;i++,a++) Know(m+i,a);
    for(i=0;i<TRAFFIC;i++,m++) {
        if(m->column==NOWHERE) { if(((c->clock>>2)+i)%TRAFFIC<6) { Appear(c,i); Know(m,&known[i]); } continue; }
        w=c->loose ? CrashFind(c,i) : 0; step=(CityI16)ticks;
        if(!w && (((m->column-column+1)&31)>2 || ((m->row-row+1)&31)>2)) { if((c->beat^i)&1) continue; step=(CityI16)both; }
        way=TrafficPlace(c,i,&px,&pz); u=(CityI16)(CityU16)((CityU32)px>>4); v=(CityI16)(CityU16)((CityU32)pz>>4); x=(CityI16)(thing[0].x-u); z=(CityI16)(thing[0].z-v);
        /* Too far, or far behind: soon it comes again from another side. */
        if(x>540*16 || x<-540*16 || z>540*16 || z<-540*16 || MUL(x,sn)+MUL(z,cs)>BEHIND*16*256L) { if(w) CrashDrop(c,i); m->column=NOWHERE; Know(m,&known[i]); continue; }
        if(w && w->state!=SHOVE_BACK) continue;
        step=(CityI16)(step*TRAFFIC_SPEED); stop=0;
        for(j=things,t=thing;j;j--,t++) {
            CityI16 s,k,side,to; x=(CityI16)(t->x-u); z=(CityI16)(t->z-v); if(x>60*16 || x<-60*16 || z>60*16 || z<-60*16 || !(x|z)) continue;       /* 0, 0: itself */
            s=CitySine(way); k=CitySine((CityU16)(way+256)); side=(CityI16)((MUL(x,k)-MUL(z,s))>>8); to=(CityI16)((MUL(x,s)+MUL(z,k))>>8); if(side<0) side=(CityI16)-side;
            to=(CityI16)(to-LONG(i));           /* before its bumper */
            if(to>-LONG(i) && side<t->wide && to<t->front) { stop=1; break; }
        }
        if(stop) continue;
        end=(CityI16)(carAcross[m->turn]+STREET); next.way=(CityU8)((m->way+m->turn)&3); next.column=m->column; next.row=m->row; next.at=0;
        if(next.way&1) next.column=(CityU8)((next.column+(next.way&2 ? 31 : 1))&31); else next.row=(CityU8)((next.row+(next.way&2 ? 31 : 1))&31);
        a=&known[i]; ahead=CROSSING(next.column,next.row);
        for(j=TRAFFIC,b=known;j;j--,b++) {      /* the car in front, in the same street or just out of it */
            if(b->at==a->at) { if(b==a || b->out!=next.way) continue; u=(CityI16)(b->on-a->on); }
            else if(b->at==ahead && b->way==next.way) u=(CityI16)(end-m->at+b->from); else continue;
            if(u>0 && u<LONG(i)+LONG(b-known)+14*16) { stop=1; break; }
        }
        if(stop) continue;
        if(m->at+WAIT(i)+step<end) {
            m->at=(CityI16)(m->at+step); a->on=(CityI16)(a->on+step); a->from=m->at; c->going|=(CityU16)(1U<<i);
            if(w) CrashBack(c,w,next.way,step,(CityU16)ticks);
            continue;
        }
        /* Its bumper is at the next crossing: whither, and is it free? Else it waits here. */
        { Mover was=*m; next.turn=Turning(c,&next,i); next.at=(CityI16)-WAIT(i); *m=next;
          if(w || Taken(c,i)) { *m=was; m->at=(CityI16)(end-WAIT(i)-1); if(w) { c->going|=(CityU16)(1U<<i); CrashBack(c,w,next.way,step,(CityU16)ticks); } } else c->going|=(CityU16)(1U<<i);
          Know(m,a); }
    }
}
void CarChoose(Car *c, CityU16 type)
{
    c->type=(CityU8)(type<CAR_TYPES ? type : 0); c->paint=types[c->type].paint;
    c->foot=c->leaving=0; c->speed=c->steer=0; c->pushX=c->pushZ=c->spin=0; c->back=types[c->type].back; c->slideX=c->slideZ=0;
}
#define START_X (26*BLOCK+BLOCK/2)         /* the street between the hotels and the beach */
#define START_Z (12*BLOCK)
void CarStart(Car *c)
{
    /* At the kerb, half on the pavement, out of the way of the traffic. */
    static const struct { CityI16 x,z; CityU16 heading; CityU8 type,paint; } stand[3]={
        {START_X+19,START_Z+34,0,CAR_SPORTS,3},{START_X-64,START_Z+45,256,CAR_VAN,1},{START_X-147,START_Z+266,512,CAR_TAXI,2} };
    CityU16 i;
    CarChoose(c,c->type); c->held=c->nod=0;
    for(i=0;i<PARKED;i++) {
        Parked *p=&c->parked[i]; p->x=p->z=0; p->heading=0; p->paint=0; p->type=NO_CAR; if(i>=3) continue;
        p->x=stand[i].x*256L; p->z=stand[i].z*256L; p->heading=stand[i].heading; p->type=stand[i].type; p->paint=stand[i].paint;
    }
    c->x=(START_X+9)*256L; c->z=START_Z*256L; c->heading=c->view=0;    /* right lane, going north */
    c->speed=c->steer=0; c->braking=c->bumped=0; c->clock=0; c->path=0; c->dice=77;
    for(i=0;i<TRAFFIC;i++) c->traffic[i].column=NOWHERE;
    c->going=c->loose=c->late=c->beat=0; for(i=0;i<SHOVES;i++) c->shove[i].state=SHOVE_NONE;
    for(i=0;i<FALLEN;i++) c->fallen[i].state=FALLEN_NONE;
}
CityU16 CarKmh(const Car *c) { CityI16 v=(CityI16)(c->speed<0 ? -c->speed : c->speed); return (CityU16)(v/54); }

/* Out of a square obstacle (half its side: size) by the shortest way. */
static CityU16 Push(CityI32 *x, CityI32 *z, CityI32 cx, CityI32 cz, CityI16 size)
{
    CityI32 dx=*x-cx,dz=*z-cz,s=(CityI32)size*256,ax=dx<0 ? -dx : dx,az=dz<0 ? -dz : dz;
    if(ax>=s || az>=s) return 0;
    if(ax>az) *x=cx+(dx<0 ? -s : s); else *z=cz+(dz<0 ? -s : s);
    return 1;
}
/* Out of a car, which may stand at any angle, by the shortest way. wide, along: half its
 * size and that of who comes, 1/16 units. */
static CityU16 PushCar(CityI32 *x, CityI32 *z, CityI32 cx, CityI32 cz, CityU16 heading, CityI16 wide, CityI16 along)
{
    CityI32 ax=CarApart(*x,cx),az=CarApart(*z,cz); CityI16 dx,dz,sn,cs,u,w;
    if(ax>=30*256L || ax<=-30*256L || az>=30*256L || az<=-30*256L) return 0;
    dx=(CityI16)(ax>>4); dz=(CityI16)(az>>4); sn=CitySine(heading); cs=CitySine((CityU16)(heading+256));
    u=(CityI16)((MUL(dx,cs)-MUL(dz,sn))>>8); w=(CityI16)((MUL(dx,sn)+MUL(dz,cs))>>8);      /* to the right, ahead */
    wide=(CityI16)(wide-(u<0 ? -u : u)); along=(CityI16)(along-(w<0 ? -w : w));
    if(wide<=0 || along<=0) return 0;
    if(wide<=along) { if(u<0) wide=(CityI16)-wide; *x+=MUL(wide,cs)>>4; *z-=MUL(wide,sn)>>4; }
    else { if(w<0) along=(CityI16)-along; *x+=MUL(along,sn)>>4; *z+=MUL(along,cs)>>4; }
    return 1;
}
/* Back out of the sea, to the nearest side or corner that has land or a street. */
static void Ashore(const CityU8 *b, CityI16 column, CityI16 row, CityI32 *x, CityI32 *z)
{
    static const CityU8 beyond[4][2]={{1,0},{0,1},{31,0},{0,31}};
    CityU16 i,best=8,sides=CitySides(b),cuts=CityCuts(b); CityI32 d,least=0x7FFFFFFFL,to=0,edge;
    for(i=0;i<4;i++) {
        CityU16 open=(CityU16)((sides>>i)&1);
        if(!open && CityLot((CityI16)(column+beyond[i][0]),(CityI16)(row+beyond[i][1]))->kind==WATER) continue;
        edge=(open ? LOT+4 : BLOCK/2)*256L; d=edge-(i&2 ? -(i&1 ? *z : *x) : (i&1 ? *z : *x)); if(d<=0) return;     /* already on the street */
        if(d<least) { least=d; best=i; to=i&2 ? -edge-1 : edge; }
    }
    for(i=0;i<4;i++) if((cuts>>i)&1) {        /* the cut corners -x-z, +x-z, +x+z, -x+z */
        d=(LOT+BLOCK/2+4)*256L-(i==1 || i==2 ? *x : -*x)-(i&2 ? *z : -*z); if(d<=0) return;
        if(d<least) { least=d; best=(CityU16)(4+i); }
    }
    if(best<4) { if(best&1) *z=to; else *x=to; }
    else if(best<8) { d=(least>>1)+1; *x+=best==5 || best==6 ? d : -d; *z+=best&2 ? d : -d; }
}
CityU16 CarWalls(CityI32 *px, CityI32 *pz, CityI16 thin, CityI16 room, CityU16 sea)
{
    CityI16 column=(CityI16)((*px+BLOCK/2*256L)>>15),row=(CityI16)((*pz+BLOCK/2*256L)>>15),side;
    CityI32 x=*px-column*(BLOCK*256L),z=*pz-row*(BLOCK*256L),ox=x,oz=z; const CityU8 *b=CityBlock(column,row); const Lot *l=BlockLot(b); CityU16 hit=0;
    if(l->kind==WATER) { if(sea) Ashore(b,column,row,&x,&z); hit=(CityU16)(x!=ox || z!=oz); }
    else {
        if(b[0]&BLOCK_EAST) hit|=Push(&x,&z,LAMP*256L,-20*256L,(CityI16)(thin-1));
        if(CityBlock((CityI16)(column-1),row)[0]&BLOCK_EAST) hit|=Push(&x,&z,-LAMP*256L,20*256L,(CityI16)(thin-1));
        if(l->kind==PARK) hit|=Push(&x,&z,0,0,(CityI16)(20+thin));
        else {
            side=BlockTree(b);
            hit|=Push(&x,&z,TREE*256L,side*256L,thin); hit|=Push(&x,&z,-TREE*256L,-side*256L,thin);
            if(HasLandmark(l)) hit|=Push(&x,&z,0,0,(CityI16)(12+room));
            if(l->kind<PARK) hit|=Push(&x,&z,0,0,(CityI16)((l->kind==HOUSE ? COTTAGE : WIDE)+room));
        }
    }
    *px+=x-ox; *pz+=z-oz; return hit;
}
/* Half the way between the discs at the ends of a car: as wide as it is, together as long. */
static void Ends(const Car *c, CityI32 *dx, CityI32 *dz)
{
    const CarType *t=&types[c->type]; CityI16 half=(CityI16)(t->front-t->wide);
    *dx=MUL(half,CitySine((CityU16)(c->heading>>8)))>>4; *dz=MUL(half,CitySine((CityU16)((c->heading>>8)+256)))>>4;
}
static CityU16 Collide(Car *c)       /* the player against walls */
{
    CityI32 dx,dz,x,z,ox,oz; CityU16 k,hit=0; CityI16 room;
    if(c->foot) return CarWalls(&c->x,&c->z,3,3,1);
    Ends(c,&dx,&dz); room=(CityI16)((types[c->type].wide>>4)+1);
    for(k=0;k<2;k++,dx=-dx,dz=-dz) {
        ox=x=c->x+dx; oz=z=c->z+dz; if(CarWalls(&x,&z,(CityI16)(room+1),room,0)) { c->x+=x-ox; c->z+=z-oz; hit=1; }
    }
    return (CityU16)(CarWalls(&c->x,&c->z,(CityI16)(room+1),room,1)|hit);       /* its middle last: never inside a wall */
}
/* Other cars, then walls: nobody ends up inside a wall. */
#define BODY 26                   /* a walker, 1/16 units */
/* The player against the car number "who" at px, pz. */
static CityU16 Touch(Car *c, CityU16 who, CityI32 px, CityI32 pz, CityU16 heading, const CarType *o)
{
    CityI32 dx,dz; if(c->foot) return PushCar(&c->x,&c->z,px,pz,heading,(CityI16)(o->wide+BODY),(CityI16)(o->front+BODY));
    dx=CarApart(c->x,px); dz=CarApart(c->z,pz); if(dx>42*256L || dx<-42*256L || dz>42*256L || dz<-42*256L) return 0;
    return CrashCars(c,OWN_CAR,who);
}
/* How hard; 0: nothing is in the way. */
static CityU16 Bump(Car *c)
{
    CityU16 i,hit=0,n,way; CityI32 x,z; const Parked *p; CityU8 column=(CityU8)((c->x>>15)&31),row=(CityU8)((c->z>>15)&31);
    for(i=0;i<TRAFFIC;i++) {                  /* can the player touch this one at all? */
        const Mover *m=&c->traffic[i]; if(m->column==NOWHERE || ((m->column-column+2)&31)>=5 || ((m->row-row+2)&31)>=5) continue;
        way=TrafficPlace(c,i,&x,&z); n=Touch(c,i,x,z,way,&types[CarTraffic(i)]); if(n>hit) hit=n;
    }
    for(i=0,p=c->parked;i<PARKED;i++,p++) if(p->type!=NO_CAR) { n=Touch(c,(CityU16)(TRAFFIC+i),p->x,p->z,p->heading,&types[p->type]); if(n>hit) hit=n; }
    x=c->x; z=c->z; if(!Collide(c)) return hit;
    x=CarApart(c->x,x); z=CarApart(c->z,z); if(c->foot || (!x && !z)) return (CityU16)(hit ? hit : 1);
    /* Along a wall it scrapes, and still turns; into one it bounces off. */
    { CityI16 nx=0,nz=0,t,v=c->speed,d; CityI32 ax=x<0 ? -x : x,az=z<0 ? -z : z; if(ax>az) nx=(CityI16)(x<0 ? -256 : 256); else nz=(CityI16)(z<0 ? -256 : 256);
      t=(CityI16)((MUL(nx,CitySine((CityU16)(c->heading>>8)))+MUL(nz,CitySine((CityU16)((c->heading>>8)+256))))>>8); d=(CityI16)(MUL(v,t)>>8);
      if(d<-1500) { n=CrashWall(c,OWN_CAR,x,z); return n>hit ? n : hit; }
      if(d<0) { v=(CityI16)(v-(MUL(d,t)>>8)); if(c->speed>500) v=(CityI16)(v<500 ? 500 : v); else if(c->speed<-500) v=(CityI16)(v>-500 ? -500 : v); else v=c->speed; c->speed=v; }
      if(MUL(c->pushX,nx)+MUL(c->pushZ,nz)<0) { if(nx) c->pushX=0; else c->pushZ=0; } }
    return (CityU16)(hit ? hit : 1);
}
static CityU16 OnStreet(const Car *c)
{
    CityI16 column=(CityI16)(c->x>>15),row=(CityI16)(c->z>>15),x=(CityI16)((c->x>>8)&(BLOCK-1)),z=(CityI16)((c->z>>8)&(BLOCK-1)); CityU16 w;
    if((x<LOT || x>=BLOCK-LOT) && (z<LOT || z>=BLOCK-LOT)) return 0;
    w=CityWays((CityU16)column,(CityU16)row);     /* of the crossing at 64, 64 in this square */
    if(x>=LOT && x<BLOCK-LOT) return (CityU16)(z<LOT ? w&4 : z>=BLOCK-LOT ? w&1 : w);
    return (CityU16)(x<LOT ? w&8 : w&2);
}
CityI16 CarToward(CityI16 v, CityI16 to, CityI16 step)
{
    if(v<to) { v=(CityI16)(v+step); return v>to ? to : v; }
    v=(CityI16)(v-step); return v<to ? to : v;
}
/* ---- getting out and in ---- */
static CityI16 Slide(CityI32 from, CityI32 to) { return (CityI16)(CarApart(from,to)>>4); }
static CityI32 Far(const Car *c, CityI32 x, CityI32 z)     /* square of the distance, 1/16 units */
{
    CityI16 dx=Slide(c->x,x),dz=Slide(c->z,z); return MUL(dx,dx)+MUL(dz,dz);
}
static void GetOut(Car *c)
{
    /* left, right, behind; the left again */
    CityI16 door[4][2],wide=(CityI16)(types[c->type].wide+50),ahead=(CityI16)(types[c->type].wide>80 ? 200 : 20);
    CityU16 i,best=0; CityI32 d,most=-1,x=c->x,z=c->z; CityI16 sn=CitySine((CityU16)(c->heading>>8)),cs=CitySine((CityU16)((c->heading>>8)+256)); Parked *p;
    door[0][0]=door[3][0]=(CityI16)-wide; door[1][0]=wide; door[2][0]=0; door[0][1]=door[1][1]=door[3][1]=ahead; door[2][1]=(CityI16)(types[c->type].rear-60);
    for(i=0;i<PARKED;i++) {                   /* a free place, or that of the farthest car */
        if(c->parked[i].type==NO_CAR) { best=i; break; }
        d=Far(c,c->parked[i].x,c->parked[i].z); if(d>most) { most=d; best=i; }
    }
    CrashDrop(c,(CityU16)(TRAFFIC+best)); p=&c->parked[best]; p->x=x; p->z=z; p->heading=(CityU16)(c->heading>>8); p->type=c->type; p->paint=c->paint;
    c->foot=1; c->leaving=0; c->speed=c->steer=0; c->pushX=c->pushZ=c->spin=0;
    for(i=0;i<4;i++) {
        c->x=x+((MUL(door[i][0],cs)+MUL(door[i][1],sn))>>4); c->z=z+((MUL(door[i][1],cs)-MUL(door[i][0],sn))>>4);
        if(!Bump(c)) break;
    }
    c->x&=PLACE_MASK; c->z&=PLACE_MASK;
    c->slideX=(CityI16)(c->slideX+Slide(x,c->x)); c->slideZ=(CityI16)(c->slideZ+Slide(z,c->z));
}
#define REACH (18*16)              /* from the line through the middle of a car, from bumper to bumper */
CityU16 CarReach(const Car *c)
{
    CityU16 i,way,type,best=0; CityI32 x,z,d,least=(CityI32)REACH*REACH; CityI16 dx,dz,u,s,k,half;
    if(!c->foot) return 0;
    for(i=0;i<PARKED+TRAFFIC;i++) {
        if(i<PARKED) { const Parked *p=&c->parked[i]; if(p->type==NO_CAR) continue; x=p->x; z=p->z; way=p->heading; type=p->type; }
        else { if(c->traffic[i-PARKED].column==NOWHERE) continue; way=TrafficPlace(c,(CityU16)(i-PARKED),&x,&z); type=CarTraffic((CityU16)(i-PARKED)); }
        dx=Slide(c->x,x); dz=Slide(c->z,z); if(dx>800 || dx<-800 || dz>800 || dz<-800) continue;
        s=CitySine(way); k=CitySine((CityU16)(way+256)); half=types[type].front;
        u=(CityI16)((MUL(dx,s)+MUL(dz,k))>>8); if(u>half) u=half; else if(u<-half) u=(CityI16)-half;
        dx=(CityI16)(dx-(MUL(u,s)>>8)); dz=(CityI16)(dz-(MUL(u,k)>>8));
        d=MUL(dx,dx)+MUL(dz,dz); if(d<least) { least=d; best=(CityU16)(i+1); }
    }
    return best;
}
static void GetIn(Car *c)
{
    CityU16 n=CarReach(c); CityI32 x=c->x,z=c->z;
    if(!n--) return;
    CrashDrop(c,(CityU16)(n<PARKED ? TRAFFIC+n : n-PARKED));
    if(n<PARKED) {
        Parked *p=&c->parked[n]; c->x=p->x; c->z=p->z; c->heading=(CityI32)p->heading<<8; c->type=p->type; c->paint=p->paint; p->type=NO_CAR;
    } else {                                  /* its driver goes on in another one, somewhere else */
        n=(CityU16)(n-PARKED); c->heading=(CityI32)TrafficPlace(c,n,&c->x,&c->z)<<8; c->type=(CityU8)CarTraffic(n); c->paint=(CityU8)CarCoat(n);
        c->traffic[n].column=NOWHERE;
    }
    c->foot=0; c->speed=c->steer=0;
    c->slideX=(CityI16)(c->slideX+Slide(x,c->x)); c->slideZ=(CityI16)(c->slideZ+Slide(z,c->z));
}
/* Speed and turn, 1/256 of the unit of a heading a tick. */
static CityI32 Drive(Car *c, CityU16 keys, CityI16 n, CityI16 turn)
{
    CityI16 v=c->speed,top; const CarType *t=CarKind(c->type);
    top=(CityI16)(OnStreet(c) ? t->top : t->top/5*2);
    if(c->leaving) v=CarToward(v,0,(CityI16)(t->brake*n));
    else if(keys&KEY_BRAKE) v=v>0 ? CarToward(v,0,(CityI16)(t->brake*n)) : CarToward(v,-1300,(CityI16)(18*n));
    else if((keys&KEY_GAS) && v<=top) v=v<0 ? CarToward(v,0,(CityI16)(60*n)) : CarToward(v,top,(CityI16)((v<=t->top>>1 ? t->start : t->go)*n));
    else v=CarToward(v,0,(CityI16)((v>top ? 45 : 9)*n));
    c->speed=v; c->steer=CarToward(c->steer,turn,(CityI16)((turn ? 14 : 22)*n));
    top=v>TURN_FULL ? TURN_FULL : v<-TURN_FULL ? -TURN_FULL : v;
    /* At most 125 degrees a second, less at full speed. */
    return MUL(c->steer,top)/TURN_FULL*(v>3000 ? t->turn-(v-3000)/6 : t->turn)/256;
}
static CityI32 Walk(Car *c, CityU16 keys, CityI16 n, CityI16 turn)
{
    c->speed=CarToward(c->speed,(CityI16)(keys&KEY_GAS ? 1500 : keys&KEY_BRAKE ? -700 : 0),(CityI16)(80*n));
    c->steer=CarToward(c->steer,turn,(CityI16)(30*n)); return MUL(c->steer,1000)/256;
}
void CarMove(Car *c, CityU16 keys, CityU16 ticks)
{
    CityI16 n,v,turn,back; CityI32 d,x,z; CityU16 turned,hit,hard=0;
    if(ticks>25) ticks=25;                    /* after a pause */
    c->clock=(CityU16)(c->clock+ticks); TrafficMove(c,(CityI16)ticks); CrashWait(c,ticks);
    if((keys&KEY_USE) && !c->held) { if(c->foot) GetIn(c); else c->leaving=1; }
    c->held=(CityU8)((keys&KEY_USE)!=0);
    c->bumped=0; c->braking=(CityU8)(((keys&KEY_BRAKE) || c->leaving) && c->speed>0 && !c->foot);
    turn=(CityI16)(keys&KEY_LEFT ? keys&KEY_RIGHT ? 0 : -256 : keys&KEY_RIGHT ? 256 : 0);
    while(ticks) {
        n=(CityI16)(ticks>4 ? 4 : ticks); ticks=(CityU16)(ticks-n);     /* short steps: no jump through a tree */
        if(c->leaving && !c->speed && !c->pushX && !c->pushZ) GetOut(c);
        d=(c->foot ? Walk(c,keys,n,turn) : Drive(c,keys,n,turn))*n; v=c->speed;
        c->heading=(c->heading+d+MUL(c->spin,n))&0x3FFFFL; x=c->x+c->slideX*16L; z=c->z+c->slideZ*16L; back=c->back;
        c->x+=MUL(v,CitySine((CityU16)(c->heading>>8)))/4096*n+(MUL(c->pushX,n)>>4);
        c->z+=MUL(v,CitySine((CityU16)((c->heading>>8)+256)))/4096*n+(MUL(c->pushZ,n)>>4);
        hit=Bump(c); if(hit) { c->bumped=BUMP_SOFT; if(hit>900) { hard=1; c->bumped=BUMP_HARD; c->nod=(CityI8)(hit>2900 ? 46 : hit>>6); } }
        if(!c->foot && CrashPeople(c,OWN_CAR)) { c->bumped=BUMP_SOMEBODY; c->speed=(CityI16)(c->speed-c->speed/10); }
        CrashMove(c,n); v=c->speed; c->x&=PLACE_MASK; c->z&=PLACE_MASK;
        /* The camera follows turns, and the way from one car to another, a little later. */
        d=(c->heading-c->view)&0x3FFFFL; if(d>=0x20000L) d-=0x40000L;
        c->view=(c->view+d*n/20)&0x3FFFFL;
        c->nod=(CityI8)CarToward(c->nod,(CityI16)(c->foot || (c->bumped && !hard) ? 0 : c->braking ? 36 : (keys&KEY_GAS) && v>0 && v<4000 ? -20 : 0),n);
        c->back=CarToward(c->back,(CityI16)(c->foot ? FOOT_BACK : types[c->type].back),(CityI16)(4*n));
        v=c->slideX; c->slideX=CarToward(v,0,(CityI16)((((v<0 ? -v : v)>>4)+1)*n));
        v=c->slideZ; c->slideZ=CarToward(v,0,(CityI16)((((v<0 ? -v : v)>>4)+1)*n));
        /* The surface of the road goes by as far as the camera really moved, not as the wheels turn. */
        x=CarApart(c->x+c->slideX*16L,x); z=CarApart(c->z+c->slideZ*16L,z); turned=(CityU16)(c->view>>8);
        c->path+=((MUL(x,CitySine(turned))+MUL(z,CitySine((CityU16)(turned+256))))>>4)-(CityI32)(c->back-back)*256;
    }
}
