#ifndef CITYDRIVE_TIMER_H
#define CITYDRIVE_TIMER_H
#include "front.h"
#include <PalmOS.h>
/* Time in parts of a tick, from the timer that makes the ticks. */
extern UInt16 timerPeriod;        /* parts per tick, 0: TimerNow counts ticks */
void TimerInit(void) FRONT;
UInt32 TimerNow(void) FRONT;
UInt32 TimerMicro(UInt32 n) FRONT;      /* TimerNow units in microseconds */
#endif
