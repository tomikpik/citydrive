#ifndef CITYDRIVE_SOUND_H
#define CITYDRIVE_SOUND_H
#include <PalmOS.h>
#include "front.h"
/* Sampled sound from the PWM unit 1 of the DragonBall VZ: 8 bits, 8096 samples a second, while the game goes on.
 * list: addresses of pieces of "bytes" bytes, then 0, then the address in the list where it begins anew. */
Boolean SoundStart(const UInt32 *list, UInt16 bytes) FRONT;
void SoundStop(void) FRONT;
/* Adds a short sound to the music: bytes with a sign. */
void SoundBang(const UInt8 *from, UInt16 bytes) FRONT;
/* Every few milliseconds: begins again if the unit has stopped. */
void SoundCheck(void) FRONT;
extern Boolean soundOn;
/* For the log: samples a second and in the slowest fifth of a second, how often it had stopped, what Palm OS had set for a tone of 1000 hertz
 * (PWMC1, PWMP1, PWMC2, PWMP2, PCR) and up to 4 changed port bytes (address, bits). */
extern UInt16 soundRate,soundLow,soundStops,soundOS[5],soundPort[4];
#endif
