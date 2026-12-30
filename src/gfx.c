#include <PalmOS.h>
#include "gfx.h"
#include "timer.h"

#define SAVE_FTR 1                /* and up: one feature per hidden page */
#define CP00 0x800                /* palette */
#define OS (GFX_HISTORY+2)        /* place of the Palm OS screen in base[] */
#define MQ_BYTES 0x40000UL         /* video memory */
#define SWAP(v) ((UInt16)(((UInt16)(v)>>8)|((UInt16)(v)<<8)))
/* In the second part of the program, see front.h. */
static Boolean Supported(void) FRONT;
static UInt16 Line(void) FRONT;
static void NextRefresh(void) FRONT;
static void Raw32(UInt16 off, UInt32 v) FRONT;
static void Show(UInt32 to) FRONT;
static UInt32 Page(UInt16 i) FRONT;
static UInt16 Back(UInt16 steps) FRONT;
static UInt8 *Bits(UInt32 b) FRONT;
static void Free(void) FRONT;
static Boolean Palette(void) FRONT;
static UInt8 *save[GFX_HISTORY+3]; /* storage heap: written with DmWrite; the last: of the rest */
static UInt32 base[GFX_HISTORY+3]; /* pages, offsets in video memory */
static UInt16 hidden;             /* pages beside the OS screen, 0 = not open */
static UInt32 rest;               /* the end of the video memory, behind all pages; 0 = none */
/* Pages are used in turn: "at" is drawn, the one "history" steps back is shown. */
static UInt16 at,filled,history; static UInt32 shown;
static UInt32 osColors[256],colors[256]; static Boolean newColors,active;
Boolean gfxPalette;
UInt32 gfxScreen,gfxShown;
static UInt32 flipTick,flipTime; static UInt16 flipLine;

UInt16 gfxWhy;                    /* first check that failed, 0 = none */
static Boolean Supported(void)
{
    UInt32 v=0; BitmapType *b;
    gfxWhy=1; if(FtrGet(sysFtrCreator,sysFtrNumOEMCompanyID,&v) || v!='palm') return false;
    gfxWhy=2; if(FtrGet(sysFtrCreator,sysFtrNumOEMDeviceID,&v) || v!='hbbs') return false;
    gfxShown=MQRead(GC0C)&0x3FFFFUL;
    b=WinGetBitmap(WinGetDisplayWindow());
    gfxWhy=3; if(!b) return false;
    /* Palm OS can move its screen inside the video memory (WinScreenLock). */
    gfxScreen=(UInt32)BmpGetBits(b)-MQ_VRAM;
    if(gfxScreen>MQ_BYTES-MQ_PAGE || (gfxScreen&7)) return false;
    /* DragonBall bus, chip and engine on, 8 bpp page of 160 bytes a line. */
    gfxWhy=4; if(SWAP(MQ_R(0x38C))!=0x40) return false;
    gfxWhy=5; if(!(SWAP(MQ_R(0x388))&1) || !(SWAP(MQ_R(0x394))&1)) return false;
    gfxWhy=6; if((SWAP(MQ_R(GC00))&0x0CF8)!=0x0038) return false;
    gfxWhy=7; if(gfxShown!=gfxScreen) return false;
    gfxWhy=8; return (Boolean)(SWAP(MQ_R(0x1B8))==CITY_WIDTH);
}
static UInt16 Line(void) { return (UInt16)(SWAP(MQ_R(GC1D))&0x3FF); }
/* The chip takes a new page at the start of a refresh. */
static void NextRefresh(void)
{
    UInt16 last=Line(),now; UInt32 i;
    for(i=0;i<50000UL;i++) { now=Line(); if(now<last) return; last=now; }
}
static void Raw32(UInt16 off, UInt32 v) { MQ_W(off,SWAP(v)); MQ_W(off+2,SWAP(v>>16)); }
static void Show(UInt32 to)
{
    UInt16 i;
    /* Above 64 KiB two writes are needed: not while the chip may take the address. */
    if((to|shown)>0xFFFFUL) { for(i=0;i<5000 && Line()>=165;i++) ; }
    MQ_W(GC0C,SWAP(to));
    if((to|shown)>0xFFFFUL) MQ_W(GC0C+2,SWAP(to>>16));
    shown=to;
}
static UInt32 Page(UInt16 i) { return i==history+2 ? base[OS] : base[i]; }
static UInt16 Back(UInt16 steps) { UInt16 n=(UInt16)(history+3); return (UInt16)((at+n-steps)%n); }
static UInt8 *Bits(UInt32 b) { return (UInt8 *)(MQ_VRAM+b); }

