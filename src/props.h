#ifndef CITYDRIVE_PROPS_H
#define CITYDRIVE_PROPS_H
#include "scene.h"
#include "front.h"
#define LIFEGUARD 8               /* others: 0 to 7 */
/* A thing at a place on the ground; number: for its colours. */
void Thing(const Edge *e, CityU16 kind, CityU16 number) FRONT;
/* What one sees from afar, see car.h. turn: 256 it lies across the view, 0 along it; far: only its shape in the haze. */
void Landmark(const Edge *e, CityU16 kind, CityI16 turn, CityU16 far) FRONT;
#endif
