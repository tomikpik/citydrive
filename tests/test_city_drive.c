#include "street.h"
#include "mq.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* CityDrive on a small GPU model. "views": 144 car states and pictures to standard
 * output for the emulator test. With CITY_FEW=1: 16 colours, not 32. */
#include "art.h"
#include "mq_model.h"
static unsigned char full[25600];
#define ART0 131200UL
#define ART1 156800UL
#define ART2 182400UL
#define ART3 208000UL            /* the stored cars */
static CityU8 pal[STREET_TONES];
/* Is this a byte that a pixel can have? With many colours the few pebbles in grass and sand have another kind. */
static int Plain(unsigned b) { return streetMany ? b==pal[b&63] : (b&~SHADED)==TONE(b&15); }
static int Fine(unsigned b)          /* or a pixel of the sky at the horizon in a shadow: its own kind, too */
{
    return Plain(b) || (streetMany && (Plain(b^pal[2]^pal[14]) || ((b&48)==48 && b>>6==pal[16+(b&15)]>>6)));
}
static CityU16 Draw(const Car *c, unsigned cull)
{
    CityU16 n;
    memset(page,0xEE,25600); MQBegin(0); n=StreetDraw(c,(CityU16)cull,pal); MQEnd(); assert(!mqFailed); return n;
}
static unsigned long seed=1;
static unsigned Random(unsigned n) { seed=(seed*1103515245UL+12345UL)&0x7FFFFFFFUL; return (unsigned)((seed>>8)%n); }
static void Photos(void)
{
    static CityU8 *all; unsigned i; char name[64]; FILE *f; if(all) return;
    all=malloc(2*CAR_TYPES*65536UL); assert(all);
    for(i=0;i<2*CAR_TYPES;i++) { sprintf(name,"res/cars%u.bin",i<CAR_TYPES ? i : 10-CAR_TYPES+i); f=fopen(name,"rb"); assert(f); assert(fread(all+i*65536UL,1,65536UL,f)>3); fclose(f); streetPhoto[i]=all+i*65536UL; }
    for(i=0;i<STREET_FOLK+2;i++) {
        static const char *const names[]={"folk0","folk1","folk2","folk3","folk4","folk5","player","shade","lying","crowns","ground"}; CityU8 *p=malloc(65536UL);
        sprintf(name,"res/%s.bin",names[i]); f=fopen(name,"rb"); assert(p && f); assert(fread(p,1,65536UL,f)>1000); fclose(f); if(i<STREET_FOLK) streetFolk[i]=p; else if(i==STREET_FOLK) artCrowns=p; else artGround=p;
    }
}
/* The chip works as described, in any of the ways the datasheet leaves open. */
static CityU16 Setup(unsigned anchor, unsigned out)
{
    unsigned i; CityU16 f; StreetMany((CityU16)!getenv("CITY_FEW"),pal);
    for(i=0;i<STREET_TONES;i++) assert(pal[i]!=ART_KEY && (!streetMany || (pal[i]&63)==i));
    anchored=anchor; broken=out; Photos(); f=ArtTest(vram+ART0,ART0); ArtPage(vram+ART0,0,pal); ArtPage(vram+ART1,1,pal); ArtRoad(vram+ART2,pal,(CityU16)(f&ART_GRAIN)); StreetRoad(ART2); StreetSoft(f,ART0,ART1); StreetKeep(ART3+160,vram); return f;
}
static void Put(unsigned long v, int n) { while(n--) putchar((int)((v>>(n*8))&255)); }
static void State(const Car *c)   /* as it lies in the memory of the 68000 */
{
    int k;
    Put((unsigned long)c->x,4); Put((unsigned long)c->z,4); Put((unsigned long)c->heading,4); Put((unsigned long)c->view,4);
    Put((unsigned)c->speed&65535U,2); Put((unsigned)c->steer&65535U,2); Put(c->braking,1); Put(c->bumped,1);
    for(k=0;k<TRAFFIC;k++) { const Mover *m=&c->traffic[k]; Put(m->column,1); Put(m->row,1); Put(m->way,1); Put(m->turn,1); Put((unsigned)m->at&65535U,2); }
    Put(c->clock,2); Put(c->dice,2); Put((unsigned long)c->path,4); Put(c->type,1); Put(c->paint,1);
    Put(c->foot,1); Put(c->leaving,1); Put(c->held,1); Put((unsigned)c->nod&255U,1); Put((unsigned)c->back&65535U,2); Put((unsigned)c->slideX&65535U,2); Put((unsigned)c->slideZ&65535U,2);
    for(k=0;k<PARKED;k++) { const Parked *p=&c->parked[k]; Put((unsigned long)p->x,4); Put((unsigned long)p->z,4); Put(p->heading,2); Put(p->type,1); Put(p->paint,1); }
#define TWO(v) Put((unsigned)(v)&65535U,2)
    TWO(c->pushX); TWO(c->pushZ); TWO(c->spin); TWO(c->going); TWO(c->loose); TWO(c->late); TWO(c->beat);
    for(k=0;k<SHOVES;k++) { const Shove *s=&c->shove[k]; Put(s->who,1); Put(s->state,1); TWO(s->x); TWO(s->z); TWO(s->turn); TWO(s->vx); TWO(s->vz); TWO(s->spin); TWO(s->time); }
    for(k=0;k<FALLEN;k++) { const Fallen *f=&c->fallen[k]; TWO(f->x); TWO(f->z); TWO(f->up); TWO(f->vx); TWO(f->vz); TWO(f->vy); TWO(f->turn); TWO(f->man); TWO(f->time); Put(f->state,1); Put(f->spare,1); }
}
/* Somewhere on a street of the town, anywhere: a drive of its own would not see all districts. */
static void Jump(Car *c)
{
    unsigned column,row,north; const CityU8 *b;
    do { column=Random(32); row=Random(32); north=Random(2); b=CityBlock((CityI16)column,(CityI16)row); } while(!(b[0]&(north ? BLOCK_EAST : BLOCK_NORTH)));
    c->x=(CityI32)(column*BLOCK+(north ? 73 : Random(80)))*256; c->z=(CityI32)(row*BLOCK+(north ? Random(80) : 55))*256;
    c->x&=PLACE_MASK; c->z&=PLACE_MASK; c->heading=c->view=(CityI32)(north ? 0 : 256)<<8; c->speed=0; c->slideX=c->slideZ=0; c->back=(CityI16)(c->foot ? FOOT_BACK : CarKind(c->type)->back);
    for(row=0;row<TRAFFIC;row++) c->traffic[row].column=NOWHERE;
}
static unsigned stops[PHASES];
static void Stop(CityU16 phase) { assert(phase<PHASES); stops[phase]++; }
static void Free(const Car *c)    /* never inside a building, never in the sea */
{
    int column=(int)((c->x+64*256L)>>15),row=(int)((c->z+64*256L)>>15); const Lot *l=CityLot((CityI16)column,(CityI16)row);
    long x=labs((long)c->x-column*32768L),z=labs((long)c->z-row*32768L),w=(c->foot ? 2 : 5)*256L;
    if(l->kind==WATER) w+=LOT*256L-256; else if(l->kind==PARK) w+=20*256L; else if(l->kind==HOUSE) w+=COTTAGE*256L; else if(l->kind<PARK) w+=WIDE*256L; else return;
    assert(x>=w || z>=w);
}
/* Do two rectangles of the real size of the cars, turned as they are, cover each other? */
static int Cover(CityI32 x, CityI32 z, CityU16 way, const CarType *a, CityU16 other, const CarType *b)
{
    unsigned k; double s[2],c[2],dx=x/16.,dz=z/16.,l[2],w[2],u[2][2]; const CarType *t[2]; t[0]=a; t[1]=b;
    s[0]=CitySine(way)/256.; c[0]=CitySine((CityU16)(way+256))/256.; s[1]=CitySine(other)/256.; c[1]=CitySine((CityU16)(other+256))/256.;
    for(k=0;k<2;k++) { l[k]=t[k]->front; w[k]=t[k]->wide; }
    u[0][0]=fabs(s[0]*s[1]+c[0]*c[1]); u[0][1]=fabs(s[0]*c[1]-c[0]*s[1]);
    for(k=0;k<2;k++) {
        if(fabs(dx*s[k]+dz*c[k])>=l[k]+l[1-k]*u[0][0]+w[1-k]*u[0][1]) return 0;
        if(fabs(dx*c[k]-dz*s[k])>=w[k]+l[1-k]*u[0][1]+w[1-k]*u[0][0]) return 0;
    }
    return 1;
}
/* Cars standing in each other. Those that were hit bump as discs against a rectangle: a corner may cover the other one
 * for a moment. Those in their lanes never. */
