#include "watch.h"
#define NONE 0xFFFFFFFFUL
CityU32 watchLeast;               /* only slower pictures are of interest */
static CityU32 slowRaw[WATCH_SLOW]; static CityU16 every;
void WatchStart(Watch *w, CityU16 period)
{
    CityU16 i; CityU8 *p=(CityU8 *)w; CityU16 n=(CityU16)sizeof(Watch);
    while(n--) *p++=0;
    w->what[0]='C'; w->what[1]='D'; w->what[2]='W'; w->what[3]='1';
    w->shot=(CityU16)sizeof(Shot); w->car=(CityU16)sizeof(Car); w->phases=PHASES; w->samples=WATCH_SAMPLES; w->slow=WATCH_SLOW; w->every=WATCH_EVERY; w->period=period;
    for(i=0;i<WATCH_SAMPLES;i++) w->sample[i].number=NONE;
    for(i=0;i<WATCH_SLOW;i++) { w->slowest[i].number=NONE; slowRaw[i]=0; }
    watchLeast=0; every=1;
}
Shot *WatchSlow(Watch *w, const Car *car, CityU32 number, CityU32 scene)
{
    CityU16 i,at=0; Shot *s;
    if(scene<=watchLeast) return 0;
    for(i=0;i<WATCH_SLOW;i++) {               /* one of the same place already? the slower one stays */
        if(w->slowest[i].number!=NONE && number-w->slowest[i].number<90) { at=i; if(scene<=slowRaw[i]) return 0; break; }
        if(slowRaw[i]<slowRaw[at]) at=i;
    }
    s=&w->slowest[at]; s->car=*car; s->number=number; s->scene=scene; s->stops=0; for(i=0;i<PHASES;i++) s->phase[i]=0;
    slowRaw[at]=scene;
    watchLeast=NONE; for(i=0;i<WATCH_SLOW;i++) if(slowRaw[i]<watchLeast) watchLeast=slowRaw[i];
    return s;
}
/* A picture with the stopwatch. When all places are taken, every second one makes room. */
Shot *WatchSample(Watch *w, const Car *car, CityU32 number, CityU32 scene, const CityU16 *phase)
{
    CityU16 i,n=(CityU16)w->probed++; Shot *s=0;
    for(i=0;i<PHASES;i++) { w->all[i]+=phase[i]; if(phase[i]>w->worst[i]) w->worst[i]=phase[i]; }
    if(n&(every-1)) return 0;
    for(i=0;i<WATCH_SAMPLES && !s;i++) if(w->sample[i].number==NONE) s=&w->sample[i];
    if(!s) {
        every=(CityU16)(every*2); if(n&(every-1)) return 0;
        for(i=0;i<WATCH_SAMPLES;i++) if((w->sample[i].number/WATCH_EVERY)&(every-1)) { s=&w->sample[i]; w->sample[i].number=NONE; }
    }
    if(!s) return 0;
    s->car=*car; s->number=number; s->scene=scene; for(i=0;i<PHASES;i++) s->phase[i]=phase[i];
    return s;
}
