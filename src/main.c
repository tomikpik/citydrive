#include <PalmOS.h>
#include "ids.h"
#include "street.h"
#include "gfx.h"
#include "art.h"
#include "trap.h"
#include "log.h"
#include "timer.h"
#include "sound.h"
#include "song.h"
#include "watch.h"
#include "title.h"
#include "world.h"
#include "stickers.h"

#define VERSION "2.7.1"
#define LIMIT 50000UL             /* us: the hard limit is 20 pictures a second */
#define PLLCR 0xFFFFF200UL
#ifndef REGISTER                  /* of the processor; tests/test_drive_main.c has its own */
#define REGISTER(address) (*(volatile UInt16 *)(address))
#endif
static Char status[64],line[160];   /* a wrong line of the self-test takes up to 123 */
static Car car;
static UInt16 history=3;          /* overdrive looks back three pictures, about 95 ms at 30/s */

/* Where the time goes: physics and events, scene, joining and waiting for the chip,
 * signs, flip. */
enum { T_MOVE, T_SCENE, T_JOIN, T_SIGN, T_FLIP, TIMES };
extern Trap streetTrap;
static UInt32 spent[TIMES],mark;
static void Spent(UInt16 what) FRONT;
static void Spent(UInt16 what) { UInt32 now=TimerNow(); spent[what]+=TimerMicro(now-mark); mark=now; }
/* Small signs in the upper corners: light text on a dark ground. */
#define SIGN_H 11
#define FPS_W 36
#define KMH_W 52
typedef struct { BitmapType *bitmap; WinHandle window; UInt8 *bits; UInt16 w; } Sign;
/* In the second part of the program, see front.h. */
static Boolean MakeSign(Sign *s, UInt16 w) FRONT;
static void FreeSign(Sign *s) FRONT;
static void WriteSign(Sign *s, const Char *text) FRONT;
static void PutSign(const Sign *s, UInt8 *page, UInt16 x) FRONT;
static void Colors(void) FRONT;
static UInt16 Prepare(const UInt8 *pal) FRONT;
static void Tone(UInt16 hertz, UInt16 ms, UInt16 loud) FRONT;
static void Quiet(void) FRONT;
static void Beat(void) FRONT;
static void Music(void) FRONT;
static void Bang(UInt16 from, UInt16 bytes) FRONT;
static void Bump(void) FRONT;
static UInt16 Keys(void) FRONT;
static Boolean Open(void) FRONT;
static UInt16 Tones(void) FRONT;
static void LogScreen(void) FRONT;
static void LogEngine(UInt16 flags) FRONT;
static void Phase(CityU16 what) FRONT;
static void Watched(UInt32 number, UInt32 scene, UInt16 made, Boolean probed) FRONT;
static void Drive(EventType *e, UInt16 flags, UInt16 made) FRONT;
static UInt16 Menu(EventType *e) FRONT;
static Boolean Chart(EventType *e, Boolean street) FRONT;
static void Flight(const World *map, Boolean back) FRONT;
static UInt16 Late(UInt32 *last) FRONT;
static Boolean Play(EventType *e) FRONT;
static void Restore(void) FRONT;
static void Keep(void) FRONT;
static void Blip(UInt16 hertz) FRONT;
static void Text(const Char *s, Coord y) FRONT;
static void Redraw(void) FRONT;
static Boolean Checked(UInt16 box) FRONT;
static void Tick(UInt16 box, Boolean on) FRONT;
static Boolean MainEvent(EventType *e) FRONT;
static Sign fpsSign,kmhSign;
static UInt8 light,dark;
static Boolean MakeSign(Sign *s, UInt16 w)
{
    UInt16 err=0,rowBytes=0; Coord bw,bh;
    s->bitmap=BmpCreate(w,SIGN_H,8,NULL,&err); if(!s->bitmap || err) { s->bitmap=NULL; return false; }
    BmpGetDimensions(s->bitmap,&bw,&bh,&rowBytes);
    s->window=rowBytes==w ? WinCreateBitmapWindow(s->bitmap,&err) : NULL;
    if(!s->window || err) { s->window=NULL; return false; }
    s->bits=BmpGetBits(s->bitmap); s->w=w; return true;
}
static void FreeSign(Sign *s)
{
    if(s->window) WinDeleteWindow(s->window,false);
    if(s->bitmap) BmpDelete(s->bitmap);
    s->window=NULL; s->bitmap=NULL;
}
static void WriteSign(Sign *s, const Char *text)
{
    WinHandle old=WinSetDrawWindow(s->window); RectangleType r; UInt8 *p=s->bits; UInt16 i,n=(UInt16)(s->w*SIGN_H);
    RctSetRectangle(&r,0,0,s->w,SIGN_H); WinEraseRectangle(&r,0);
    WinDrawChars(text,StrLen(text),(Coord)((s->w-FntCharsWidth(text,StrLen(text)))/2),0);
    WinSetDrawWindow(old);
    for(i=0;i<n;i++,p++) *p=*p ? light : dark;
}
static void PutSign(const Sign *s, UInt8 *page, UInt16 x)
{
    UInt16 y; const UInt8 *p=s->bits;
    for(y=0,page+=x;y<SIGN_H;y++,p+=s->w,page+=CITY_WIDTH) CopyLongs(page,p,(UInt16)(s->w/4));
}

