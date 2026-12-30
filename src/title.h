#ifndef CITYDRIVE_TITLE_H
#define CITYDRIVE_TITLE_H
#include "car.h"
#include "front.h"
/* The menu: the town at a place with a view, and over it the stickers made by models/menu.py. They
 * are put by the CPU into a finished picture, as bytes of it: one resource for 16 colours, one for 32. */
extern const CityU8 *titleMenu;   /* the resource 'menu' */
typedef struct { CityU16 type,mood,sound; CityI16 slide; CityU16 pressed; } Title;       /* slide: the car comes from the side, pixels */
/* The place for the picture behind it. */
void TitlePlace(Car *c) FRONT;
/* A sticker, moved by so many pixels and cut off at the edges; or with its middle at x, y. */
void Sticker(CityU8 *page, CityU16 number, CityI16 move, CityI16 down) FRONT;
void StickerAt(CityU8 *page, CityU16 number, CityI16 x, CityI16 y) FRONT;
void TitlePaint(CityU8 *page, const Title *t) FRONT;
/* What lies below the pen; TITLE_LIGHT and one more are the lights. */
enum { TITLE_NONE, TITLE_GO, TITLE_NEXT, TITLE_PREVIOUS, TITLE_SOUND, TITLE_OPTIONS, TITLE_MAP, TITLE_COLORS, TITLE_LIGHT };
CityU16 TitleHit(CityI16 x, CityI16 y) FRONT;
#endif
