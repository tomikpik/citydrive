/* The real main.c of CityDrive on a pretended Palm: menu, drive, options, what Palm OS wants in between.
 * "test_drive_main FILE" also writes the pictures of the display at the marked moments. */
#include <PalmOS.h>
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "street.h"
#include "mq.h"
#include "mq_model.h"
#undef MQ_VRAM
#define MQ_VRAM ((uintptr_t)vram)
static UInt16 Register(UInt32 address);
#define REGISTER(address) Register(address)
#include "../src/main.c"

/* ---- what happens: at picture "at" ---- */
enum { TAP, KEYS, EVENT, CONTROL, CHECK };
typedef struct { unsigned at; int what; int a,b; void (*look)(void); } Step;
static const Step *step; static unsigned shown,flips; static UInt32 ticks,held,maskNow=keyBitsAll; static int opens,closes,handled,drawn,closedForms; static FILE *shots;
static UInt8 saved[64]; static UInt16 savedSize; static Int16 savedVersion=-1; static Boolean stop; static Int16 controls[9]; static char texts[40][80]; static int textCount; static FormEventHandlerType *handler; static FormType theForm; static int logs;
static UInt16 Register(UInt32 address) { return address==PLLCR ? 0x2400 : (UInt16)(ticks*7); }

UInt32 TimGetTicks(void) { return ticks; }
UInt16 SysTicksPerSecond(void) { return 100; }
/* An event for this moment; in the game time passes with the pictures, outside with the questions. */
void EvtGetEvent(EventType *e, Int32 wait)
{
    memset(e,0,sizeof *e); if(wait) { shown++; ticks+=wait>0 ? (UInt32)wait : 5; assert(!opens || opens==closes); assert(maskNow==keyBitsAll); }
    if(stop) { e->eType=appStopEvent; stop=false; return; }
    while(step->at<=shown) {
        const Step *s=step++;
        switch(s->what) {
        case TAP: e->eType=penDownEvent; e->screenX=(Coord)s->a; e->screenY=(Coord)s->b; return;
        case KEYS: held=(UInt32)s->a; break;
        case EVENT: e->eType=s->a; e->data.keyDown.chr=(UInt16)s->b; return;
        case CONTROL: if(s->b>=0) controls[s->a-1000]=(Int16)s->b; else { e->eType=ctlSelectEvent; e->data.ctlSelect.controlID=(UInt16)s->a; return; } break;
        default: s->look(); if(shots) fwrite(vram,1,25600,shots);
        }
        if(step->at>s->at+1000000U) break;
    }
    if(wait<0) assert(step->at<shown+100000U);
}
void EvtResetAutoOffTimer(void) {} void EvtFlushKeyQueue(void) {} void EvtFlushPenQueue(void) {}
UInt32 KeyCurrentState(void) { return held; }
UInt32 KeySetMask(UInt32 m) { UInt32 o=maskNow; maskNow=m; return o; }
Boolean SysHandleEvent(EventType *e) { if(e->eType==keyDownEvent) { handled++; if(e->data.keyDown.chr==0x20E) stop=true; return true; } return false; }
Boolean MenuHandleEvent(void *m, EventType *e, UInt16 *err) { (void)m; (void)e; *err=0; return false; }
static int locks;
MemHandle DmGetResource(UInt32 type, DmResID id)
{
    static const char *const folk[]={"folk0","folk1","folk2","folk3","folk4","folk5","player","shade","lying","crowns","ground"}; char name[80]; FILE *f; UInt8 *p=malloc(65536);
    if(type=='town') sprintf(name,"res/town.bin"); else if(type=='menu') sprintf(name,"res/menu%s.bin",id==1000 ? "" : "32"); else if(type=='song') sprintf(name,"res/%s.bin",id==1000 ? "song" : id==1001 ? "order" : "effects"); else if(type=='wave') sprintf(name,"res/wave%d.bin",id-1000);
    else if(type=='cars') sprintf(name,"res/cars%d.bin",id-1000); else sprintf(name,"res/%s.bin",folk[id-1000]);
    f=fopen(name,"rb"); assert(f); assert(fread(p,1,65536,f)>0); fclose(f); return p;
}
void DmReleaseResource(MemHandle h) { free(h); } void *MemHandleLock(MemHandle h) { locks++; return h; } void MemHandleUnlock(MemHandle h) { (void)h; locks--; }
void *MemPtrNew(UInt32 n) { return malloc(n); } void MemPtrFree(void *p) { free(p); }
Int16 PrefGetAppPreferences(UInt32 c, UInt16 id, void *to, UInt16 *size, Boolean s) { assert(c=='M1Cv' && id==1 && s); if(savedVersion<0) return -1; memcpy(to,saved,*size<savedSize ? *size : savedSize); *size=savedSize; return savedVersion; }
void PrefSetAppPreferences(UInt32 c, UInt16 id, Int16 v, const void *from, UInt16 size, Boolean s) { assert(c=='M1Cv' && id==1 && s && size<=sizeof saved); memcpy(saved,from,size); savedSize=size; savedVersion=v; }
UInt32 PrefGetPreference(int which) { (void)which; return 64; }
BitmapType *BmpCreate(Coord w, Coord h, UInt8 depth, void *colors, UInt16 *err) { BitmapType *b=malloc(sizeof *b); (void)depth; (void)colors; b->w=w; b->bits=calloc((size_t)w,(size_t)h); *err=0; return b; }
void BmpDelete(BitmapType *b) { free(b->bits); free(b); } void BmpGetDimensions(BitmapType *b, Coord *w, Coord *h, UInt16 *row) { *w=(Coord)b->w; *h=SIGN_H; *row=(UInt16)b->w; } void *BmpGetBits(BitmapType *b) { return b->bits; }
WinHandle WinCreateBitmapWindow(BitmapType *b, UInt16 *err) { *err=0; return b; } void WinDeleteWindow(WinHandle w, Boolean s) { (void)w; (void)s; }
static BitmapType display; static WinHandle target=&display;
WinHandle WinSetDrawWindow(WinHandle w) { WinHandle o=target; target=w; return o; } WinHandle WinGetDisplayWindow(void) { return &display; }
void RctSetRectangle(RectangleType *r, Coord x, Coord y, Coord w, Coord h) { r->x=x; r->y=y; r->w=w; r->h=h; } void WinEraseRectangle(RectangleType *r, UInt16 c) { (void)c; memset(target->bits,0,(size_t)(r->w*r->h)); }
static char sign[2][40];
void WinDrawChars(const Char *s, Int16 n, Coord x, Coord y)
{
    (void)x; (void)y; if(target==&display) { assert(textCount<40 && n<80); memcpy(texts[textCount],s,(size_t)n); texts[textCount++][n]=0; } else { char *to=sign[target->w==KMH_W]; memcpy(to,s,(size_t)n); to[n]=0; }
}
UInt8 WinRGBToIndex(const RGBColorType *c) { (void)c; return 0; } UInt16 FntCharsWidth(const Char *s, Int16 n) { (void)s; return (UInt16)(n*5); } UInt8 FntSetFont(UInt8 f) { return f; }
static int tones; static SndCommandType heard; UInt16 SndDoCmd(void *c, SndCommandType *s, Boolean w) { (void)c; (void)w; heard=*s; assert(s->cmd==sndCmdQuiet || (s->param1>20 && s->param1<4000 && s->param3<=64)); tones++; return 0; }
Char *StrCopy(Char *to, const Char *from) { return strcpy(to,from); } UInt16 StrLen(const Char *s) { return (UInt16)strlen(s); }
/* Numbers without l are 16 bits on the Palm. */
Int16 StrPrintF(Char *to, const Char *f, ...)
{
    va_list v; Char *o=to; va_start(v,f);
    for(;*f;f++) if(*f!='%') *o++=*f; else if(f[1]=='%') { *o++='%'; f++; } else {
        int l=*++f=='l'; if(l) f++;
        if(*f=='s') o+=sprintf(o,"%s",va_arg(v,char *)); else { unsigned u=va_arg(v,unsigned); if(!l) u&=0xFFFF; o+=sprintf(o,*f=='d' ? "%d" : *f=='x' ? "%x" : "%u",*f=='d' && !l ? (int)(int16_t)u : (int)u); }
    }
    *o=0; va_end(v); return (Int16)(o-to);
}
FormType *FrmInitForm(UInt16 id) { theForm.id=id; return &theForm; } void FrmSetActiveForm(FormType *f) { assert(f==&theForm); } FormType *FrmGetActiveForm(void) { return &theForm; }
void FrmSetEventHandler(FormType *f, FormEventHandlerType *h) { (void)f; handler=h; } void FrmDrawForm(FormType *f) { (void)f; drawn++; textCount=0; assert(opens==closes); }
UInt16 FrmGetObjectIndex(FormType *f, UInt16 id) { (void)f; return (UInt16)(id-1000); } Int16 FrmGetControlValue(FormType *f, UInt16 i) { (void)f; return controls[i]; } void FrmSetControlValue(FormType *f, UInt16 i, Int16 v) { (void)f; controls[i]=v; }
Boolean FrmDispatchEvent(EventType *e) { return handler(e); } void FrmCloseAllForms(void) { closedForms++; }
/* ---- the display: one page is enough ---- */
UInt16 gfxWhy; UInt32 gfxScreen,gfxShown; Boolean gfxPalette=true; static int broken_; static UInt8 color[256][3];
Boolean GfxOpen(void) { gfxWhy=7; if(broken_) return false; assert(opens==closes); opens++; return true; } void GfxClose(void) { assert(opens==closes+1); closes++; } void GfxShowOS(void) {}
void GfxColor(UInt16 i, UInt8 r, UInt8 g, UInt8 b) { color[i][0]=r; color[i][1]=g; color[i][2]=b; } Boolean GfxCanJoin(void) { return true; } void GfxHistory(UInt16 s) { (void)s; } static int blacks; void GfxBlack(void) { blacks++; }
UInt32 GfxDraw(void) { assert(opens==closes+1); return 0; } void GfxJoin(void) {} UInt8 *GfxNext(void) { return vram; } UInt16 GfxSteps(void) { return 3; }
UInt32 GfxSpare(UInt16 n) { return n==0 ? 131200 : n==1 ? 156800 : 182400; } UInt32 GfxRest(void) { return 208000; } void GfxFlip(void) { shown++; flips++; ticks+=3; }
void CopyLongs(void *to, const void *from, UInt16 n) { memcpy(to,from,n*4U); }
UInt16 timerPeriod=55269; void TimerInit(void) {} UInt32 TimerNow(void) { return ticks*55269U; } UInt32 TimerMicro(UInt32 n) { return n/55269*10000; }
static char first[80]; void LogBegin(const Char *s) { logs++; strcpy(first,s); } void LogLine(const Char *s) { assert(strlen(s)<sizeof line); if(shots) fprintf(stderr,"log %s\n",s); } void LogData(const void *p, UInt32 n) { (void)p; assert(n==sizeof(Watch)); }