/* index = kind of the old colour * 32 + new colour, 16 more in a shadow or a light: what has changed is shown stronger
 * for a while, so that the slow display catches up (docs/notes/GHOSTING.md). The old colour is one of the two of its kind; if
 * the new one is of that kind, too, nothing is made stronger. */
static void Colors(void)
{
    UInt16 o,n,i,k,s; Int16 v,m; UInt8 c[3];
    if(streetMany) { for(i=0;i<256;i++) { StreetEntry(i,c); GfxColor(i,c[0],c[1],c[2]); } return; }
    for(k=0;k<8;k++) for(s=0;s<2;s++) for(n=0;n<16;n++) {
        for(o=0;KIND(o)!=k;o++) { }
        for(i=0;i<3;i++) {
            v=StreetColor(n,s,i); m=(Int16)((StreetColor(o,s,i)+StreetColor(o^13,s,i))>>1);
            if(KIND(n)!=k) v=(Int16)(v+(v-m)*3/2);
            c[i]=(UInt8)(v<0 ? 0 : v>255 ? 255 : v);
        }
        GfxColor((UInt16)(k*32+s*16+n),c[0],c[1],c[2]);
    }
}

/* What the player has chosen, kept in the preferences of Palm OS. fps to log are the hidden options. */
#define SETTINGS 2                /* version; 1 had the light of noon between the two */
typedef struct { UInt8 type,mood,sound,fps,camera,soft,log,few,beeps,none; } Settings;       /* few: 16 colours, not 32; beeps: music with one voice */
static Settings set;
static void Restore(void)
{
    UInt16 size=sizeof(Settings); Int16 v=PrefGetAppPreferences('M1Cv',1,&set,&size,true);
    if(v==1 && size==8) { set.mood>>=1; set.few=set.beeps=set.none=0; v=SETTINGS; size=sizeof(Settings); }
    if(v!=SETTINGS || size!=sizeof(Settings) || set.type>=CAR_TYPES || set.mood>=STREET_MOODS) {
        set.type=CAR_SALOON; set.mood=STREET_GOLDEN; set.sound=set.fps=set.camera=set.soft=set.log=1; set.few=set.beeps=set.none=0;
    }
}
static void Keep(void) { set.type=car.type; PrefSetAppPreferences('M1Cv',1,SETTINGS,&set,sizeof(Settings),true); }
/* Tries the drawing engine and paints trees and clouds, about half a second. */
static UInt16 Prepare(const UInt8 *pal)
{
    UInt32 a=GfxSpare(0),b=GfxSpare(1),c=GfxSpare(2),rest; UInt16 flags;
    StreetRoad(0xFFFFFFFFUL); StreetSoft(0,0,0); StreetKeep(0xFFFFFFFFUL,NULL); if(!set.soft || !gfxPalette || a==0xFFFFFFFFUL) return 0;
    rest=GfxRest();                            /* writes there, so before ArtRoad: its last row lies in it */
    flags=ArtTest((UInt8 *)(MQ_VRAM+a),a); mqFailed=0;
    if(b==0xFFFFFFFFUL) flags&=~ART_SPRITE;
    if(flags&ART_SPRITE) { ArtPage((UInt8 *)(MQ_VRAM+a),0,pal); ArtPage((UInt8 *)(MQ_VRAM+b),1,pal); }
    if(c==0xFFFFFFFFUL) flags&=~ART_ROAD;
    if(flags&ART_ROAD) { ArtRoad((UInt8 *)(MQ_VRAM+c),pal,(UInt16)(flags&ART_GRAIN)); StreetRoad(c); }
    StreetSoft(flags,a,b); if(flags&ART_SPRITE) StreetKeep(rest==0xFFFFFFFFUL ? rest : rest+CITY_WIDTH,(UInt8 *)MQ_VRAM);
    return flags;
}
#define TIMER_COUNT REGISTER(0xFFFFF608UL)
/* ---- sound ---- SndDoCmd with a frequency returns at once and the tone goes on by itself.
 * Palm OS sets it up for 33 MHz (M130Bench sees to that), so at 66 MHz it sounds an octave higher: ask for half of it. */
