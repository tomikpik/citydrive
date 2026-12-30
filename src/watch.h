#ifndef CITYDRIVE_WATCH_H
#define CITYDRIVE_WATCH_H
#include "street.h"
/* Measures while driving without being felt: a stopwatch at the phases of every 16th
 * picture only, a few us a stop, and the state of the car at some pictures and at the slowest. The computer
 * draws the same pictures again in the emulator and finds the functions that cost the
 * most (tests/drive_report.py), so nothing more has to be measured here. */
#define WATCH_EVERY 16
#define WATCH_SAMPLES 32          /* spread over the whole drive */
#define WATCH_SLOW 12             /* the slowest, at least 90 pictures apart */
/* Times in units of the timer, "period" of them are 10 ms, phases in units of four; nothing is converted here.
 * stops: calls of the stopwatch, 0 = without. made: pictures of the own car painted. */
typedef struct { Car car; CityU32 number,scene; CityU16 none,made,stops,phase[PHASES]; CityU16 spare; } Shot;
typedef struct {
    CityU8 what[4];               /* "CDW1" */
    CityU16 shot,car,phases,samples,slow,every;      /* sizes and numbers of this version */
    CityU32 pictures,probed,all[PHASES]; CityU16 worst[PHASES],period,spare;
    Shot sample[WATCH_SAMPLES],slowest[WATCH_SLOW];
} Watch;                          /* about 18 KB, a record of the log */
void WatchStart(Watch *w, CityU16 period);
#define WatchTurn(number) (((CityU16)(number)&(WATCH_EVERY-1))==WATCH_EVERY/2)
/* Every picture: only a comparison, unless it is one of the slowest. raw: its time in any unit. */
extern CityU32 watchLeast;
Shot *WatchSlow(Watch *w, const Car *car, CityU32 number, CityU32 scene);      /* 0, or what was filled in */
Shot *WatchSample(Watch *w, const Car *car, CityU32 number, CityU32 scene, const CityU16 *phase);
#endif
