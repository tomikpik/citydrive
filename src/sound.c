#include "sound.h"
#include "timer.h"
#define R8(a) (*(volatile UInt8 *)(a))
#define R16(a) (*(volatile UInt16 *)(a))
#define R32(a) (*(volatile UInt32 *)(a))
#define PCR 0xFFFFF003UL
#define PLLCR 0xFFFFF200UL
#define IVR 0xFFFFF300UL
#define IMR 0xFFFFF304UL
#define PWM1 0x80                 /* in IMR and ISR; level 6, as the 100 Hz tick of Palm OS */
#define PORTS 0xFFFFF400UL
#define PWMC1 0xFFFFF500UL
#define PWMP1 0xFFFFF504UL
#define PWMC2 0xFFFFF510UL
#define PWMP2 0xFFFFF512UL
/* What the interrupt needs; it lies behind the code, in a piece of dynamic memory of its own: the program itself is in
 * the storage memory that is protected, and %a5 can be anybody's in an interrupt. */
typedef struct { UInt32 old,next,end,list,bang,bangEnd; UInt16 bytes; } Vars;
extern void SoundTick(void) FRONT; extern void SoundVars(void) FRONT;
/* The unit asks when it has one sample or none left of five. Reading PWMC1 takes the question back; it is read before and
 * after: with the new samples in, nothing asks. The usual way (SoundTick) writes four bytes. The slow way goes byte by byte,
 * for the end of a piece and while an effect is added to the music. All other interrupts of level 6 go to Palm OS, whose
 * tick can take longer than two samples last: before that the unit is filled up. */