static UInt16 volume,tone,toneAt; static UInt32 menuPictures; static UInt8 palette[STREET_TONES]; static const UInt8 *menus[2];
static void Tone(UInt16 hertz, UInt16 ms, UInt16 loud)
{
    SndCommandType c; c.cmd=sndCmdFrqOn; c.param1=timerPeriod && !(REGISTER(PLLCR)&0x00A0) ? hertz>>1 : hertz; c.param2=ms; c.param3=loud; SndDoCmd(NULL,&c,true);
}
static void Quiet(void) { SndCommandType c; c.cmd=sndCmdQuiet; c.param1=0; c.param2=c.param3=0; SndDoCmd(NULL,&c,true); tone=0; }
/* The music, made by models/song.py: tones of 4 bytes. Called every few milliseconds. */
static const UInt8 *song,*order,*effects,*wave[WAVES]; static UInt32 due,playlist[ORDER+2]; static UInt16 at;
/* Begins or ends the synthesizer, as the settings are now. */
static void Music(void)
{
    UInt16 i;
    if(!set.sound || !volume || set.beeps || !order || !effects) { SoundStop(); return; }
    if(soundOn) return;
    if(tone) Quiet();
    for(i=0;i<ORDER;i++) if(!(playlist[i]=(UInt32)wave[order[i]])) return;
    playlist[ORDER]=0; playlist[ORDER+1]=(UInt32)playlist; SoundStart(playlist,WAVE_BYTES);
}
static void Beat(void)
{
    UInt16 n; UInt32 now; const UInt8 *e;
    if(soundOn) { SoundCheck(); return; }
    if(!song || !volume || !set.sound) return;
    now=TimGetTicks(); if((Int32)(now-due)<0) return;
    if(now-due>50) due=now;                    /* after a pause it goes on where it was */
    do { e=song+at; if(!e[2]) { at=0; e=song; } at+=4; due+=e[2]; } while((Int32)(now-due)>=0);
    if((Int16)((UInt16)now-toneAt)<0) return;   /* a bump or a button is heard now */
    n=(UInt16)(((UInt16)e[0]<<8)|e[1]); if(n) { Tone(n,(UInt16)(e[2]*10+40),(UInt16)((UInt16)(e[3]*volume)>>6)); tone=1; } else if(tone) Quiet();
}
static void Bang(UInt16 from, UInt16 bytes) { SoundBang(effects+from,bytes); }
/* A sound when something is touched, not all the time while pushing against it. */
static void Bump(void)
{
    static UInt16 last; UInt16 now=(UInt16)TimGetTicks(),before=(UInt16)(now-last);
    if(!car.bumped) return;
    last=now; if(!volume || before<25) return;
    if(!soundOn) { Tone((UInt16)(car.bumped==BUMP_SOFT ? 90 : 190),60,volume); tone=1; toneAt=(UInt16)(now+6); }
    else if(car.bumped==BUMP_HARD) Bang(CRASH); else if(car.bumped==BUMP_SOMEBODY) Bang(THUD); else Bang(BUMP);
}
#define STEERING (keyBitHard1|keyBitHard2|keyBitHard3|keyBitHard4|keyBitPageUp|keyBitPageDown)
static UInt16 Keys(void)
{
    UInt32 k=KeyCurrentState(); UInt16 r=0;
    if(k&keyBitHard1) r|=KEY_GAS;
    if(k&keyBitPageUp) r|=KEY_USE;
    if(k&(keyBitPageDown|keyBitHard2)) r|=KEY_BRAKE;
    if(k&keyBitHard3) r|=KEY_LEFT;
    if(k&keyBitHard4) r|=KEY_RIGHT;
    return r;
}
/* Takes the display. */
static Boolean Open(void)
{
    *status=0; StreetMood(set.mood); StreetCamera(set.camera);
    if(!GfxOpen()) { StrPrintF(status,"No GPU access: check %u, %lx %lx",gfxWhy,gfxScreen,gfxShown); LogBegin("CityDrive " VERSION); LogLine(status); return false; }
    if(gfxPalette) GfxHistory(history);
    return true;
}
/* 32 or 16 colours: the palette, the menu, and all that is painted once. */
static UInt16 Tones(void)
{
    StreetMany((UInt16)!set.few,palette); mqNew=(UInt16)(set.few ? 0x1F : 0x3F); titleMenu=menus[!set.few]; light=palette[STREET_LIGHT]; dark=palette[STREET_DARK]; Colors(); return Prepare(palette);
}
static void LogScreen(void)
{
    StrPrintF(line,"screen %lx, palette %d, steps %d, PLLCR %x",gfxScreen,(Int16)gfxPalette,GfxSteps(),
        timerPeriod ? REGISTER(PLLCR) : 0); LogLine(line);
    StrPrintF(line,"sound %u a second, lowest %u, stopped %u, tone %x %x, %x %x, %x, ports %x %x %x %x",soundRate,soundLow,soundStops,soundOS[0],soundOS[1],soundOS[2],soundOS[3],soundOS[4],soundPort[0],soundPort[1],soundPort[2],soundPort[3]); LogLine(line);
}
/* What the self-test saw: a line 13 to the right and 5 down, six rows of 16 pixels. */
static void LogEngine(UInt16 flags)
{
    UInt16 i,k,n;
    StrPrintF(line,"engine %x, line %x %x %x %x %x %x",flags,artLines[0],artLines[1],artLines[2],artLines[3],artLines[4],artLines[5]); LogLine(line);
    n=StrPrintF(line,"lines %x",artGood);     /* and where the pixels of the wrong ones are */
    for(i=0;i<ART_BAD && artBad[i].count!=0xFFFF;i++) {
        LogLine(line); n=StrPrintF(line,"wrong line %u, %u pixels:",artBad[i].line,artBad[i].count);
        for(k=0;k<artBad[i].count && k<ART_DOTS;k++) n+=StrPrintF(line+n," %u,%u",(UInt16)artBad[i].x[k],(UInt16)artBad[i].y[k]);
    }
    LogLine(line);
}
/* The stopwatch of every 16th picture, see watch.h. It reads the timer without asking Palm OS:
 * that is quick, but does not see whole ticks. Where a phase was interrupted for longer,
 * the phases together are 10 ms or more shorter than the scene. */