static void Free(void)
{
    UInt32 v; UInt16 i;
    for(i=0;i<GFX_HISTORY+3;i++) if(!FtrGet('M1Cv',(UInt16)(SAVE_FTR+i),&v)) FtrPtrFree('M1Cv',(UInt16)(SAVE_FTR+i));
    hidden=0; rest=0;
}
/* Can the palette be read and written? */
static Boolean Palette(void)
{
    UInt16 i; UInt32 old,v;
    for(i=0;i<256;i++) osColors[i]=MQRead((UInt16)(CP00+i*4))&0xFCFCFCUL;
    old=osColors[0xE7]; Raw32(CP00+0xE7*4,old^0xA8543CUL); v=MQRead(CP00+0xE7*4)&0xFCFCFCUL;
    Raw32(CP00+0xE7*4,old);
    return (Boolean)(v==((old^0xA8543CUL)&0xFCFCFCUL) && (MQRead(CP00+0xE7*4)&0xFCFCFCUL)==old);
}
Boolean GfxOpen(void)
{
    UInt32 stride,b; void *p; UInt16 i,n=0,count;
    if(hidden) return true;
    mqFailed=0;
    if(!Supported()) return false;
    gfxWhy=9;
    /* The engine state of Palm OS must be readable, or it cannot be restored. */
    MQBegin(0); MQIdle(); stride=MQRead(GE0A); b=MQRead(GE0B); MQEnd();
    if(mqFailed || (stride&0x3FF)!=CITY_WIDTH || (b&0xFFFFFUL)) {
        MQWrite(GE00,0); MQWrite(GE0A,CITY_WIDTH); MQWrite(GE0B,0); MQIdle();
        return false;
    }
    for(i=0;n<GFX_HISTORY+2 && i<MQ_BYTES/MQ_PAGE;i++) {   /* pages beside the screen */
        b=(UInt32)i*MQ_PAGE;
        if(b+MQ_PAGE<=gfxScreen || b>=gfxScreen+MQ_PAGE) base[n++]=b;
    }
    base[OS]=shown=gfxScreen;
    count=n; gfxWhy=10;
    Free();                                   /* left by a crash */
    for(n=0;n<count;n++) {
        p=NULL;
        if(FtrPtrNew('M1Cv',(UInt16)(SAVE_FTR+n),MQ_PAGE,&p) || !p) break;
        save[n]=p;
        if(DmWrite(p,0,Bits(base[n]),MQ_PAGE)) break;
    }
    if(n<2) { Free(); return false; }
    hidden=n;                                 /* less than all: shorter history */
    if(n==GFX_HISTORY+2 && gfxScreen+MQ_PAGE<=MQ_BYTES-GFX_REST && base[n-1]+MQ_PAGE<=MQ_BYTES-GFX_REST) {
        b=MQ_BYTES-GFX_REST; p=NULL;
        if(!FtrPtrNew('M1Cv',(UInt16)(SAVE_FTR+n),GFX_REST,&p) && p && !DmWrite(p,0,Bits(b),GFX_REST)) { save[n]=p; rest=b; }
    }
    gfxPalette=Palette();
    history=at=filled=0; active=newColors=false; flipTick=0; gfxWhy=0;
    return true;
}
Boolean GfxCanJoin(void) { return (Boolean)(hidden>=GFX_OVERDRIVE+2 && gfxPalette && base[OS]%CITY_WIDTH==0); }
void GfxShowOS(void)
{
    UInt16 i;
    if(!hidden) return;
    if(active) {
        UInt32 *p=(UInt32 *)Bits(base[OS]); for(i=0;i<MQ_PAGE/4;i++) *p++=0;
    }
    Show(base[OS]);
    if(active) {
        NextRefresh();
        if(gfxPalette) for(i=0;i<256;i++) Raw32((UInt16)(CP00+i*4),osColors[i]);
    }
    active=newColors=false; at=filled=0;
}
void GfxClose(void)
{
    UInt16 i;
    if(!hidden) return;
    GfxShowOS(); NextRefresh();               /* the pages must be off the display */
    for(i=0;i<hidden;i++) CopyLongs(Bits(base[i]),save[i],MQ_PAGE/4);
    if(rest) CopyLongs(Bits(rest),save[hidden],(UInt16)(GFX_REST/4));
    Free();
}
/* The picture on display moves to the OS page, then the pages start anew. */
void GfxHistory(UInt16 steps)
{
    if(steps && !GfxCanJoin()) steps=0;
    if(steps && steps+2>hidden) steps=(UInt16)(hidden-2);
    if(steps==history) return;
    if(shown!=base[OS]) { CopyLongs(Bits(base[OS]),Bits(shown),MQ_PAGE/4); Show(base[OS]); }
    NextRefresh();
    history=steps; at=filled=0;
}
void GfxBlack(void) { UInt16 i; NextRefresh(); for(i=0;i<256;i++) Raw32((UInt16)(CP00+i*4),0); newColors=active=true; at=filled=0; }
void GfxColor(UInt16 i, UInt8 red, UInt8 green, UInt8 blue)
{
    colors[i]=((UInt32)(blue&0xFC)<<16)|((UInt16)(green&0xFC)<<8)|(red&0xFC); newColors=true;
}
UInt32 GfxDraw(void) { return Page(at); }
void GfxJoin(void) { if(history && filled>=history) MQJoin(Page(at),Page(Back(history))); }
UInt8 *GfxNext(void) { return filled<history ? NULL : Bits(Page(Back(history))); }
UInt32 GfxSpare(UInt16 n) { n=(UInt16)(n+history+2); return n<hidden ? base[n] : 0xFFFFFFFFUL; }
UInt16 GfxSteps(void) { return history; }
void GfxFlip(void)
{
    UInt16 i;
    if(filled<history) filled++;
    else {
        /* The page shown two flips ago is drawn next, so the previous flip must have
         * taken effect: a refresh (8 ms) has begun since. */
        if(TimGetTicks()-flipTick<2 && Line()>=flipLine && (!timerPeriod || TimerNow()-flipTime<(UInt32)timerPeriod/100*86)) NextRefresh();
        Show(Page(Back(history)));
        if(!active || newColors) {
            NextRefresh();
            if(gfxPalette && newColors) for(i=0;i<256;i++) Raw32((UInt16)(CP00+i*4),colors[i]);
            newColors=false; active=true;
        }
        flipLine=Line(); flipTick=TimGetTicks(); flipTime=TimerNow();
    }
    if(++at==history+3) at=0;
}
void CopyLongs(void *to, const void *from, UInt16 longs)
{
    UInt32 *d=to; const UInt32 *s=from; UInt16 k;
    for(k=(UInt16)(longs>>3);k;k--) {
        *d++=*s++;*d++=*s++;*d++=*s++;*d++=*s++;*d++=*s++;*d++=*s++;*d++=*s++;*d++=*s++;
    }
    for(k=(UInt16)(longs&7);k;k--) *d++=*s++;
}
/* Nothing has used this memory before: does it keep what is written? */
UInt32 GfxRest(void)
{
    volatile UInt32 *p=(volatile UInt32 *)Bits(rest); UInt32 v; UInt16 i;
    if(!rest) return 0xFFFFFFFFUL;
    for(i=0,v=0x12345678UL;i<GFX_REST/4;i++,v+=0x9E3779B9UL) p[i]=v;
    for(i=0,v=0x12345678UL;i<GFX_REST/4;i++,v+=0x9E3779B9UL) if(p[i]!=v) return 0xFFFFFFFFUL;
    return rest;
}
