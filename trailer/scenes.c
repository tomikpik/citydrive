/* Scenes for the trailer of CityDrive, drawn by the code of the game itself on the small model of the graphics chip
 * (tests/mq_model.h). The car is driven with the buttons of the Palm: a small autopilot presses them.
 *   scenes drive MOOD TYPE PAINT COLUMN ROW WAY ROUTE BEFORE FRAMES SEED [SPEED]
 *   scenes foot|menu|map|same ...  see main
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
static CityU8 pal[STREET_TONES]; static Car car; static int bumps,dry; static double sum,least=1e9,seen;      /* dry: nothing is drawn, for the choice of a seed */
static void Judge(void)
{
    int i; double a=(car.view>>8)/512.*3.14159265; sum+=car.speed; if(car.speed<least) least=car.speed;
    for(i=0;i<TRAFFIC;i++) if(car.traffic[i].column!=NOWHERE) {
        CityI32 tx,tz; double dx,dz,f,s; TrafficPlace(&car,(CityU16)i,&tx,&tz); dx=(tx-car.x)/256.; dz=(tz-car.z)/256.; f=dx*sin(a)+dz*cos(a); s=dx*cos(a)-dz*sin(a); if(f>0 && f<200 && s<f*.6+15 && s>-f*.6-15) seen++;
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
/* ---- the autopilot ---- on the right-hand lane of a street; at every crossing a letter of the route: S, L or R */
static int column,row,way; static const char *route; static long speed=9000;
static double Side(double x, double z)        /* so far to the right of the lane */
{
    switch(way) { case 0: return x-(column*128+73); case 1: return row*128+55-z; case 2: return column*128+55-x; default: return z-(row*128+73); }
}
static double Left(double x, double z)        /* to the middle of the next crossing */
{
    switch(way) { case 0: return row*128+64-z; case 1: return column*128+64-x; case 2: return z-(row*128+64); default: return x-(column*128+64); }
}
static void Next(void) { if(way==0) row++; else if(way==1) column++; else if(way==2) row--; else column--; }
static unsigned Steer(void)
{
    double x=car.x/256.,z=car.z/256.,left=Left(x,z),aim,e,v=car.speed; unsigned keys=0,i; long limit=speed; int h; char turn=*route ? *route : 'S';
    double radius=v/4096.*100/(125*3.1416/180)*1.15;
    if(turn!='S') { if(left<150) limit=limit>5200 ? 5200 : limit; if(left<(turn=='R' ? radius-9 : radius+9)) { way=(way+(turn=='R' ? 1 : 3))&3; route++; Next(); } }
    else if(left<0) { if(*route) route++; Next(); }
    e=Side(x,z)*7; if(e>90) e=90; if(e<-90) e=-90;
    h=(int)(car.heading>>8)&1023; aim=way*256-e-h; while(aim>512) aim-=1024; while(aim<-512) aim+=1024;
    if(aim-car.steer/14.>7) keys|=KEY_RIGHT; else if(aim-car.steer/14.<-7) keys|=KEY_LEFT;
    for(i=0;i<TRAFFIC;i++) {                  /* somebody ahead */
        CityI32 tx,tz; double dx,dz,a,s; if(car.traffic[i].column==NOWHERE) continue;
        TrafficPlace(&car,(CityU16)i,&tx,&tz); dx=tx/256.-x; dz=tz/256.-z;
        a=way==0 ? dz : way==1 ? dx : way==2 ? -dz : -dx; s=way==0 ? dx : way==1 ? -dz : way==2 ? -dx : dz; if(a>0 && a<75 && s<11 && s>-11) limit=a<38 ? 0 : 3300;
    }
    if(car.speed<limit) keys|=KEY_GAS; else if(car.speed>limit+limit/6+300) keys|=KEY_BRAKE;
    return keys;
}
static void Place(int type, int paint, int c, int r, int w, int seed)
{
    static const int lane[4][2]={{73,0},{0,55},{55,0},{0,73}}; column=c; row=r; way=w; memset(&car,0,sizeof car); CarStart(&car); CarChoose(&car,(CityU16)type); CarStart(&car); if(paint>=0) car.paint=(CityU8)paint;
    car.x=(CityI32)(c*128+(w==1 ? -40 : w==3 ? 168 : lane[w][0]))*256; car.z=(CityI32)(r*128+(w==0 ? -40 : w==2 ? 168 : lane[w][1]))*256; car.heading=car.view=(CityI32)(w*256)<<8; car.speed=(CityI16)(speed*2/3); car.dice=(CityU16)(77+seed*131); car.clock=(CityU16)(seed*977);
}
/* The menu: the car changes every "each" pictures, at last DRIVE is pressed. */
static void Menu(int n, int each)
{
    static Car stage; Title t; int i,k; memset(&t,0,sizeof t); TitlePlace(&stage); StreetLeave(PART_OWN); t.sound=1;
    for(i=0;i<n;i++) {
        unsigned keys=0; if(i && i%each==0 && i+each/2<n) { t.type=(CityU16)((t.type+1)%CAR_TYPES); t.slide=120; }
        if(i>each && i%each<8 && i+each/2<n) { keys=KEY_RIGHT; t.pressed=TITLE_NEXT; } else t.pressed=0;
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
/* Out of the car, to one that stands ahead, and away in it. */
static void Foot(int mood, int type, int paint, int type2, int paint2, int before, int n, double ahead)
{
    int i,out=0,in=0,go=0; Place(type,paint,26,9,0,3); route="SSSSSSSS"; for(i=0;i<PARKED;i++) car.parked[i].type=NO_CAR;
    for(i=-before;i<n;i++) {
        unsigned keys=0;
        if(!out) { keys=Steer(); if(i>=0) keys=KEY_USE; if(car.foot) { double a=(car.heading>>8)/512.*3.14159265; Parked *p=&car.parked[0]; out=i+1; p->x=car.x+(CityI32)(sin(a)*ahead*256); p->z=car.z+(CityI32)(cos(a)*ahead*256); p->heading=0; p->type=(CityU8)type2; p->paint=(CityU8)paint2; } }
        else if(!in) { keys=KEY_GAS; if(CarReach(&car) && i-out>18) { keys=KEY_USE; in=i; } if(i==out && 0) keys=0; }
        else if(!go) { if(!car.foot) { go=1; row=(int)(car.z/256)/128; if(car.z/256.>row*128+64) row++; } }
        else keys=Steer();
        CarMove(&car,(CityU16)keys,STEP); if(i>=0) Shot((unsigned)mood,keys);
    }
    fprintf(stderr,"out at %d, in at %d, speed %d, at %ld,%ld\n",out,in,car.speed,(long)car.x>>8,(long)car.z>>8);
}
int main(int argc, char **argv)
{
    int i,n; assert(argc>2); dry=getenv("DRY")!=0; Setup(); titleMenu=Load("menu32");
    if(!strcmp(argv[1],"drive") || !strcmp(argv[1],"same")) {       /* same: every picture twice, by day and after dark */
        int mood=atoi(argv[2]),before=atoi(argv[9]); assert(argc>11); n=atoi(argv[10]); route=argv[8]; if(argc>12) speed=atol(argv[12]);
        Place(atoi(argv[3]),atoi(argv[4]),atoi(argv[5]),atoi(argv[6]),atoi(argv[7]),atoi(argv[11]));
        for(i=-before;i<n;i++) {
            unsigned keys=Steer(); CarMove(&car,(CityU16)keys,STEP); if(i<0) { if(car.bumped) bumps+=1000; continue; }
            if(car.bumped) bumps++;
            if(argv[1][0]=='s') { Shot(0,keys); Shot(1,keys); } else Shot((unsigned)mood,keys);
        }
        fprintf(stderr,"bumps %d, at %ld,%ld, speed %.0f, least %.0f, others in view %.1f\n",bumps,(long)car.x>>8,(long)car.z>>8,sum/n,least,seen/n);
    }
    else if(!strcmp(argv[1],"menu")) Menu(atoi(argv[2]),atoi(argv[3]));
    else if(!strcmp(argv[1],"logo")) { memset(page,0xEE,25600); Sticker(page,MENU_LOGO,0,0); Out(0,0,0); }
    else if(!strcmp(argv[1],"map")) Map(atoi(argv[2]),atoi(argv[3]),argc>4);
    else if(!strcmp(argv[1],"foot")) Foot(atoi(argv[2]),atoi(argv[3]),atoi(argv[4]),atoi(argv[5]),atoi(argv[6]),atoi(argv[7]),atoi(argv[8]),atof(argv[9]));
    return 0;
}