static Watch *watch; static UInt16 phaseMark,phases[PHASES],stops;
static void Phase(CityU16 what)
{
    UInt16 now=TIMER_COUNT,n=(UInt16)(now-phaseMark); if(now<phaseMark) n+=timerPeriod;
    phases[what]+=(UInt16)(n>>2); stops++; phaseMark=now;
}
static void Watched(UInt32 number, UInt32 scene, UInt16 made, Boolean probed)
{
    Shot *s; UInt16 pass,i;
    for(pass=0;pass<2;pass++) {
        s=NULL;
        if(pass) { if(scene>watchLeast) s=WatchSlow(watch,&car,number,scene); }
        else if(probed) s=WatchSample(watch,&car,number,scene,phases);
        if(!s) continue;
        s->made=made;
        if(probed) { s->stops=stops; for(i=0;i<PHASES;i++) s->phase[i]=phases[i]; }
    }
}
/* The menu, over a picture of the town. TITLE_GO, TITLE_OPTIONS or, when Palm OS wants something, TITLE_NONE
 * with that event in *e. */
static void Blip(UInt16 hertz) { if(soundOn) Bang(CLICK); else if(set.sound && volume) { Tone(hertz,25,volume); toneAt=(UInt16)(TimGetTicks()+5); } else if(tone) Quiet(); }
static UInt16 Late(UInt32 *last) { UInt32 now=TimGetTicks(); UInt16 n=(UInt16)(now-*last>25 ? 25 : now-*last); *last=now; return n; }
/* The map of the town, till its button or, with false, till Palm OS wants something. street: the camera flies there from
 * behind the player, and back at the end. */