static unsigned long pushed;
static unsigned Shoved(const Car *c, CityU16 who) { unsigned k; for(k=0;k<SHOVES;k++) if(c->shove[k].state && c->shove[k].who==who) return c->shove[k].state; return 0; }
static unsigned Clash(const Car *c)       /* cars standing in each other */
{
    CityU16 a,b,m,o; CityI32 x,z,u,v; unsigned n=0;
    for(a=0;a<TRAFFIC;a++) for(b=0;b<a;b++) {
        if(c->traffic[a].column==NOWHERE || c->traffic[b].column==NOWHERE) continue;
        m=TrafficPlace(c,a,&x,&z); o=TrafficPlace(c,b,&u,&v); if(!Cover(x-u,z-v,m,CarKind(CarTraffic(a)),o,CarKind(CarTraffic(b)))) continue;
        if(Shoved(c,a) || Shoved(c,b)) pushed++; else n++;
    }
    return n;
}
/* A car, its picture, and the car after a move, for the emulator. */
static void View(const Car *c, unsigned n)
{
    static const CityU8 key[4]={KEY_USE|KEY_GAS,KEY_GAS|KEY_RIGHT,KEY_USE,KEY_BRAKE|KEY_LEFT}; Car after=*c;
    StreetMood((CityU16)((n>>1)&1)); StreetCamera((CityU16)(n&1)); Draw(c,1); StreetMood(0); StreetCamera(0);
    State(c);
    fwrite(page,1,sizeof(full),stdout); CarMove(&after,n<64 ? KEY_GAS|KEY_LEFT : key[n&3],3); State(&after);
}
static unsigned Equal(const Car *c)       /* hiding must not change the picture */
{
    unsigned k; Draw(c,0); memcpy(full,page,sizeof(full)); Draw(c,1);
    for(k=0;k<25600;k++) if(page[k]!=full[k] || !Fine(page[k])) { printf("on foot: hiding changes pixel %u,%u (%u instead of %u)\n",k%160,k/160,page[k],full[k]); return 0; }
    return 1;
}
static unsigned Standing(const Car *c) { unsigned i,n=0; for(i=0;i<PARKED;i++) n+=c->parked[i].type!=NO_CAR; return n; }
/* Gets out and in at random, walks, takes cars from the street. */
static unsigned OnFoot(unsigned views)
{
    Car c; unsigned i,k,n=64,out=0,in=0,taken=0,walked=0,left,close=0,bumps=0; CityU16 keys=0,foot;
    memset(&c,0,sizeof(c)); CarStart(&c); seed=4;
    for(i=0;i<60000;i++) {
        if(i%40==0) keys=(CityU16)((Random(5) ? KEY_GAS : KEY_BRAKE)|(Random(2) ? 0 : Random(2) ? KEY_LEFT : KEY_RIGHT));
        k=Random(c.foot ? 40 : 500)==0 ? KEY_USE : 0; foot=c.foot; left=Standing(&c);
        { CityU16 j; for(j=0;j<PARKED;j++) if(c.parked[j].type!=NO_CAR) assert(c.parked[j].type<CAR_TYPES && c.parked[j].x>=0 && c.parked[j].x<=PLACE_MASK && c.parked[j].z>=0 && c.parked[j].z<=PLACE_MASK); }
        if(c.foot && i%350==349) { CityU16 j=(CityU16)Random(TRAFFIC); CityI32 x,z; if(c.traffic[j].column!=NOWHERE) { TrafficPlace(&c,j,&x,&z); c.x=(x+12*256L)&PLACE_MASK; c.z=z; } }      /* to a car of the traffic */
        CarMove(&c,(CityU16)(keys|k),3); Free(&c); walked+=c.foot; bumps+=c.bumped;
        assert(c.x>=0 && c.x<=PLACE_MASK && c.z>=0 && c.z<=PLACE_MASK && c.back>=FOOT_BACK && c.back<=62*16 && labs(c.slideX)<=640 && labs(c.slideZ)<=640);
        if(foot!=c.foot) { if(foot) { in++; taken+=left==Standing(&c); } else { out++; assert(!c.speed || c.speed<=1500); } }
        if(views) { if(i%470==469 && n<112) { View(&c,n); n++; } if(n==112) return 0; continue; }
        if(i%31==0 || foot!=c.foot) { close++; if(!Equal(&c)) return 1; }
    }
    fprintf(stderr,"on foot %u %% of the time, out %u, in %u, %u from the traffic, %u bumps, %u pictures\n",walked/600,out,in,taken,bumps,close);
    assert(out>50 && in>50 && taken>10);
    /* The plain way: stop, out at the left door, in again; nothing but the camera has moved. */
    memset(&c,0,sizeof(c)); CarStart(&c); for(i=0;i<100;i++) CarMove(&c,KEY_GAS,3);
    CarMove(&c,KEY_USE,3); assert(c.leaving && !c.foot); for(i=0;i<60;i++) CarMove(&c,0,3);
    assert(c.foot && !c.leaving && CarReach(&c) && c.parked[3].type==CAR_SALOON && c.x<c.parked[3].x);
    { CityI32 x=c.parked[3].x,z=c.parked[3].z; CarMove(&c,KEY_USE,3); assert(!c.foot && c.x==x && c.z==z && c.parked[3].type==NO_CAR); }
    for(i=0;i<200;i++) CarMove(&c,0,3);
    assert(c.back==CarKind(c.type)->back && !c.slideX && !c.slideZ && !c.foot);
    return 0;
}
/* Cars that slide and people who fly, 32 pictures for the emulator. */
static void Wild(void)
{
    Car c; unsigned i,k,n=112,last=0,busy,slides=0,flies=0; CityU16 keys=KEY_GAS; memset(&c,0,sizeof(c)); CarStart(&c); seed=11;
    for(i=0;n<144;i++) {
        assert(i<400000); if(i%50==0) keys=(CityU16)((Random(9) ? KEY_GAS : KEY_BRAKE)|(Random(3) ? 0 : Random(2) ? KEY_LEFT : KEY_RIGHT));
        if(i%700==699) { CityI32 x,z; CityU16 a=(CityU16)Random(TRAFFIC); Jump(&c); for(k=0;k<400;k++) CarMove(&c,0,3); if(c.traffic[a].column!=NOWHERE) { c.heading=c.view=(CityI32)TrafficPlace(&c,a,&x,&z)<<8; c.x=(x+Random(8)*256L)&PLACE_MASK; c.z=z; c.speed=4000; } }
        CarMove(&c,keys,3); Free(&c);
        for(k=busy=0;k<SHOVES;k++) if(c.shove[k].state) { busy|=c.shove[k].state==SHOVE_SLIDES; assert(c.shove[k].who<TRAFFIC+PARKED); }
        for(k=0;k<FALLEN;k++) busy|=(unsigned)(c.fallen[k].state ? 2 : 0);
        for(k=0;k<SHOVES;k++) if(!c.loose) assert(!c.shove[k].state);
        if(!busy || i<last+20 || (busy==1 && slides>flies+8) || (busy==2 && flies>slides+8)) continue;
        View(&c,n++); last=i; slides+=busy&1; flies+=busy>>1;
    }
    fprintf(stderr,"wild drive: %u steps, %u pictures with sliding cars, %u with people run over\n",i,slides,flies); assert(slides>7 && flies>7);
}
/* The third part of the map holds what the streets of the first say. */
static CityU16 SlowSides(const CityU8 *b)
{
    CityU16 k=(CityU16)((b-cityTown)>>1),s=0;
    if(b[0]&BLOCK_EAST) s=1;
    if(b[0]&BLOCK_NORTH) s|=2;
    if(cityTown[((k&~31U)|((k-1)&31))<<1]&BLOCK_EAST) s|=4;
    if(cityTown[((k-32)&1023)<<1]&BLOCK_NORTH) s|=8;
    return s;
}
static CityU16 SlowCuts(const CityU8 *b, CityU16 sides)
{
    CityU16 k=(CityU16)((b-cityTown)>>1),c=(CityU16)(k&31),r=(CityU16)(k>>5),cut=0;
    if(!(sides&12) && CityWays((CityU16)(c-1),(CityU16)(r-1))) cut=1;
    if(!(sides&9) && CityWays(c,(CityU16)(r-1))) cut|=2;
    if(!(sides&3) && CityWays(c,r)) cut|=4;
    if(!(sides&6) && CityWays((CityU16)(c-1),r)) cut|=8;
    return cut;
}
int main(int argc, char **argv)
{
    Car c; unsigned k0,i,k,keys=0,shown=0,bumps=0; unsigned long drawn=0,all=0,some=0,most=0,moved=0,clash=0,still=0; long far=0; unsigned long there=0; Mover before[TRAFFIC];
    (void)argv; for(i=0;i<1024;i++) { const CityU8 *p=cityTown+2*i; CityU16 s=SlowSides(p); assert(CitySides(p)==s && CityCuts(p)==SlowCuts(p,s)); }
    memset(&c,0,sizeof(c)); CarStart(&c); StreetInit(); memset(before,0,sizeof(before));
    k=Setup(0,0); assert(k==(ART_MIX|ART_DIM|ART_SPRITE|ART_LINE|ART_ROAD|ART_GRAIN|ART_SHADE|ART_SOFT)); assert(Setup(0,512)==(k&~ART_SHADE)); assert(Setup(0,1024)==(k&~ART_SOFT)); assert(Setup(0,256)==(k&~ART_GRAIN));
    assert(Setup(1,1)==(k&~(ART_MIX|ART_DIM|ART_LINE|ART_SOFT))); assert(Setup(1,45+512)==0); assert(Setup(1,20)==(ART_MIX|ART_ANCHOR|ART_SPRITE|ART_ROAD|ART_GRAIN|ART_SHADE));
    assert(artGood==0 && artBad[0].line==0 && artBad[0].count==0 && artBad[2].line==2);
    k=Setup(1,64); assert(!(k&ART_LINE) && artGood==(0x3FF&~0x30) && artBad[1].line==5 && artBad[2].count==0xFFFF);
    k=Setup(1,128); assert((k&ART_LINE) && artGood==0xFF && artBad[0].line==8);
    k=Setup(1,0); assert(k==(ART_MIX|ART_ANCHOR|ART_DIM|ART_SPRITE|ART_LINE|ART_ROAD|ART_GRAIN|ART_SHADE|ART_SOFT) && artGood==0x3FF && artBad[0].count==0xFFFF); k0=k;
    for(i=0;i<60000;i++) {        /* drive about at random, half an hour */
        if(c.bumped && Random(20)==0) { keys=KEY_BRAKE|(Random(2) ? KEY_LEFT : KEY_RIGHT); }
        if(i%60==0) keys=(Random(8) ? KEY_GAS : KEY_BRAKE)|(Random(3) ? 0 : Random(2) ? KEY_LEFT : KEY_RIGHT);
        CarMove(&c,(CityU16)keys,3); Free(&c); bumps+=c.bumped; { CityU16 a; CityI32 x,z; for(a=0;a<TRAFFIC;a++) if(c.traffic[a].column!=NOWHERE) { TrafficPlace(&c,a,&x,&z); there++; assert(x>=0 && x<=PLACE_MASK && z>=0 && z<=PLACE_MASK); moved+=c.traffic[a].at!=before[a].at; before[a]=c.traffic[a]; } clash+=Clash(&c); } if(CarKmh(&c)>far) far=CarKmh(&c);
        assert(c.x>=0 && c.x<=PLACE_MASK && c.z>=0 && c.z<=PLACE_MASK);
        if(i%1500==1499) Jump(&c);            /* half a minute in every district */
        if(i%30) continue;
        if(argc>1) {
            if(shown==64) break;
            if(i%930) continue;
            View(&c,shown);
            shown++; continue;
        }
        if(i%600==0) {            /* where patterns start must not matter; every subset works */
            StreetLeave(PART_MARKS);       /* but for the worn lanes, see Wear */
            Draw(&c,1); memcpy(full,page,sizeof(full)); anchored=0; StreetSoft((CityU16)(k0&~ART_ANCHOR),ART0,ART1); Draw(&c,1); assert(!memcmp(full,page,sizeof(full))); StreetLeave(0); Draw(&c,1); memcpy(full,page,sizeof(full));
            StreetProbe(Stop); Draw(&c,1); StreetProbe(0); assert(!memcmp(full,page,sizeof(full)));            for(k=0;k<4;k++) { StreetSoft((CityU16)(k0&~(ART_ANCHOR|(k&1 ? ART_DIM : 0)|(k&2 ? ART_SPRITE : 0))),ART0,ART1); Draw(&c,0); memcpy(full,page,sizeof(full)); Draw(&c,1); assert(!memcmp(full,page,sizeof(full))); }
            /* A chip that leaves out lines cut off at the side: the same picture. */
            StreetSoft((CityU16)k0,ART0,ART1); anchored=1; Draw(&c,1); memcpy(full,page,sizeof(full)); broken=128; Draw(&c,1); assert(!memcmp(full,page,sizeof(full))); broken=0; anchored=0;
            StreetSoft(0,0,0); Draw(&c,1); anchored=1; StreetSoft((CityU16)k0,ART0,ART1);
        }
        StreetMood((CityU16)(i/30%STREET_MOODS)); StreetCamera((CityU16)(i/90&1));
        rects=0; Draw(&c,0); all+=rects; memcpy(full,page,sizeof(full));
        rects=0; drawn+=Draw(&c,1); some+=rects; if(rects>most) most=rects;
        for(k=0;k<25600;k++) assert(Fine(page[k]));
        if(i/90&1) for(k=70;k<132;k++) memcpy(page+k*160+44,full+k*160+44,72);     /* a shaken car: a stored picture has its fine patterns one row off */
        if(memcmp(full,page,sizeof(full))) {
            for(k=0;full[k]==page[k];k++) { }
            printf("picture %u: hiding changes pixel %u,%u (%u instead of %u)\n",i,k%160,k/160,page[k],full[k]); return 1;
        }
        shown++; StreetMood(0); StreetCamera(0);
    }
    if(OnFoot(argc>1)) return 1;
    if(argc>1) { Wild(); return 0; }
    for(k=0;k<PHASES;k++) assert(stops[k]);
    for(i=0;i<60000;i++) {        /* what stands still does not move the road under it */
        CityI32 path=c.path,x=c.x,z=c.z,view=c.view; CityI16 back=c.back,sx=c.slideX,sz=c.slideZ;
        CarMove(&c,KEY_GAS|(i%900>800 ? KEY_LEFT : 0),3); if(x==c.x && z==c.z && view==c.view && back==c.back && sx==c.slideX && sz==c.slideZ) { still++; assert(path==c.path); }
    }
    assert(still>1000);
    { CityI32 path,from; CarStart(&c); path=c.path; from=c.z; for(i=0;i<300;i++) CarMove(&c,KEY_GAS,3); i=(unsigned)labs((long)((c.path-path)/16-(c.z-from))&PLACE_MASK); assert(i<512 || i>PLACE_MASK-512); }
    CarStart(&c); for(i=0;i<300;i++) { CityU16 k; for(k=0;k<TRAFFIC;k++) c.traffic[k].column=NOWHERE; CarMove(&c,KEY_GAS,3); }   /* straight on along the street, alone */
    assert(!c.bumped && c.heading==0 && CarKmh(&c)>=88);
    for(i=0;i<100;i++) CarMove(&c,KEY_BRAKE,3);
    assert(c.speed<0);
    fprintf(stderr,"traffic: moving %lu %% of the time, %lu cars around the player, %lu overlaps in %u steps, %lu of cars just hit\n",moved*100/there,there/60000,clash,60000U,pushed); assert(!clash && pushed<60);
    printf("CityDrive: %u pictures, %lu rectangles (at most %lu), without hiding %lu, %lu.%lu buildings; top %ld km/h, %u bumps\n",
        shown,some/shown,most,all/shown,drawn/shown,drawn*10/shown%10,far,bumps);
    return 0;
}