__asm__("
	.section front
	.even
SoundTick:
	movem.l %d1/%a0-%a2,-(%sp)
	lea SoundVars(%pc),%a1
	lea 0xFFFFF500,%a2
	move.l 4(%a1),%a0
	btst #7,0xFFFFF30F
	beq.s SoundOther
	tst.w (%a2)
	tst.l 16(%a1)
	bne.s SoundAsked
	move.l 8(%a1),%d1
	sub.l %a0,%d1
	subq.l #4,%d1
	ble.s SoundAsked
	move.b (%a0)+,3(%a2)
	move.b (%a0)+,3(%a2)
	move.b (%a0)+,3(%a2)
	move.b (%a0)+,3(%a2)
	move.l %a0,4(%a1)
	tst.w (%a2)
	movem.l (%sp)+,%d1/%a0-%a2
	rte
SoundAsked:
	movem.l %d0/%d2/%a3,-(%sp)
	moveq #3,%d0
	bsr.s SoundSlow
	movem.l (%sp)+,%d0/%d2/%a3
	movem.l (%sp)+,%d1/%a0-%a2
	rte
SoundOther:
	movem.l %d0/%d2/%a3,-(%sp)
	moveq #2,%d0
	bsr.s SoundSlow
	movem.l (%sp)+,%d0/%d2/%a3
	movem.l (%sp)+,%d1/%a0-%a2
	move.l SoundVars(%pc),-(%sp)
	rts
SoundSlow:
	btst #5,1(%a2)
	beq.s SoundFull
	moveq #0,%d2
	move.b (%a0)+,%d2
	tst.l 16(%a1)
	beq.s SoundPlain
	move.l 16(%a1),%a3
	move.b (%a3)+,%d1
	ext.w %d1
	add.w %d1,%d2
	cmp.w #255,%d2
	bls.s SoundFits
	tst.w %d2
	spl %d2
SoundFits:
	move.l %a3,16(%a1)
	cmpa.l 20(%a1),%a3
	bne.s SoundPlain
	clr.l 16(%a1)
SoundPlain:
	move.b %d2,3(%a2)
	cmpa.l 8(%a1),%a0
	bne.s SoundMore
	move.l 12(%a1),%a0
	tst.l (%a0)
	bne.s SoundPiece
	move.l 4(%a0),%a0
SoundPiece:
	move.l (%a0)+,%a3
	move.l %a0,12(%a1)
	move.l %a3,%a0
	adda.w 24(%a1),%a3
	move.l %a3,8(%a1)
SoundMore:
	dbra %d0,SoundSlow
SoundFull:
	move.l %a0,4(%a1)
	tst.w (%a2)
	rts
	.even
SoundVars:
	nop
	.text
");
Boolean soundOn; UInt16 soundRate,soundLow,soundStops,soundOS[5],soundPort[4];
static UInt8 *chunk; static Vars *vars; static UInt16 oldControl,control,checked; static UInt32 oldMask,seen,samples,ticks;
#define PORT_COUNT 10             /* A to K and M, 8 bytes each: direction, data, pull-up, function */
static UInt8 change[PORT_COUNT][4];
static volatile UInt32 *Vector(void) FRONT;
static void Ports(UInt8 (*p)[4]) FRONT;
static void Switch(void) FRONT;
static void Run(void) FRONT;
static volatile UInt32 *Vector(void) { return (volatile UInt32 *)((UInt32)(UInt16)((R8(IVR)&0xF8)+6)*4); }
static void Ports(UInt8 (*p)[4]) { UInt16 i,k; for(i=0;i<PORT_COUNT;i++) for(k=0;k<4;k++) p[i][k]=R8(PORTS+i*8+k); }
/* Turns over the bits of the ports that a tone of Palm OS had changed: the amplifier. */
static void Switch(void)
{
    UInt16 i,k; for(i=0;i<PORT_COUNT;i++) for(k=0;k<4;k++) if(change[i][k]) R8(PORTS+i*8+k)^=change[i][k];
}
static void Run(void) { R16(PWMC1)=0; R16(PWMC1)=control; R8(PWMP1)=0xFE; }
Boolean SoundStart(const UInt32 *list, UInt16 bytes)
{
    UInt8 was[PORT_COUNT][4],now[PORT_COUNT][4]; SndCommandType c; UInt16 i,k,n=0,size=(UInt16)((UInt32)SoundVars-(UInt32)SoundTick),status; UInt32 t; volatile UInt32 *v;
    if(soundOn) return true;
    if(!timerPeriod) return false;            /* another processor */
    chunk=MemPtrNew(size+sizeof(Vars)); if(!chunk) return false;
    MemMove(chunk,(void *)SoundTick,size); vars=(Vars *)(chunk+size); MemSet(vars,sizeof(Vars),0); vars->next=list[0]; vars->end=list[0]+bytes; vars->list=(UInt32)(list+1); vars->bytes=bytes;
    /* Palm OS plays a short, soft tone. What it switches on for that stays on. */
    Ports(was); c.cmd=sndCmdFrqOn; c.param1=1000; c.param2=20; c.param3=2; SndDoCmd(NULL,&c,true); Ports(now);
    soundOS[0]=R16(PWMC1); soundOS[1]=R16(PWMP1); soundOS[2]=R16(PWMC2); soundOS[3]=R16(PWMP2); soundOS[4]=R8(PCR);
    t=TimGetTicks(); while(TimGetTicks()-t<6) {}
    c.cmd=sndCmdQuiet; c.param1=0; c.param2=c.param3=0; SndDoCmd(NULL,&c,true); Ports(was);
    for(i=0;i<PORT_COUNT;i++) for(k=0;k<4;k++) {
        UInt8 b=(UInt8)(was[i][k]^now[i][k]);
        if(k==1) b&=(UInt8)(now[i][0]&now[i][3]);        /* data: only what goes out */
        if(k==2 || i==3) b=0;                  /* not the pull-ups, not port D with the buttons */
        change[i][k]=b; if(b && n<4) soundPort[n++]=(UInt16)((UInt16)(i*8+k)<<8|b);
    }
    Switch(); oldControl=R16(PWMC1);
    /* on, with interrupts, each sample 8 times, clock/2/256: 64.8 kHz, nobody hears that. At 66 MHz halved before. */
    control=(UInt16)(0x5C|(R16(PLLCR)&0x00A0 ? 0 : 0x100));
    status=SysDisableInts();
    v=Vector(); vars->old=*v; *v=(UInt32)chunk; Run(); oldMask=R32(IMR); R32(IMR)=oldMask&~(UInt32)PWM1;
    SysRestoreStatus(status);
    seen=samples=ticks=0; soundLow=0xFFFF; checked=(UInt16)TimGetTicks(); soundOn=true; return true;
}
void SoundStop(void)
{
    UInt16 status; Boolean ours; volatile UInt32 *v; if(!soundOn) return;
    status=SysDisableInts(); v=Vector();
    R32(IMR)|=oldMask&PWM1; R16(PWMC1)=0; ours=(Boolean)(*v==(UInt32)chunk); if(ours) *v=vars->old;
    SysRestoreStatus(status);
    R16(PWMC1)=oldControl; Switch(); if(ours) MemPtrFree(chunk); else MemPtrSetOwner(chunk,0);     /* somebody still calls it */
    soundOn=false;
}
void SoundBang(const UInt8 *from, UInt16 bytes)
{
    if(!soundOn) return;
    vars->bang=0; vars->bangEnd=(UInt32)from+bytes; vars->bang=(UInt32)from;     /* each of them in one instruction */
}
void SoundCheck(void)
{
    UInt16 now=(UInt16)TimGetTicks(),d=(UInt16)(now-checked); UInt32 n;
    if(!soundOn || d<20) return;
    n=vars->next; if(n==seen) { UInt16 status=SysDisableInts(); soundStops++; R32(IMR)&=~(UInt32)PWM1; Run(); SysRestoreStatus(status); }
    else if(n-seen<8000) {
        UInt16 rate=(UInt16)((n-seen)*100/d); if(rate<soundLow) soundLow=rate;
        samples+=n-seen; ticks+=d; soundRate=(UInt16)(samples*10/(ticks/10));
    }
    seen=n; checked=now;
}