static UInt32 chartPictures,chartTicks,chartWorst;
static void Flight(const World *map, Boolean back)
{
    UInt32 last=TimGetTicks(); UInt16 t=0;
    for(;;) {
        MQBegin(GfxDraw()); FlightDraw(&car,map,(CityU16)(back ? FLIGHT-t : t),palette); GfxJoin(); MQEnd(); Beat(); GfxNext(); GfxFlip();
        if(mqFailed || t>=FLIGHT) return;
        t+=Late(&last); if(t>FLIGHT) t=FLIGHT;
    }
}
static Boolean Chart(EventType *e, Boolean street)
{
    static World world; UInt16 n,k,what,pressed=WORLD_NONE,ticks; UInt32 last=TimGetTicks(),t; Int16 x=0,y=0,lean; Boolean drag=false; UInt8 *next;
    WorldStart(&world); if(street) { WorldOver(&world,&car); Flight(&world,false); last=TimGetTicks(); }
    for(;;) {
        what=WORLD_NONE; EvtResetAutoOffTimer();
        for(n=0;n<24;n++) {                   /* the pen is quicker than the pictures: all its events at once */
            EvtGetEvent(e,0); if(e->eType==nilEvent) break;
            if(e->eType==penDownEvent) {
                if(e->screenY>=CITY_HEIGHT) return false;
                what=pressed=WorldHit(e->screenX,e->screenY); x=e->screenX; y=e->screenY; drag=(Boolean)(pressed==WORLD_NONE);
            } else if(e->eType==penMoveEvent) { if(drag) { WorldDrag(&world,(CityI16)(e->screenX-x),(CityI16)(e->screenY-y)); x=e->screenX; y=e->screenY; } }
            else if(e->eType==penUpEvent) { drag=false; pressed=WORLD_NONE; }
            else if(e->eType==keyDownEvent && ((e->data.keyDown.chr>=vchrHard1 && e->data.keyDown.chr<=vchrHard4) || e->data.keyDown.chr==vchrPageUp || e->data.keyDown.chr==vchrPageDown)) { }
            else if(e->eType!=winEnterEvent && e->eType!=winExitEvent) return false;
            if(what) break;
        }
        e->eType=nilEvent; if(what) Blip(what==WORLD_LESS ? 523 : 659);
        if(what==WORLD_BACK) { if(street) Flight(&world,true); return true; }
        WorldPress(&world,what,&car); k=(UInt16)KeyCurrentState(); lean=(Int16)(((k&keyBitPageUp)!=0)-((k&keyBitPageDown)!=0));
        ticks=Late(&last); WorldMove(&world,(UInt16)((Keys()&(KEY_LEFT|KEY_RIGHT|KEY_GAS))|(k&keyBitHard2 ? KEY_BRAKE : 0)),lean,ticks);
        t=TimerNow(); MQBegin(GfxDraw()); WorldDraw(&world,palette); GfxJoin(); MQEnd(); t=TimerNow()-t; if(t>chartWorst) chartWorst=t;
        Beat(); next=GfxNext(); if(next) WorldPaint(next,&world,&car,pressed);
        GfxFlip(); chartPictures++; chartTicks+=ticks; if(mqFailed) { StrCopy(status,"GPU stopped responding."); return false; }
    }
}
static UInt16 Menu(EventType *e)
{
    static Car stage; Title t; UInt16 keys,held=Keys(),what=TITLE_NONE; UInt32 now,last=TimGetTicks(),first=last,all=0; UInt8 *next;
    TitlePlace(&stage); StreetLeave(PART_OWN); StreetProbe(0);
    t.type=car.type; t.slide=0; t.pressed=TITLE_NONE;
    for(;;) {
        EvtGetEvent(e,0); what=TITLE_NONE;
        if(e->eType==penDownEvent) what=e->screenY<CITY_HEIGHT ? TitleHit(e->screenX,e->screenY) : TITLE_NONE;
        else if(e->eType==keyDownEvent) {
            if(e->data.keyDown.chr==vchrMenu) what=TITLE_OPTIONS;
            else if(!((e->data.keyDown.chr>=vchrHard1 && e->data.keyDown.chr<=vchrHard4) || e->data.keyDown.chr==vchrPageUp || e->data.keyDown.chr==vchrPageDown)) return TITLE_NONE;
        } else if(e->eType!=nilEvent && e->eType!=penUpEvent && e->eType!=penMoveEvent && e->eType!=winEnterEvent && e->eType!=winExitEvent) return TITLE_NONE;
        if(e->eType==penUpEvent) t.pressed=TITLE_NONE;
        e->eType=nilEvent; keys=Keys(); held=(UInt16)(keys&~held);     /* those just pressed */
        if(held&(KEY_GAS|KEY_USE)) what=TITLE_GO; else if(held&KEY_LEFT) what=TITLE_PREVIOUS; else if(held&KEY_RIGHT) what=TITLE_NEXT;
        else if(held&KEY_BRAKE) what=(UInt16)(TITLE_LIGHT+(set.mood+1)%STREET_MOODS);
        held=keys;
        if(what==TITLE_GO || what==TITLE_OPTIONS || what==TITLE_COLORS) break;
        if(what==TITLE_NEXT || what==TITLE_PREVIOUS) {
            t.type=(UInt16)((t.type+(what==TITLE_NEXT ? 1 : CAR_TYPES-1))%CAR_TYPES); t.slide=(Int16)(what==TITLE_NEXT ? 120 : -120); t.pressed=what; CarChoose(&car,t.type); Blip(what==TITLE_NEXT ? 660 : 587);
        } else if(what==TITLE_SOUND) { set.sound=!set.sound; Music(); Blip(880); }
        else if(what==TITLE_MAP) { Blip(784); if(!Chart(e,false)) { if(!mqFailed && e->eType==penDownEvent) e->eType=nilEvent; what=TITLE_NONE; break; } last=TimGetTicks(); held=Keys(); t.pressed=TITLE_NONE; }
        else if(what>=TITLE_LIGHT) { set.mood=(UInt8)(what-TITLE_LIGHT); StreetMood(set.mood); Colors(); Blip((UInt16)(440+set.mood*110)); }
        t.mood=set.mood; t.sound=set.sound;
        now=TimGetTicks(); keys=(UInt16)(now-last>25 ? 25 : now-last); last=now;
        CarMove(&stage,0,keys);
        MQBegin(GfxDraw()); StreetDraw(&stage,1,palette); GfxJoin(); MQEnd();
        Beat(); next=GfxNext(); if(next) TitlePaint(next,&t);
        GfxFlip(); all++; if(mqFailed) { StrCopy(status,"GPU stopped responding."); break; }
        /* The car rolls in, ever slower. */
        for(;keys && t.slide;keys=(UInt16)(keys>2 ? keys-2 : 0)) t.slide=(Int16)(t.slide>0 ? t.slide-1-(t.slide>>3) : t.slide+1+(-t.slide>>3));
    }
    StreetLeave(0); now=TimGetTicks()-first; menuPictures=now ? all*SysTicksPerSecond()/now : 0;
    return what;
}
/* Until a tap, or until Palm OS wants something: that event is left in *e and handled after the display
 * has been given back. */
