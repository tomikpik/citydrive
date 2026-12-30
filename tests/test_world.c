/* The map of CityDrive (world.c) on the small GPU model: a finger that presses, drags and tilts at random. "views": 64
 * states, what was done, the state after it and the picture, for tests/emu_world.py. */
#include "street.h"
#include "mq.h"
#include "art.h"
#include "world.h"
#include "title.h"
#include "stickers.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mq_model.h"
static unsigned long seed=7;
static unsigned Random(unsigned n) { seed=(seed*1103515245UL+12345UL)&0x7FFFFFFFUL; return (unsigned)((seed>>8)%n); }
#include "car_bytes.h"
static void Seen(const World *w)
{
    Put((unsigned long)w->x,4); Put((unsigned long)w->z,4); Put((unsigned long)w->toX,4); Put((unsigned long)w->toZ,4);
    Put((unsigned)w->scale&65535U,2); Put((unsigned)w->tilt&65535U,2); Put(w->zoom,1); Put(w->steep,1); Put(w->clock,2);
}
int main(int argc, char **argv)
{
    static CityU8 menu[65536]; static Car car; World w; CityU8 pal[STREET_TONES]; unsigned i,k,what=0,most=0,flown=0; int dx=0,dy=0,lean=0; CityU16 keys=0,f; FILE *g=fopen("res/menu.bin","rb");
    (void)argv; assert(g); assert(fread(menu,1,sizeof(menu),g)>30000); fclose(g); titleMenu=menu;
    StreetMany((CityU16)!getenv("CITY_FEW"),pal);
    StreetInit(); Photos(); f=ArtTest(vram+131200UL,131200UL); ArtPage(vram+131200UL,0,pal); ArtPage(vram+156800UL,1,pal); ArtRoad(vram+182400UL,pal,(CityU16)(f&ART_GRAIN));
    StreetRoad(182400UL); StreetSoft(f,131200UL,156800UL); StreetKeep(208160UL,vram); CarStart(&car); WorldStart(&w);
    assert(WorldHit(10,150)==WORLD_BACK && WorldHit(100,150)==WORLD_LESS && WorldHit(125,150)==WORLD_MORE && WorldHit(150,150)==WORLD_LEAN && WorldHit(80,80)==WORLD_NONE && WorldHit(60,150)==WORLD_NONE);
    for(i=0;i<(argc>1 ? 1600U : 6000U);i++) {
        CityU16 ticks=(CityU16)(1+Random(25)); int shown=argc>1 && i%25==24;
        if(shown) Seen(&w);
        if(i%7==0) what=Random(3) ? 0 : 1+Random(4); else what=0;
        if(i%11==0) { keys=(CityU16)(Random(2) ? 0 : 1U<<Random(4)); lean=Random(3) ? 0 : (int)Random(3)-1; }
        if(i%5==0) { dx=Random(2) ? 0 : (int)Random(41)-20; dy=Random(2) ? 0 : (int)Random(41)-20; }
        if(shown) { Put(what,2); Put((unsigned)dx&65535U,2); Put((unsigned)dy&65535U,2); Put(keys,2); Put((unsigned)lean&65535U,2); Put(ticks,2); }
        WorldPress(&w,(CityU16)what,&car); WorldDrag(&w,(CityI16)dx,(CityI16)dy); WorldMove(&w,keys,(CityI16)lean,ticks);
        assert(w.tilt>=0 && w.tilt<=WORLD_TILT && w.scale>=1330 && w.scale<=11000 && w.zoom<WORLD_ZOOMS);
        assert(w.toX>=3*BLOCK*256L && w.toX<=28*BLOCK*256L && w.toZ>=3*BLOCK*256L && w.toZ<=28*BLOCK*256L);
        assert(w.x>=0 && w.x<32*BLOCK*256L && w.z>=0 && w.z<32*BLOCK*256L);
        if(i%5 && !shown) continue;
        memset(page,0xEE,25600); rects=0; MQBegin(0); WorldDraw(&w,pal); MQEnd(); assert(!mqFailed); for(k=0;k<25600;k++) assert(page[k]==(streetMany ? pal[page[k]&63] : TONE(page[k]&15))); if(rects>most) most=(unsigned)rects;
        if(shown) { Seen(&w); fwrite(page,1,25600,stdout); }
        else { static CityU8 before[25600+320]; memset(before,0xEE,sizeof(before)); memcpy(before+160,page,25600); WorldPaint(before+160,&w,&car,(CityU16)what); for(k=0;k<160;k++) assert(before[k]==0xEE && before[25760+k]==0xEE); }
    }
    /* Flights from anywhere to any view of the map: every pixel is drawn, the end is the map itself. */
    for(i=0;i<(argc>1 ? 24U : 1500U);i++) {
        static CityU8 end[25600]; CityI32 view; CityI16 back; World m; CityU16 t=(CityU16)(i%6==5 ? FLIGHT : Random(FLIGHT)); unsigned c=3+Random(26),r=3+Random(26);
        CarStart(&car); CarChoose(&car,(CityU16)Random(CAR_TYPES)); car.foot=(CityU8)(Random(4)==0); if(car.foot) car.back=FOOT_BACK;
        car.x=(CityI32)(c*128+(Random(2) ? 73 : Random(128)))*256; car.z=(CityI32)(r*128+Random(128))*256; car.heading=(CityI32)Random(1024)<<8; car.view=(car.heading+((CityI32)Random(80)<<8))&0x3FFFFL;
        WorldOver(&m,&car); if(Random(2)) { WorldPress(&m,(CityU16)(1+Random(4)),&car); WorldDrag(&m,(CityI16)(Random(200)-100),(CityI16)(Random(200)-100)); for(k=0;k<Random(60);k++) WorldMove(&m,0,0,5); }
        if(argc>1) { State(&car); Seen(&m); Put(t,2); }
        view=car.view; back=car.back; memset(page,0xEE,25600); rects=0; MQBegin(0); FlightDraw(&car,&m,t,pal); MQEnd(); assert(!mqFailed && car.view==view && car.back==back); if(rects>flown) flown=(unsigned)rects;
        for(k=0;k<25600;k++) assert(page[k]!=0xEE);
        if(argc>1) { fwrite(page,1,25600,stdout); continue; }
        if(t==FLIGHT) { memcpy(end,page,25600); memset(page,0xEE,25600); MQBegin(0); WorldDraw(&m,pal); MQEnd(); assert(!memcmp(end,page,25600)); }
    }
    if(argc>1) return 0;
    /* Nothing touched: it comes to rest where it was sent. */
    WorldStart(&w); WorldPress(&w,WORLD_MORE,&car); WorldPress(&w,WORLD_LEAN,&car); for(i=0;i<300;i++) WorldMove(&w,0,0,3);
    { CityI16 x,y; assert(w.x==car.x && w.z==car.z && w.tilt==WORLD_TILT && w.scale==2350); assert(WorldPoint(&w,(CityI16)(car.x>>8),(CityI16)(car.z>>8),0,&x,&y) && x==80 && y==80); }
    /* The pen holds on to the place it touched. */
    { CityI16 x,y,x1,y1; assert(WorldPoint(&w,2900,1500,0,&x,&y)); WorldPress(&w,WORLD_LEAN,&car); for(i=0;i<300;i++) WorldMove(&w,0,0,3); assert(WorldPoint(&w,2900,1500,0,&x,&y)); WorldDrag(&w,-20,12); assert(WorldPoint(&w,2900,1500,0,&x1,&y1)); assert(abs(x1-x+20)<2 && abs(y1-y-12)<2); }
    printf("CityDrive flights: 1500 pictures, at most %u rectangles\n",flown);
    printf("CityDrive map: 6000 steps, at most %u rectangles a picture\n",most);
    return 0;
}