/* ---- the synthesizer ---- */
Boolean soundOn; UInt16 soundRate,soundLow,soundStops,soundOS[5],soundPort[4]; static int silentUnit,starts,ended,bangs; static const UInt32 *list;
Boolean SoundStart(const UInt32 *l, UInt16 n) { assert(!soundOn && n==WAVE_BYTES); if(silentUnit) return false; list=l; soundOn=true; starts++; return true; }
void SoundStop(void) { if(soundOn) ended++; soundOn=false; } void SoundCheck(void) { assert(soundOn); }
void SoundBang(const UInt8 *from, UInt16 n) { assert(soundOn && from>=effects && n); bangs++; }

/* ---- the story ---- */
static CityI32 atZ,atX; static int wasDrawn,wasHandled;
static unsigned Differ(const UInt8 *a, const UInt8 *b, unsigned from, unsigned to) { unsigned i,n=0; for(i=from*160;i<to*160;i++) n+=a[i]!=b[i]; return n; }
static UInt8 keep[25600];
static void Fresh(void) { unsigned i; assert(opens==1 && closes==0 && drawn==0 && set.type==CAR_SALOON && set.mood==STREET_GOLDEN && set.sound && set.fps && !set.few && streetMany && soundOn && starts==1 && !tones); for(i=0;i<ORDER;i++) assert(list[i]==(UInt32)wave[order[i]]); assert(!list[ORDER] && list[ORDER+1]==(UInt32)list); memcpy(keep,vram,25600); }
static void Second(void) { assert(car.type==CAR_SPORTS && set.type==CAR_SALOON); assert(Differ(vram,keep,75,122)>1000); }
static void Few(void) { assert(set.few && !streetMany && blacks==1 && mqNew==0x1F && palette[5]==TONE(5) && titleMenu==menus[0]); }
static void Many(void) { assert(!set.few && streetMany && blacks==2 && mqNew==0x3F && titleMenu==menus[1]); }
static void Last(void) { assert(car.type==CAR_GARBAGE); }
static void Night(void) { assert(set.mood==STREET_NIGHT && color[palette[0]][2]<100 && !set.sound && !soundOn && ended==1 && bangs==4); atZ=car.z; atX=car.x; }
static void Moving(void) { assert(CarKmh(&car)>30 && (labs((long)(car.z-atZ))>2560 || labs((long)(car.x-atX))>2560)); assert(strstr(sign[1],"km/h") && strstr(sign[0],"fps")); assert(logs==0); atZ=car.z; atX=car.x; }
static void Paused(void) { assert(logs==1 && car.z!=atZ); atZ=car.z; }
static void Again(void) { assert(car.z!=atZ && !car.foot); wasHandled=handled; }
static void Back(void) { assert(handled==wasHandled+1 && opens==2 && closes==1 && drawn==0); }
static void OnForm(void) { assert(opens==2 && closes==2 && drawn==1 && controls[4]==1 && controls[7]==1 && controls[8]==1 && textCount>=6); assert(savedVersion==2 && ((Settings *)saved)->type==CAR_GARBAGE && ((Settings *)saved)->mood==STREET_NIGHT); }
static void Started(void) { assert(drawn==2 && strstr(texts[textCount-1],"back at the start")); }
static void Quiet_(void) { assert(!set.fps && set.log==1 && opens==3); strcpy(sign[0],"-"); }
static void Foot(void) { assert(car.foot); assert(strstr(sign[1],"on foot") || strstr(sign[1],"get in")); }
static unsigned Of(unsigned c) { unsigned i,n=0; for(i=0;i<25600;i++) n+=vram[i]==palette[c]; return n; }
static unsigned flat;
static void Charted(void) { assert(opens==3 && Of(GLASS)>2500 && Of(ROAD)>1500 && logs==2); flat=Of(GLASS2); memcpy(keep,vram,25600); }
static void Tilted(void) { assert(opens==3 && Differ(vram,keep,0,160)>5000); memcpy(keep,vram,25600); (void)flat; }
static void InMenu(void) { assert(opens==3 && Of(GLASS)<2500 && Differ(vram,keep,0,160)>10000); }
static int walker;
static void Aloft(void) { assert(opens==3 && logs==2 && car.foot && Of(ROAD)>1500 && Differ(vram,keep,0,160)>5000); atZ=car.z; atX=car.x; walker=car.clock; memcpy(keep,vram,25600); }
static void Landed(void) { assert(opens==3 && logs==2 && car.foot && car.z==atZ && car.x==atX && car.clock!=walker && Differ(vram,keep,0,160)>10000 && (strstr(sign[1],"foot") || strstr(sign[1],"get in"))); }
static const Step story[]={
    {30,CHECK,0,0,Fresh},{31,TAP,150,100,0},{32,EVENT,penUpEvent,0,0},{75,CHECK,0,0,Second},{76,KEYS,keyBitHard3,0,0},{80,KEYS,0,0,0},{84,KEYS,keyBitHard3,0,0},{120,KEYS,0,0,0},{121,CHECK,0,0,Last},
    {122,TAP,30,148,0},{126,TAP,145,148,0},{130,TAP,56,148,0},{136,CHECK,0,0,Few},{138,TAP,56,148,0},{144,CHECK,0,0,Many},{150,CHECK,0,0,Night},{151,KEYS,keyBitHard1,0,0},{400,CHECK,0,0,Moving},{401,KEYS,0,0,0},{404,TAP,80,80,0},{450,CHECK,0,0,Paused},
    {451,TAP,100,148,0},{452,KEYS,keyBitHard2,0,0},{560,CHECK,0,0,Again},{561,KEYS,0,0,0},{564,EVENT,keyDownEvent,vchrFind,0},{600,CHECK,0,0,Back},{604,TAP,155,4,0},
    {610,CHECK,0,0,OnForm},{611,CONTROL,1002,-1,0},{615,CHECK,0,0,Started},{616,CONTROL,1004,0,0},{617,CONTROL,1001,-1,0},{640,CHECK,0,0,Quiet_},{641,TAP,145,125,0},{642,EVENT,penUpEvent,0,0},{660,CHECK,0,0,Charted},{661,TAP,150,148,0},
    {663,EVENT,penUpEvent,0,0},{700,CHECK,0,0,Tilted},{701,TAP,125,148,0},{703,EVENT,penUpEvent,0,0},{704,TAP,70,60,0},{706,EVENT,penMoveEvent,0,0},{708,EVENT,penUpEvent,0,0},{730,CHECK,0,0,Tilted},{731,KEYS,keyBitHard4,0,0},{738,KEYS,keyBitPageDown,0,0},
    {790,KEYS,0,0,0},{792,CHECK,0,0,Charted},{793,TAP,12,148,0},{800,CHECK,0,0,InMenu},{801,KEYS,keyBitPageUp,0,0},{820,KEYS,0,0,0},
    {824,KEYS,keyBitPageUp,0,0},{828,KEYS,0,0,0},{920,CHECK,0,0,Foot},{924,TAP,150,150,0},{930,EVENT,penUpEvent,0,0},{1020,CHECK,0,0,Aloft},{1021,TAP,12,148,0},{1024,EVENT,penUpEvent,0,0},{1120,CHECK,0,0,Landed},{1124,EVENT,keyDownEvent,0x20E,0},{0xFFFFFFFFU,CHECK,0,0,0} };
