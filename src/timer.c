#include "timer.h"
UInt16 timerPeriod;
static UInt32 last;
void TimerInit(void)              /* timer 1 only on the VZ, running, restarting */
{
    UInt32 cpu=0;
    timerPeriod=0; last=0;
    if(!FtrGet(sysFtrCreator,sysFtrNumProcessorID,&cpu) && (cpu&sysFtrNumProcessorMask)==sysFtrNumProcessorVZ &&
       (*(volatile UInt16 *)0xFFFFF600UL&0x0111)==0x0011) timerPeriod=(UInt16)(*(volatile UInt16 *)0xFFFFF604UL+1);
    if(timerPeriod<100) timerPeriod=0;
}
UInt32 TimerNow(void)
{
    UInt32 t,now; UInt16 n;
    if(!timerPeriod) return TimGetTicks();
    do { t=TimGetTicks(); n=*(volatile UInt16 *)0xFFFFF608UL; } while(t!=TimGetTicks());
    now=t*timerPeriod+n;
    if((Int32)(now-last)<0 && last-now<timerPeriod) now+=timerPeriod;  /* tick still pending */
    return last=now;
}
UInt32 TimerMicro(UInt32 n)
{
    return timerPeriod ? n/timerPeriod*10000UL+n%timerPeriod*10000UL/timerPeriod : n*10000UL;
}
