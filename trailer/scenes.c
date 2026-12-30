/* Scenes for the trailer of CityDrive, drawn by the code of the game itself on the small model of the graphics chip
 * (tests/mq_model.h). The car is driven with the buttons of the Palm: a small autopilot presses them.
 *   scenes drive MOOD TYPE PAINT COLUMN ROW WAY ROUTE BEFORE FRAMES SEED [SPEED [RADIUS RADIUS]]
 *   scenes same|flight|beach|menu|map|logo ...  see main
 * To the standard output, 50 pictures a second: mood, buttons, km/h, flags (1 bump, 2 menu), then 160 x 160 states. */
#include "street.h"
#include "mq.h"
#include "art.h"
#include "title.h"
#include "world.h"
#include "stickers.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "mq_model.h"
#define STEP 2                    /* ticks of 10 ms a picture */
static CityU8 pal[STREET_TONES]; static Car car; static int bumps,dry; static double sum,least=1e9,seen; static int bins;      /* dry: nothing is drawn, for the choice of a seed */
static void Judge(void)
{
    int i; double a=(car.view>>8)/512.*3.14159265; sum+=car.speed; if(car.speed<least) least=car.speed;
    for(i=0;i<TRAFFIC;i++) if(car.traffic[i].column!=NOWHERE) {
        CityI32 tx,tz; double dx,dz,f,s; TrafficPlace(&car,(CityU16)i,&tx,&tz); dx=(tx-car.x)/256.; dz=(tz-car.z)/256.; f=dx*sin(a)+dz*cos(a); s=dx*cos(a)-dz*sin(a); if(f>0 && f<200 && s<f*.6+15 && s>-f*.6-15) { seen++; if(CarTraffic((CityU16)i)==CAR_GARBAGE) bins++; }
    }
}
static CityU8 *Load(const char *name)
{
    char path[80]; FILE *f; CityU8 *p=calloc(65536UL,1); sprintf(path,"res/%s.bin",name); f=fopen(path,"rb"); assert(f && p); if(!fread(p,1,65536UL,f)) exit(1); fclose(f); return p;
}
static void Setup(void)
{
    static const char *const names[]={"folk0","folk1","folk2","folk3","folk4","folk5","player","shade","lying","crowns","ground"}; char b[16]; unsigned i; CityU16 f;
    StreetMany(1,pal); StreetInit(); anchored=1; broken=0;
    for(i=0;i<2*CAR_TYPES;i++) { sprintf(b,"cars%u",i<CAR_TYPES ? i : 10-CAR_TYPES+i); streetPhoto[i]=Load(b); }
    for(i=0;i<STREET_FOLK+2;i++) { CityU8 *p=Load(names[i]); if(i<STREET_FOLK) streetFolk[i]=p; else if(i==STREET_FOLK) artCrowns=p; else artGround=p; }
    f=ArtTest(vram+131200,131200); ArtPage(vram+131200,0,pal); ArtPage(vram+156800,1,pal); ArtRoad(vram+182400,pal,64); StreetRoad(182400); StreetSoft(f,131200,156800); StreetKeep(208000,vram);
}
static void Out(unsigned mood, unsigned keys, unsigned flags) { putchar((int)mood); putchar((int)keys); putchar((int)CarKmh(&car)); putchar((int)flags); fwrite(page,1,25600,stdout); }
static void Shot(unsigned mood, unsigned keys)
{
    Judge(); if(dry) return;
    StreetMood((CityU16)mood); StreetCamera(1); memset(page,0xEE,25600); MQBegin(0); StreetDraw(&car,1,pal); MQEnd(); assert(!mqFailed); Out(mood,keys,car.bumped!=0);
}
/* ---- the autopilot ---- The way is known before: a point for each unit on the right-hand lane, with an arc at every turn. A
 * letter of the route for each crossing: S, L or R; s: straight on to the next one, but winding from lane to lane. The buttons are
 * pressed so that the car goes to a point a little ahead. Somebody slow is overtaken where nobody comes. */
