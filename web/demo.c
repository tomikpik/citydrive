/* CityDrive in a browser: the code of the game, unchanged, on the small model of the graphics chip (tests/mq_model.h) instead of
 * the MQ1100, and this file instead of main.c: the menu, the street, the map and the flight between them. page.html calls the
 * functions marked OUT. Built by build.py, without a C library. */
#include "street.h"
#include "mq.h"
#include "art.h"
#include "title.h"
#include "world.h"
#include "stickers.h"
#include <assert.h>
#ifdef __wasm__
#define OUT __attribute__((visibility("default"),used))
typedef unsigned long Size;
void *memset(void *p, int c, Size n) { unsigned char *q=p; while(n--) *q++=(unsigned char)c; return p; }
void *memcpy(void *p, const void *s, Size n) { unsigned char *q=p; const unsigned char *r=s; while(n--) *q++=*r++; return p; }
#else
#include <stdio.h>
#include <string.h>
#define OUT
#endif
#ifdef __wasm__
typedef int FILE;
#define putc(c,f) ((void)(c))
#endif
#include "mq_model.h"
#include "../trailer/letters.h"
enum { MENU, STREET, MAP, UP, DOWN };
enum { CLICK=1, BUMP=2, CRASH=4, THUD=8 };
static CityU8 store[1400*1024],pal[STREET_TONES],look[256][3]; static unsigned used;
static const CityU8 *menus[2]; static Car car,stage; static Title title; static World world;
static unsigned state,flight,heard,pressed,held,mood,few,chart,quiet=99; static int penX,penY,drag;
/* ---- what lies in the resources ---- */
OUT CityU8 *Take(unsigned n) { CityU8 *p=store+used; used+=(n+7)&~7U; assert(used<=sizeof(store)); return p; }
OUT void Give(unsigned what, const CityU8 *p)          /* in the order of build.py */
{
    if(what<2) menus[what]=p; else if(what<2+2*CAR_TYPES) streetPhoto[what-2]=p; else if(what<2+2*CAR_TYPES+STREET_FOLK) streetFolk[what-2-2*CAR_TYPES]=p; else if(what==2+2*CAR_TYPES+STREET_FOLK) artCrowns=p; else artGround=p;
}
OUT CityU8 *Page(void) { return page; }
OUT CityU8 *Look(void) { return look[0]; }             /* red, green, blue of every byte of the picture */
OUT unsigned State(void) { return state; }
OUT unsigned Sound(void) { return title.sound; }
OUT unsigned Walking(void) { return state==STREET && car.foot; }
OUT unsigned Speed(void) { return state==STREET && !car.foot ? CarKmh(&car) : 0; }
OUT unsigned Heard(void) { unsigned h=heard; heard=0; return h; }
/* As Colors in main.c, but for a pixel that has not changed for a while: the display of a computer needs no overdrive. */
static void Colors(void)
{
    unsigned i,k; for(i=0;i<256;i++) if(streetMany) StreetEntry((CityU16)i,look[i]); else for(k=0;k<3;k++) look[i][k]=StreetColor((CityU16)(i&15),(CityU16)(i>>4&1),(CityU16)k);
}
/* 32 or 16 colours, and all that is painted once: as Tones and Prepare in main.c. */
static void Tones(void)
{
    CityU16 f; StreetMany((CityU16)!few,pal); titleMenu=menus[!few]; Colors();
    StreetRoad(0xFFFFFFFFUL); StreetSoft(0,0,0); StreetKeep(0xFFFFFFFFUL,0);
    f=ArtTest(vram+131200,131200); ArtPage(vram+131200,0,pal); ArtPage(vram+156800,1,pal); ArtRoad(vram+182400,pal,(CityU16)(f&ART_GRAIN));
    StreetRoad(182400); StreetSoft(f,131200,156800); StreetKeep(208160,vram);
}
static void Enter(unsigned to)
{
    if(to==MENU) { TitlePlace(&stage); StreetLeave(PART_OWN); title.type=car.type; title.slide=0; title.pressed=TITLE_NONE; } else StreetLeave(0);
    if(to==STREET) car.held=1;                         /* the button that started it does not count */
    state=to; pressed=0; drag=0;
}
OUT void Start(void)
{
    StreetInit(); Tones(); StreetMood(STREET_GOLDEN); Colors(); StreetCamera(1); CarStart(&car); CarChoose(&car,CAR_SALOON); CarStart(&car); title.sound=1; Enter(MENU);
}
/* ---- buttons and pen ---- */
static void Choose(unsigned what)                      /* in the menu */
{
    if(what==TITLE_GO) { heard|=CLICK; Enter(STREET); }
    else if(what==TITLE_NEXT || what==TITLE_PREVIOUS) { title.type=(CityU16)((title.type+(what==TITLE_NEXT ? 1 : CAR_TYPES-1))%CAR_TYPES); title.slide=(CityI16)(what==TITLE_NEXT ? 120 : -120); title.pressed=(CityU16)what; quiet=0; CarChoose(&car,title.type); heard|=CLICK; }
    else if(what==TITLE_SOUND) { title.sound=!title.sound; heard|=CLICK; }
    else if(what==TITLE_COLORS) { few=!few; Tones(); heard|=CLICK; }
    else if(what==TITLE_MAP) { heard|=CLICK; chart=0; WorldStart(&world); Enter(MAP); }
    else if(what>=TITLE_LIGHT) { mood=what-TITLE_LIGHT; StreetMood((CityU16)mood); Colors(); title.mood=(CityU16)mood; heard|=CLICK; }
}
static void Press(unsigned what)                       /* over the map */
{
    if(!what) return;
    heard|=CLICK; if(what!=WORLD_BACK) { WorldPress(&world,(CityU16)what,&car); return; }
    if(chart) { flight=0; state=DOWN; } else Enter(MENU);
}
static void Fly(void) { heard|=CLICK; chart=1; WorldStart(&world); WorldOver(&world,&car); StreetLeave(0); flight=0; pressed=0; drag=0; state=UP; }
OUT void Pen(unsigned what, int x, int y)              /* 0: touches, 1: moves, 2: leaves the display */
{
    if(!what) {
        if(state==MENU) Choose(TitleHit((CityI16)x,(CityI16)y));
        else if(state==STREET) { if(x>=CITY_WIDTH-30 && y>=CITY_HEIGHT-30) Fly(); else Enter(MENU); }
        else if(state==MAP) { pressed=WorldHit((CityI16)x,(CityI16)y); drag=!pressed; Press(pressed); }
    } else if(what==1) { if(state==MAP && drag) WorldDrag(&world,(CityI16)(x-penX),(CityI16)(y-penY)); }
    else { pressed=0; drag=0; title.pressed=TITLE_NONE; }
    penX=x; penY=y;
}
enum { ASK_MENU, ASK_MAP, ASK_SOUND, ASK_LESS, ASK_MORE, ASK_LEAN };
OUT void Ask(unsigned what)                            /* the keys and buttons beside the display */
{
    if(what==ASK_SOUND) { title.sound=!title.sound; return; }
    if(state==UP || state==DOWN) return;
    if(what==ASK_MENU) { if(state==MAP) Press(WORLD_BACK); else if(state==STREET) Enter(MENU); }
    else if(what==ASK_MAP) { if(state==MAP) Press(WORLD_BACK); else if(state==STREET) Fly(); else Choose(TITLE_MAP); }
    else if(state==MAP) Press(what==ASK_LESS ? WORLD_LESS : what==ASK_MORE ? WORLD_MORE : WORLD_LEAN);
}
/* ---- a picture ---- */
static void Sign(const char *s)                        /* in the upper right corner */
{
    int n=0,x,y,k; while(s[n]) n++;
    n=n*6+5; for(y=0;y<11;y++) for(x=0;x<n;x++) page[y*160+160-n+x]=pal[STREET_DARK];
    for(k=0;s[k];k++) for(x=0;x<5;x++) for(y=0;y<7;y++) if(font[s[k]-' '][x]>>y&1) page[(y+2)*160+160-n+3+k*6+x]=pal[STREET_LIGHT];
}
static void Bump(unsigned ticks)                       /* a sound for each contact, not all the time against a wall */
{
    if(quiet<9999) quiet+=ticks;
    if(!car.bumped) return;
    if(quiet>=25) heard|=car.bumped==BUMP_HARD ? CRASH : car.bumped==BUMP_SOMEBODY ? THUD : BUMP;
    quiet=0;
}
/* keys: KEY_... of car.h; lean: the scroll button, 1 up, -1 down; touch: no keyboard. */
OUT void Frame(unsigned ticks, unsigned keys, int lean, unsigned touch)
{
    unsigned now=keys&~held,n; held=keys; if(ticks>25) ticks=25;
    if(state==MENU) {
        if(now&(KEY_GAS|KEY_USE)) Choose(TITLE_GO); else if(now&KEY_LEFT) Choose(TITLE_PREVIOUS); else if(now&KEY_RIGHT) Choose(TITLE_NEXT); else if(now&KEY_BRAKE) Choose(TITLE_LIGHT+(mood+1)%STREET_MOODS);
    }
    if(state==UP || state==DOWN) { flight+=ticks; if(flight>=FLIGHT) { if(state==UP) { state=MAP; } else Enter(STREET); } }
    MQBegin(0);
    if(state==MENU) { CarMove(&stage,0,(CityU16)ticks); StreetDraw(&stage,1,pal); }
    else if(state==STREET) { CarMove(&car,(CityU16)keys,(CityU16)ticks); Bump(ticks); StreetDraw(&car,1,pal); }
    else if(state==MAP) { WorldMove(&world,(CityU16)(keys&(KEY_LEFT|KEY_RIGHT|KEY_GAS|KEY_BRAKE)),(CityI16)lean,(CityU16)ticks); WorldDraw(&world,pal); }
    else FlightDraw(&car,&world,(CityU16)(state==UP ? flight : FLIGHT-flight),pal);
    MQEnd(); assert(!mqFailed);
    if(state==MENU) {
        TitlePaint(page,&title); for(n=ticks;n && title.slide;n=n>2 ? n-2 : 0) title.slide=(CityI16)(title.slide>0 ? title.slide-1-(title.slide>>3) : title.slide+1+(-title.slide>>3));
        if(!title.slide && !(keys&(KEY_LEFT|KEY_RIGHT))) title.pressed=TITLE_NONE;
    } else if(state==STREET) {
        char s[12]; unsigned v=CarKmh(&car); int k=0;
        if(!car.foot) { if(v>99) s[k++]=(char)('0'+v/100); if(v>9) s[k++]=(char)('0'+v/10%10); s[k++]=(char)('0'+v%10); s[k]=' '; s[k+1]='K'; s[k+2]='M'; s[k+3]='/'; s[k+4]='H'; s[k+5]=0; Sign(s); }
        else Sign(!CarReach(&car) ? "ON FOOT" : touch ? "UP: GET IN" : "ENTER: GET IN");
        StickerAt(page,MENU_CHART,CITY_WIDTH-13,CITY_HEIGHT-13);
    } else if(state==MAP) WorldPaint(page,&world,&car,(CityU16)pressed);
}
/* The name of the game alone, for the page; everything else is 0xEE. */
OUT void Logo(void) { memset(page,0xEE,25600); titleMenu=menus[1]; Sticker(page,MENU_LOGO,0,0); titleMenu=menus[!few]; }