static void Drive(EventType *e, UInt16 flags, UInt16 made)
{
    UInt32 hz=SysTicksPerSecond(),first,last,now,second,quarter,frames=0,all=0,t,worst=0,low=999,high=0,late=0,scene;
    UInt16 i,keys,count,out=0,in=0; UInt16 painted; UInt8 foot; Char b[24]; Boolean probed; UInt8 *next; Boolean pressed=false;
    car.held=1;                                /* the button that started it does not count */
    WriteSign(&fpsSign,"- fps"); WriteSign(&kmhSign,car.foot ? "on foot" : "0 km/h"); EvtResetAutoOffTimer();
    first=last=second=quarter=TimGetTicks();
    for(i=0;i<TIMES;i++) spent[i]=0;
    watch=NULL; if(timerPeriod && set.log) watch=MemPtrNew(sizeof(Watch));
    if(watch) WatchStart(watch,timerPeriod);
    streetMade=0; streetTrap.waits=0; streetHaste=1; mark=TimerNow();
    for(;;) {
        /* Every fourth picture is often enough for the pen; the buttons are read below. */
        if(all&3) e->eType=nilEvent; else EvtGetEvent(e,0);
        if(e->eType==penDownEvent) {
            if(e->screenY<CITY_HEIGHT && e->screenX>=CITY_WIDTH-30 && e->screenY>=CITY_HEIGHT-30) {        /* up to the map and down again */
                Blip(784); now=TimGetTicks(); if(!Chart(e,true)) break;
                last=second=quarter=TimGetTicks(); first+=last-now; frames=0; EvtFlushPenQueue(); e->eType=nilEvent; continue;
            }
            if(e->screenY<CITY_HEIGHT) e->eType=nilEvent;
            break;
        }
        if(e->eType==keyDownEvent && ((e->data.keyDown.chr>=vchrHard1 && e->data.keyDown.chr<=vchrHard4) ||
           e->data.keyDown.chr==vchrPageUp || e->data.keyDown.chr==vchrPageDown)) continue;
        if(e->eType!=nilEvent && e->eType!=penUpEvent && e->eType!=penMoveEvent && e->eType!=winEnterEvent &&
           e->eType!=winExitEvent) break;
        mark=t=TimerNow();
        painted=streetMade; probed=(Boolean)(watch && WatchTurn(all));
        if(probed) { for(i=0;i<PHASES;i++) phases[i]=0; stops=0; StreetProbe(Phase); }
        MQBegin(GfxDraw()); scene=TimerNow(); phaseMark=TIMER_COUNT; StreetDraw(&car,1,palette); Spent(T_SCENE); scene=mark-scene; GfxJoin();
        if(probed) StreetProbe(0);
        if(watch) Watched(all,scene,(UInt16)(streetMade-painted),probed);
        /* The next step of the town while the chip still copies: it has a millisecond to do. */
        keys=Keys(); if(keys) pressed=true;
        foot=car.foot;
        now=TimGetTicks(); CarMove(&car,keys,(UInt16)(now-last>25 ? 25 : now-last)); last=now;
        if(set.sound) Bump();
        Beat();
        if(car.foot!=foot) { if(foot) in++; else out++; quarter=0; }        /* the sign follows at once */
        if(now-quarter>=hz/4) { 
            if(!car.foot) StrPrintF(b,"%d km/h",CarKmh(&car)); else if(CarReach(&car)) StrCopy(b,"Up: get in"); else StrCopy(b,"on foot");
            WriteSign(&kmhSign,b); quarter=now;
        }
        if(now-second>=hz) {
            scene=(frames*hz+(now-second)/2)/(now-second); if(scene<low) low=scene;      /* not t: it holds the start of the picture */
            if(scene>high) high=scene;
            StrPrintF(b,"%ld fps",scene); WriteSign(&fpsSign,b); frames=0; second=now;
            if(pressed) EvtResetAutoOffTimer();
            pressed=false;
        }
        Spent(T_MOVE); MQEnd(); Spent(T_JOIN);
        t=mark-t; if(t>worst) worst=t;
        if(TimerMicro(t)>LIMIT) late++;         /* everything is always drawn, also when it takes long */
        next=GfxNext(); if(next) { if(set.fps) PutSign(&fpsSign,next,0); PutSign(&kmhSign,next,CITY_WIDTH-KMH_W); if(titleMenu) StickerAt(next,MENU_CHART,CITY_WIDTH-13,CITY_HEIGHT-13); }
        Spent(T_SIGN); GfxFlip(); Spent(T_FLIP); frames++; all++;
        if(mqFailed) { e->eType=nilEvent; StrCopy(status,"GPU stopped responding."); break; }
    }
    now=TimGetTicks()-first;
    StreetProbe(0); LogBegin("CityDrive " VERSION);
    LogScreen();
    if(now) { StrPrintF(line,"%lu pictures in %lu ticks, %lu.%lu fps, slowest %lu us",all,now,all*hz/now,all*hz*10UL/now%10UL,TimerMicro(worst)); LogLine(line); }
    if(high) { StrPrintF(line,"seconds: %lu to %lu fps",low,high); LogLine(line); }
    if(all) {
        StrPrintF(line,"us a picture: move %lu, scene %lu, join %lu, signs %lu, flip %lu; FIFO waits %lu",spent[0]/all,spent[1]/all,spent[2]/all,spent[3]/all,spent[4]/all,streetTrap.waits/all); LogLine(line);
    }
    if(flags) LogEngine(flags);
    StrPrintF(line,"colours %d, soft %d, car %d, light %d, sound %d, camera %d, made in %u ticks; %lu pictures below 20 fps; menu %lu fps",(Int16)(set.few ? 16 : 32),(Int16)set.soft,(Int16)car.type,(Int16)set.mood,(Int16)set.sound,(Int16)set.camera,made,late,menuPictures); LogLine(line);
    StrPrintF(line,"out %u, in %u, now %s",out,in,car.foot ? "on foot" : "driving"); LogLine(line);
    StrPrintF(line,"car painted %u times",streetMade); LogLine(line);
    if(chartPictures) { StrPrintF(line,"map: %lu pictures in %lu ticks, slowest %lu us",chartPictures,chartTicks,TimerMicro(chartWorst)); LogLine(line); chartPictures=chartTicks=chartWorst=0; }
    if(*status) LogLine(status);
    if(watch) {
        watch->pictures=all;
        if(watch->probed) LogLine("us in the phases:");
        if(watch->probed) for(i=count=0;i<PHASES;i++) { count+=StrPrintF(line+count,"%lu ",TimerMicro(watch->all[i]/watch->probed*4)); if((i&7)==7 || i==PHASES-1) { LogLine(line); count=0; } }
        LogData(watch,sizeof(Watch)); MemPtrFree(watch); watch=NULL;
    }
}

