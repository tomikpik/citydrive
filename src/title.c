#include "title.h"
#include "stickers.h"
const CityU8 *titleMenu;
static const CityU8 *Packed(CityU16 number) FRONT;
static const CityU8 *Packed(CityU16 number) { const CityU8 *p=titleMenu+(number<<1); return titleMenu+((CityU32)(((CityU16)p[0]<<8)|p[1])<<1); }
void Sticker(CityU8 *page, CityU16 number, CityI16 move, CityI16 down)
{
    const CityU8 *p=Packed(number); CityU8 *to; CityI16 x,y,n,skip,left; CityU16 rows,pieces;
    left=(CityI16)(p[0]+move); y=(CityI16)(p[1]+down); page+=(CityI32)y*CITY_WIDTH; rows=p[3]; p+=4;
    for(;rows && y<CITY_HEIGHT;rows--,y++,page+=CITY_WIDTH) for(x=left,pieces=*p++;pieces;pieces--) {
        x=(CityI16)(x+p[0]); n=(CityI16)p[1]; p+=2; skip=0;
        if(x<0) skip=(CityI16)(-x);
        to=page+x+skip; x=(CityI16)(x+n);
        if(skip>=n || x-n>=CITY_WIDTH || y<0) { p+=n; continue; }
        p+=skip; n=(CityI16)(n-skip); skip=(CityI16)(x>CITY_WIDTH ? x-CITY_WIDTH : 0); n=(CityI16)(n-skip);
        do *to++=*p++; while(--n);
        p+=skip;
    }
}
void StickerAt(CityU8 *page, CityU16 number, CityI16 x, CityI16 y)
{
    const CityU8 *p=Packed(number); x=(CityI16)(x-(p[2]>>1)-p[0]); y=(CityI16)(y-(p[3]>>1)-p[1]);
    if(x>-CITY_WIDTH && x<CITY_WIDTH && y>-CITY_HEIGHT && y<CITY_HEIGHT) Sticker(page,number,x,y);
}
void TitlePlace(Car *c)
{
    CarStart(c); c->x=3470*256L; c->z=1600*256L; c->heading=c->view=800*256L; c->back=42*16;
}
void TitlePaint(CityU8 *page, const Title *t)
{
    CityU16 i;
    if(!titleMenu) return;
    Sticker(page,MENU_LOGO,0,0); Sticker(page,(CityU16)(MENU_CAR+t->type),t->slide,0);
    if(!t->slide) Sticker(page,(CityU16)(MENU_NAME+t->type),0,0);
    Sticker(page,MENU_PREVIOUS,(CityI16)(t->pressed==TITLE_PREVIOUS ? -2 : 0),0); Sticker(page,MENU_NEXT,(CityI16)(t->pressed==TITLE_NEXT ? 2 : 0),0);
    for(i=0;i<2;i++) Sticker(page,(CityU16)(MENU_LIGHT+(i==t->mood ? 2 : 0)+i),0,0);
    Sticker(page,MENU_COLORS,0,0);
    Sticker(page,(CityU16)(MENU_SOUND+(t->sound!=0)),0,0); Sticker(page,MENU_GO,0,0); Sticker(page,MENU_CHART,0,0); Sticker(page,MENU_VERSION,0,0);
}
CityU16 TitleHit(CityI16 x, CityI16 y)
{
    if(y>=134) return (CityU16)(x<45 ? TITLE_LIGHT+(x<24 ? 0 : 1) : x<67 ? TITLE_COLORS : x<133 ? TITLE_GO : TITLE_SOUND);
    if(y>=113 && x>=130) return TITLE_MAP;
    if(y<16 && x>=126) return TITLE_OPTIONS;
    if(y>=60) return (CityU16)(x<30 ? TITLE_PREVIOUS : x>=130 ? TITLE_NEXT : TITLE_GO);
    return TITLE_NONE;
}