static int wantMood;
static void Kept(void) { assert(car.type==CAR_GARBAGE && set.mood==STREET_NIGHT && !set.fps); }
static const Step second[]={ {20,CHECK,0,0,Kept},{24,EVENT,appStopEvent,0,0},{0xFFFFFFFFU,CHECK,0,0,0} };
static void Refused(void) { assert(drawn==wasDrawn+1 && strstr(texts[textCount-1],"No GPU access")); }
/* Settings of version 1 (2.4): 0 golden, 1 noon, 2 night. */
static void Older(void) { assert(set.mood==wantMood && set.type==CAR_GARBAGE && !set.few); }
static const Step older[]={ {40,CHECK,0,0,Older},{41,EVENT,appStopEvent,0,0},{0xFFFFFFFFU,CHECK,0,0,0} };
static const Step third[]={ {8,CHECK,0,0,Refused},{9,CONTROL,1001,-1,0},{12,EVENT,appStopEvent,0,0},{0xFFFFFFFFU,CHECK,0,0,0} };
/* The whole song and its beginning again: every tone at its time, also when nobody asked for a while. */
static void Melody(void)
{
    UInt8 *s=DmGetResource('song',1000); const UInt8 *e=s; UInt32 begin=ticks,next=ticks; unsigned i,n=0,over=0; int before;
    soundOn=false; song=s; at=0; due=ticks; toneAt=(UInt16)ticks; volume=48; set.sound=1; tone=0;
    while(over<2) {
        before=tones; Beat(); assert(tones==before+(ticks==next)); 
        if(ticks==next) { i=(unsigned)e[0]<<8|e[1]; assert(heard.cmd==sndCmdFrqOn && heard.param1==(Int32)(i>>1) && heard.param2==e[2]*10+40 && heard.param3==(e[3]*48)>>6); next+=e[2]; e+=4; n++; if(!e[2]) { e=s; over++; } }
        ticks++;
    }
    assert(ticks-begin>2*6000 && n>2000);
    toneAt=(UInt16)(ticks+5); before=tones; for(i=0;i<5;i++) { Beat(); assert(tones==before); ticks++; }      /* a bump goes on */
    ticks+=3000; before=tones; Beat(); assert(tones==before+1); Beat(); assert(tones==before+1);                /* after a pause: one tone, no hurry */
    set.sound=0; ticks+=20; Beat(); assert(tones==before+1); song=NULL; DmReleaseResource(s);
    printf("CityDrive music: %u tones at the right time\n",n);
}
/* One sound when the car touches something, another one only after it was free for a quarter of a second. */
static void Touch(void)
{
    int i,n; static UInt8 fx[8000]; effects=fx; soundOn=true; volume=64; n=bangs; ticks+=100;
    for(i=0;i<50;i++) { car.bumped=BUMP_HARD; Bump(); ticks+=3; } assert(bangs==n+1);
    for(i=0;i<5;i++) { car.bumped=0; Bump(); ticks+=3; } car.bumped=BUMP_SOFT; Bump(); assert(bangs==n+1);
    ticks+=30; car.bumped=BUMP_SOMEBODY; Bump(); assert(bangs==n+2); car.bumped=0; soundOn=false;
}
int main(int argc, char **argv)
{
    if(argc>1) shots=fopen(argv[1],"wb");
    step=story; assert(AppMain(0,NULL,0)==0); assert(step->at==0xFFFFFFFFU && opens==closes && locks==0 && closedForms==1 && maskNow==keyBitsAll && handled==2 && logs==3);
    options=false; shown=0; step=second; assert(AppMain(0,NULL,0)==0 && opens==closes && locks==0 && step->at==0xFFFFFFFFU);
    assert(starts==ended); ((Settings *)saved)->sound=1; silentUnit=1; tones=0;                  /* now with one voice */
    for(wantMood=0;wantMood<3;wantMood++) { int was=wantMood; ((Settings *)saved)->mood=(UInt8)was; savedVersion=1; savedSize=8; wantMood=was==2 ? STREET_NIGHT : STREET_GOLDEN; options=false; shown=0; step=older; assert(AppMain(0,NULL,0)==0 && step->at==0xFFFFFFFFU); assert(savedVersion==2); wantMood=was; }
    options=false; shown=0; step=third; broken_=1; wasDrawn=drawn; assert(AppMain(0,NULL,0)==0 && locks==0 && step->at==0xFFFFFFFFU);
    assert(AppMain(1,NULL,0)==0); if(shots) fclose(shots);
    assert(tones>30); Melody(); Touch();
    printf("CityDrive: menu, drive, options and Palm OS in turn: %u pictures, %d tones, passed\n",flips,tones); return 0;
}