/* Takes the display: menu and drive in turn. True: the page with the options is wanted, or the display
 * cannot be taken. False: Palm OS wants something, *e. */
static Boolean Play(EventType *e)
{
    WinHandle old; UInt32 made; UInt16 flags,what=TITLE_NONE;
    e->eType=nilEvent; if(!fpsSign.window || !kmhSign.window || !Open()) return true;
    if(!gfxPalette) { GfxClose(); StrCopy(status,"The colours cannot be changed."); return true; }
    made=TimGetTicks(); flags=Tones(); made=TimGetTicks()-made;
    volume=(UInt16)PrefGetPreference(prefGameSoundVolume); if(volume>sndMaxAmp) volume=sndMaxAmp;
    old=WinSetDrawWindow(WinGetDisplayWindow());
    KeySetMask(~(UInt32)STEERING);            /* the buttons only drive, no applications */
    streetBeat=Beat; Music();
    do {
        what=Menu(e); if(what==TITLE_COLORS && !mqFailed) { set.few^=1; GfxBlack(); flags=Tones(); Blip(880); continue; }
        if(what!=TITLE_GO || mqFailed) break;
        Drive(e,flags,(UInt16)made);
    } while(e->eType==nilEvent && !mqFailed);
    streetBeat=NULL; SoundStop(); if(tone) Quiet();
    GfxShowOS(); WinSetDrawWindow(old);
    KeySetMask(keyBitsAll); EvtFlushKeyQueue();
    GfxClose(); Keep();
    return (Boolean)(mqFailed || what==TITLE_OPTIONS);
}