#define LONG 6000
#define WAVE 170                  /* one winding to the other lane and back */
static const int dirX[4]={0,1,0,-1},dirZ[4]={1,0,-1,0};       /* ahead; to the right is ahead of the next way */
static struct { float x,z; short way; char bend; } path[LONG]; static int points,here,turns; static double aside;
static const char *route; static long speed=9000; static double tight=36,easy=50;     /* radius of turns to the right, to the left */
static void Point(double x, double z, int way, int bend) { if(points<LONG) { path[points].x=(float)x; path[points].z=(float)z; path[points].way=(short)way; path[points++].bend=(char)bend; } }
static void Straight(double *x, double *z, int way, double n, int waves)
{
    double d; int rx=dirX[(way+1)&3],rz=dirZ[(way+1)&3]; for(d=0;d<n;d++) { double o=waves ? -8*(1-cos(d/n*waves*6.28319)) : 0; Point(*x+dirX[way]*d+rx*o,*z+dirZ[way]*d+rz*o,way,waves ? 's' : 0); }
    *x+=dirX[way]*n; *z+=dirZ[way]*n;
}
static void Plan(double x, double z, int way, int column, int row)        /* from here on; the first crossing */
{
    const char *r=route; int more=40; points=here=turns=0; aside=0;
    while(more-- && points<LONG-400) {
        char c=*r ? *r++ : 'S'; double mx=column*128+64,mz=row*128+64; int right=(way+1)&3,next=c=='R' ? right : c=='L' ? (way+3)&3 : way,k;
        if(next==way) {
            int n=0; if(c=='s') { while(*r=='s') { r++; n++; } }
            { double to=(mx+128*n*dirX[way]-x)*dirX[way]+(mz+128*n*dirZ[way]-z)*dirZ[way]; Straight(&x,&z,way,to,c=='s' ? (int)(to/WAVE+.6) : 0); } column+=n*dirX[way]; row+=n*dirZ[way];
        } else {
            double R=c=='R' ? tight : easy,ix=mx+9*dirX[right]+9*dirX[(next+1)&3],iz=mz+9*dirZ[right]+9*dirZ[(next+1)&3],cx,cz; int steps=(int)(R*1.5708);
            Straight(&x,&z,way,(ix-x)*dirX[way]+(iz-z)*dirZ[way]-R,0); cx=x+R*dirX[next]; cz=z+R*dirZ[next];
            for(k=0;k<steps;k++) { double a=k/(double)steps*1.5708; Point(cx-R*cos(a)*dirX[next]+R*sin(a)*dirX[way],cz-R*cos(a)*dirZ[next]+R*sin(a)*dirZ[way],a<.8 ? way : next,c); }
            x=ix+R*dirX[next]; z=iz+R*dirZ[next]; way=next;
        }
        column+=dirX[way]; row+=dirZ[way];
    }
}
static double Rate(double v) { return (CarKind(car.type)->turn-(v>3000 ? (v-3000)/6 : 0))/900*125*3.14159265/180; }      /* the fastest turn, a second */
static unsigned Steer(void)
{
    double x=car.x/256.,z=car.z/256.,v=car.speed,best=1e9,want=0,h=(car.heading>>8)/512.*3.14159265,a,ahead,bow; unsigned keys=0; int i,k,to=here,slow=0,comes=0,bend=0; long limit=speed;
    for(k=here;k<here+40 && k<points;k++) { double d=hypot(path[k].x-x,path[k].z-z); if(d<best) { best=d; to=k; } }
    for(k=here;k<to;k++) if(path[k].bend && path[k].bend!='s' && path[k+1].bend!=path[k].bend) turns++;
    here=to;
    for(k=here;k<here+110 && k<points;k++) if(path[k].bend) {               /* slower before a turn */
        double R=path[k].bend=='R' ? tight : path[k].bend=='L' ? easy : WAVE*WAVE/7/39.5,u=2500; if(path[k].bend=='s') { u=5000; } else while(u<6200 && (u+50)/4096*100<R*Rate(u+50)*.86) u+=50;
        if(k-here<12+(v>u ? (v-u)/45 : 0) && limit>u) limit=(long)u; if(k-here<100) bend=1;
    }
    for(i=0;i<TRAFFIC;i++) if(car.traffic[i].column!=NOWHERE) {
        CityI32 tx,tz; double f,s,near=1e9; int w=path[here].way,at=0; TrafficPlace(&car,(CityU16)i,&tx,&tz);
        for(k=here;k<here+85 && k<points;k+=2) { double d=hypot(path[k].x-tx/256.,path[k].z-tz/256.); if(d<near) { near=d; at=k-here; } }
        f=(tx/256.-path[here].x)*dirX[w]+(tz/256.-path[here].z)*dirZ[w]; s=(tx/256.-path[here].x)*dirX[(w+1)&3]+(tz/256.-path[here].z)*dirZ[(w+1)&3];
        if(f>-20 && f<200 && s<-9 && s>-28) comes=1;
        if(near<11 || (f>-26 && f<5 && s>-9 && s<11)) { slow=1; if(near<11 && at<75 && (aside>-9 || bend)) { long l=at<38 ? 0 : 3300; if((comes || bend) && l<limit) limit=l; } }
    }
    if(slow && !bend && !comes) want=-18;
    aside+=aside<want ? (want-aside<.5 ? want-aside : .5) : (aside-want<.5 ? want-aside : -.5);
    ahead=path[here].bend=='s' ? 11+v*.0042 : 11+v*.0022; k=here+(int)ahead; if(k>=points) k=points-1;
    { int w=path[k].way; double tx=path[k].x+aside*dirX[(w+1)&3]-x,tz=path[k].z+aside*dirZ[(w+1)&3]-z; a=atan2(tx,tz)-h; while(a>3.14159265) a-=6.2831853; while(a<-3.14159265) a+=6.2831853; ahead=hypot(tx,tz); }
    bow=2*sin(a)/ahead*v/4096*100/Rate(v)*256; if(bow>256) bow=256; if(bow<-256) bow=-256;
    if(bow-car.steer>14) keys|=KEY_RIGHT; else if(bow-car.steer<-14) keys|=KEY_LEFT;
    if(car.speed<limit) keys|=KEY_GAS; else if(car.speed>limit+150) keys|=KEY_BRAKE;
    return keys;
}
static void Place(int type, int paint, int c, int r, int w, int seed)
{
    static const int lane[4][2]={{73,0},{0,55},{55,0},{0,73}}; memset(&car,0,sizeof car); CarStart(&car); CarChoose(&car,(CityU16)type); CarStart(&car); if(paint>=0) car.paint=(CityU8)paint;
    car.x=(CityI32)(c*128+(w==1 ? -40 : w==3 ? 168 : lane[w][0]))*256; car.z=(CityI32)(r*128+(w==0 ? -40 : w==2 ? 168 : lane[w][1]))*256; car.heading=car.view=(CityI32)(w*256)<<8; car.speed=(CityI16)(speed*2/3); car.dice=(CityU16)(77+seed*131); car.clock=(CityU16)(seed*977);
    Plan(car.x/256.,car.z/256.,w,c,r);
}
/* The menu: at the pictures of "when" the arrow is pressed for the next car, at last DRIVE. */
static void Menu(int n, const char *when)
{
    static Car stage; Title t; int i,k,last=-99,next=atoi(when); memset(&t,0,sizeof t); TitlePlace(&stage); StreetLeave(PART_OWN); t.sound=1;
    for(i=0;i<n;i++) {
        unsigned keys=0; if(i==next) { t.type=(CityU16)((t.type+1)%CAR_TYPES); t.slide=120; last=i; when=strchr(when,','); next=when ? atoi(++when) : -1; }
        if(i<last+8) { keys=KEY_RIGHT; t.pressed=TITLE_NEXT; } else t.pressed=0;
        if(i>n-10) keys=KEY_GAS;
        CarMove(&stage,0,STEP); car=stage; StreetMood(0); MQBegin(0); StreetDraw(&stage,1,pal); MQEnd(); TitlePaint(page,&t); car.speed=0; Out(0,keys,2);
        for(k=STEP;k && t.slide;k=k>2 ? k-2 : 0) t.slide=(CityI16)(t.slide>0 ? t.slide-1-(t.slide>>3) : t.slide+1+(-t.slide>>3));
    }
    StreetLeave(0);
}
/* The map: it comes nearer, tilts, and moves over the town. */
static void Map(int mood, int n, int signs)
{
    World w; int i; WorldStart(&w); CarStart(&car); StreetMood((CityU16)mood);
    for(i=0;i<n+20;i++) {
        if(i==10) WorldPress(&w,WORLD_LEAN,&car);
        if(i==30) WorldPress(&w,WORLD_MORE,&car);
        if(i>20) WorldDrag(&w,(CityI16)(i%3==0),(CityI16)(i%4==0));
        WorldMove(&w,0,0,STEP); if(i<20) continue;
        memset(page,0xEE,25600); MQBegin(0); WorldDraw(&w,pal); MQEnd(); if(signs) WorldPaint(page,&w,&car,0); car.speed=0; Out((unsigned)mood,0,2);
    }
}
/* The pen touches the display: a ring that grows. */
static void Ring(int x, int y, int age)
{
    int i,j; double r=4+age*.9; for(j=-20;j<=20;j++) for(i=-20;i<=20;i++) { double d=sqrt(i*i+j*j); if(d<=r && d>r-1.7 && x+i>=0 && x+i<160 && y+j>=0 && y+j<160) page[(y+j)*160+x+i]=pal[LIGHT]; }
}
/* A drive, a tap on the button with the map, up over the town, a look around, a tap on the arrow, down again and on. */
static void Fly(int mood, int before, int drive, int look, int after)
{
    World m; int i,t; unsigned keys;
    for(i=-before;i<drive+after;i++) {
        if(i==drive) {
            WorldStart(&m); WorldOver(&m,&car);
            for(t=0;t<=FLIGHT;t+=STEP) { memset(page,0xEE,25600); MQBegin(0); FlightDraw(&car,&m,(CityU16)t,pal); MQEnd(); assert(!mqFailed); Out((unsigned)mood,0,2); }
            for(t=0;t<look;t++) {
                if(t>8 && t<look-12) WorldDrag(&m,(CityI16)-(t%2),(CityI16)(t%3==0)); WorldMove(&m,0,0,STEP);
                memset(page,0xEE,25600); MQBegin(0); WorldDraw(&m,pal); MQEnd(); WorldPaint(page,&m,&car,(CityU16)(t>=look-10 ? WORLD_BACK : 0)); if(t>=look-10) Ring(12,148,t-look+10); Out((unsigned)mood,0,2);
            }
            for(t=FLIGHT;t>=0;t-=STEP) { memset(page,0xEE,25600); MQBegin(0); FlightDraw(&car,&m,(CityU16)t,pal); MQEnd(); Out((unsigned)mood,0,2); }
        }
        keys=Steer(); CarMove(&car,(CityU16)keys,STEP); if(car.bumped) bumps++; if(i<0) continue;
        if(!i) turns=0;
        Judge(); if(dry) continue;
        StreetMood((CityU16)mood); StreetCamera(1); memset(page,0xEE,25600); MQBegin(0); StreetDraw(&car,1,pal); MQEnd(); assert(!mqFailed);
        StickerAt(page,MENU_CHART,CITY_WIDTH-13,CITY_HEIGHT-13); if(i>=drive-10 && i<drive) Ring(CITY_WIDTH-13,CITY_HEIGHT-13,i-drive+10); Out((unsigned)mood,keys,car.bumped!=0);
    }
    fprintf(stderr,"bumps %d, turns %d, speed %.0f, least %.0f, garbage trucks %d, others in view %.1f\n",bumps,turns,sum/(drive+after),least,bins,seen/(drive+after));
}
/* On foot over the beach to a car at the kerb, in, and away in it: one long picture without a cut. The way: x, z in units. */
static int Toward(double x, double z)          /* how far to turn to look there, 1024 a turn */
{
    double a=atan2(x-car.x/256.,z-car.z/256.)*512/3.14159265; int d=((int)a-(int)(car.heading>>8))&1023; return d>512 ? d-1024 : d;
}
static void Beach(int mood, int type, int paint, int r, int seed, int n, int start, const char *way_, const char *after)
{
    double x[12],z[12],ax=26*128+73,az; int k=0,at=1,i,in=0,go=0,most=0; const char *s=way_; char *e;
    while(k<12 && *s) { x[k]=26*128+64+strtod(s,&e); z[k]=r*128+strtod(e+1,&e); k++; s=*e ? e+1 : e; }
    az=z[k-1]; route=after; Place(type,paint,26,r,0,seed); for(i=0;i<PARKED;i++) car.parked[i].type=NO_CAR;
    car.foot=1; car.speed=0; car.x=(CityI32)(x[0]*256); car.z=(CityI32)(z[0]*256); car.heading=car.view=(CityI32)start<<8; car.back=FOOT_BACK;
    { Parked *p=&car.parked[0]; p->x=(CityI32)(ax*256); p->z=(CityI32)(az*256); p->heading=0; p->type=(CityU8)type; p->paint=(CityU8)paint; }
    for(i=0;i<n;i++) {
        unsigned keys=0;
        if(!in) {
            int d; if(at<k-1 && hypot(x[at]-car.x/256.,z[at]-car.z/256.)<5) at++;
            d=Toward(x[at],z[at]); keys=KEY_GAS; if(d>12) keys|=KEY_RIGHT; else if(d<-12) keys|=KEY_LEFT;
            if(at==k-1 && CarReach(&car) && hypot(ax-car.x/256.,az-car.z/256.)<16) { keys=KEY_USE; in=i+1; }
        } else if(!go) { if(!car.foot) { go=i; Plan(car.x/256.,car.z/256.,0,26,(int)(car.z/256+64)/128); } }
        else keys=Steer();
        CarMove(&car,(CityU16)keys,STEP); if(car.bumped) most++; Shot((unsigned)mood,keys);
    }
    fprintf(stderr,"bumps %d, turns %d, in at %d, drives from %d, speed %d, garbage trucks %d, others in view %.1f\n",most,turns,in,go,car.speed,bins,seen/n);
}
int main(int argc, char **argv)
{
    int i,n; assert(argc>2); dry=getenv("DRY")!=0; Setup(); titleMenu=Load("menu32");
    if(!strcmp(argv[1],"drive") || !strcmp(argv[1],"same")) {       /* same: every picture twice, by day and after dark */
        int mood=atoi(argv[2]),before=atoi(argv[9]); assert(argc>11); n=atoi(argv[10]); route=argv[8]; if(argc>12) speed=atol(argv[12]); if(argc>13) tight=atof(argv[13]); if(argc>14) easy=atof(argv[14]);
        Place(atoi(argv[3]),atoi(argv[4]),atoi(argv[5]),atoi(argv[6]),atoi(argv[7]),atoi(argv[11]));
        for(i=-before;i<n;i++) {
            unsigned keys=Steer(); CarMove(&car,(CityU16)keys,STEP); if(i<0) { if(car.bumped) bumps+=1000; continue; }
            if(car.bumped) bumps++;
            if(!i) turns=0;
            if(argv[1][0]=='s') { Shot(0,keys); Shot(1,keys); } else Shot((unsigned)mood,keys);
        }
        fprintf(stderr,"bumps %d, turns %d, speed %.0f, least %.0f, garbage trucks %d, others in view %.1f\n",bumps,turns,sum/n,least,bins,seen/n);
    }
    else if(!strcmp(argv[1],"flight")) {
        assert(argc>14); route=argv[8]; speed=atol(argv[14]); Place(atoi(argv[3]),atoi(argv[4]),atoi(argv[5]),atoi(argv[6]),atoi(argv[7]),atoi(argv[13]));
        Fly(atoi(argv[2]),atoi(argv[9]),atoi(argv[10]),atoi(argv[11]),atoi(argv[12]));
    }
    else if(!strcmp(argv[1],"menu")) Menu(atoi(argv[2]),argv[3]);
    else if(!strcmp(argv[1],"logo")) { memset(page,0xEE,25600); Sticker(page,MENU_LOGO,0,0); Out(0,0,0); }
    else if(!strcmp(argv[1],"map")) Map(atoi(argv[2]),atoi(argv[3]),argc>4);
    else if(!strcmp(argv[1],"beach")) Beach(atoi(argv[2]),atoi(argv[3]),atoi(argv[4]),atoi(argv[5]),atoi(argv[6]),atoi(argv[7]),atoi(argv[8]),argv[9],argc>10 ? argv[10] : "SSSSSSSS");
    return 0;
}