static void Text(const Char *s, Coord y) { WinDrawChars(s,StrLen(s),2,y); }
static void Tick(UInt16 box, Boolean on) { FormType *f=FrmGetActiveForm(); FrmSetControlValue(f,FrmGetObjectIndex(f,box),on); }
static void Redraw(void)
{
    FormType *f=FrmGetActiveForm(); if(!f) return;
    Tick(FpsBox,set.fps); Tick(CameraBox,set.camera); Tick(SoftBox,set.soft); Tick(LogBox,set.log); Tick(ManyBox,(Boolean)!set.few); Tick(SynthBox,(Boolean)!set.beeps);
    FrmDrawForm(f);
    FntSetFont(boldFont); Text("Buttons below the display",17); FntSetFont(stdFont);
    Text("Up:  get out of the car, get in",28);
    Text("Date Book:  forward",38);
    Text("Phone, Down:  brake, backwards",48);
    Text("Two right buttons:  left, right",58);
    Text("Tap the display:  back to the menu",68);
    if(*status) Text(status,132);
    else if(timerPeriod && (REGISTER(PLLCR)&0x00A0)==0x0080) Text("Smoother at 66 MHz (set in M130Bench).",132);
}
static Boolean Checked(UInt16 box) { FormType *f=FrmGetActiveForm(); return (Boolean)(FrmGetControlValue(f,FrmGetObjectIndex(f,box))!=0); }
static Boolean options;           /* the page with the options is on the display, not the game */
static Boolean MainEvent(EventType *e)
{
    switch(e->eType) {
    case frmUpdateEvent: Redraw(); return true;
    case ctlSelectEvent:
        if(e->data.ctlSelect.controlID==StartButton) { CarStart(&car); StrCopy(status,"The car is back at the start."); Redraw(); return true; }
        if(e->data.ctlSelect.controlID!=DriveButton) break;
        set.fps=Checked(FpsBox); set.camera=Checked(CameraBox); set.soft=Checked(SoftBox); set.log=Checked(LogBox); set.few=(UInt8)!Checked(ManyBox); set.beeps=(UInt8)!Checked(SynthBox);
        options=false; return true;
    default: break;
    }
    return false;
}
UInt32 AppMain(UInt16 cmd, MemPtr cmdPBP, UInt16 launchFlags) FRONT;  /* start.c */
UInt32 AppMain(UInt16 cmd, MemPtr cmdPBP, UInt16 launchFlags)
{
    EventType e; UInt16 err,i; FormType *form; Boolean settled=true; MemHandle town,menu[2],music[3],waves[WAVES],cars[2*CAR_TYPES],folk[STREET_FOLK+2];
    (void)cmdPBP; (void)launchFlags;
    if(cmd!=sysAppLaunchCmdNormalLaunch) return errNone;
    town=DmGetResource('town',1000); if(!town) return dmErrResourceNotFound;
    cityTown=MemHandleLock(town);
    for(i=0;i<2*CAR_TYPES;i++) { cars[i]=DmGetResource('cars',(DmResID)(i<CAR_TYPES ? 1000+i : 1010-CAR_TYPES+i)); streetPhoto[i]=cars[i] ? MemHandleLock(cars[i]) : NULL; }      /* they stay in the storage memory */
    for(i=0;i<STREET_FOLK+2;i++) {
        const UInt8 *p; folk[i]=DmGetResource('folk',(DmResID)(1000+i)); p=folk[i] ? MemHandleLock(folk[i]) : NULL; if(i<STREET_FOLK) streetFolk[i]=p; else if(i==STREET_FOLK) artCrowns=p; else artGround=p;
    }
    for(i=0;i<3;i++) music[i]=DmGetResource('song',(DmResID)(1000+i));
    song=music[0] ? MemHandleLock(music[0]) : NULL; order=music[1] ? MemHandleLock(music[1]) : NULL; effects=music[2] ? MemHandleLock(music[2]) : NULL;
    for(i=0;i<WAVES;i++) { waves[i]=DmGetResource('wave',(DmResID)(1000+i)); wave[i]=waves[i] ? MemHandleLock(waves[i]) : NULL; }
    for(i=0;i<2;i++) { menu[i]=DmGetResource('menu',(DmResID)(1000+i)); menus[i]=menu[i] ? MemHandleLock(menu[i]) : NULL; }
    Restore(); TimerInit(); CarStart(&car); CarChoose(&car,set.type); StreetInit();
    if(!MakeSign(&fpsSign,FPS_W) || !MakeSign(&kmhSign,KMH_W)) StrCopy(status,"Not enough memory.");
    form=FrmInitForm(MainForm); FrmSetActiveForm(form); FrmSetEventHandler(form,MainEvent);
    for(;;) {
        /* The game runs inside Play. What it leaves for Palm OS is handled, with all that follows, before it goes on. */
        if(options) EvtGetEvent(&e,evtWaitForever);
        else if(settled) { settled=false; if(Play(&e)) { options=settled=true; Redraw(); continue; } }
        else { EvtGetEvent(&e,20); if(e.eType==nilEvent) { settled=true; continue; } }
        if(!SysHandleEvent(&e) && !MenuHandleEvent(NULL,&e,&err) && options) FrmDispatchEvent(&e);
        if(e.eType==appStopEvent) break;
    }
    Keep();
    FreeSign(&fpsSign); FreeSign(&kmhSign); FrmCloseAllForms(); MemHandleUnlock(town); DmReleaseResource(town);
    for(i=0;i<3;i++) if(music[i]) { MemHandleUnlock(music[i]); DmReleaseResource(music[i]); }
    for(i=0;i<WAVES;i++) if(waves[i]) { MemHandleUnlock(waves[i]); DmReleaseResource(waves[i]); }
    for(i=0;i<2;i++) if(menu[i]) { MemHandleUnlock(menu[i]); DmReleaseResource(menu[i]); }
    for(i=0;i<2*CAR_TYPES;i++) if(cars[i]) { MemHandleUnlock(cars[i]); DmReleaseResource(cars[i]); }
    for(i=0;i<STREET_FOLK+2;i++) if(folk[i]) { MemHandleUnlock(folk[i]); DmReleaseResource(folk[i]); }
    return errNone;
}
