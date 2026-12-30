/* Many colours: 32 instead of 16, and shadows with a real half shade. A pixel is then a state of 6 bits: 0 to 15 the
 * colours of city.h, 16 to 31 more of them (colors.h), and either | 48 in the shade, | 32 in half of it; after dark in the
 * light. Above them the kind of the colour, 2 bits, for the overdrive: 4 kinds instead of 8. The 16 colours stay as they
 * were, to compare both on the display. */
#include "cell.h"
#include "colors.h"
CityU16 streetMany;
CityU8 ManyByte(CityU16 state) { return (CityU8)(state|manyKind[state<32 ? state : state&15]); }
#define TWICE(b) ((CityU16)(((b)<<8)|(b)))
void StreetMany(CityU16 on, CityU8 *palette)
{
    CityU16 i; streetMany=on; for(i=0;i<STREET_TONES;i++) palette[i]=(CityU8)(on ? ManyByte(i) : TONE(i&15));
}
void StreetEntry(CityU16 index, CityU8 *c)
{
    CityU16 state=(CityU16)(index&63),k=(CityU16)(index&192),own=(CityU16)(state<32 ? state : state&15),level=(CityU16)(state<32 ? 0 : (state>>4)-1),i; CityI16 v;
    for(i=0;i<3;i++) {
        v=manyColor[mood][own][i];
        if(level) { CityI16 f=StreetColor(own,1,i); v=(CityI16)(level==2 ? f : (v+f)>>1); }
        if(manyKind[own]!=k) v=(CityI16)(v+(v-manyMean[mood][level][k>>6][i])*3/2);
        c[i]=(CityU8)(v<0 ? 0 : v>255 ? 255 : v);
    }
}
static CityU16 sky[9];            /* its shades, from the top, as the chip takes them */
/* The mixed colours of scene.h as the chip takes them: nearly all are one colour now. */
void ManyTints(void)
{
    CityU16 i; for(i=0;i<9;i++) { CityU8 a=ManyByte(manySky[mood][i]); sky[i]=TWICE(a); }
    for(i=16;i<COLORS;i++) { CityU8 a=ManyByte(manyTint[mood][i-16][0]),b=ManyByte(manyTint[mood][i-16][1]); tint[i].fore=TWICE(a); tint[i].back=TWICE(b); }
}
/* A band of the sky, 0 to 7 from the top, as the colour COLORS; returns the rows of its pattern. */
const CityU16 *ManySky(CityU16 i)
{
    tint[COLORS].fore=sky[i]; tint[COLORS].back=sky[i+1]; return manyRows;
}
CityU16 ManyGrain(CityU16 color) { CityU8 a=ManyByte(manyGrain[mood][color]); return TWICE(a); }
static CityU8 *Take(CityU8 *to, const CityU8 *from, CityU16 n) { for(;n;n--) *to++=ManyByte(*from++); return to; }
/* The colours 2 and up of the pictures in photo.c. */
void ManyPaint(CityU8 *to, CityU16 what, CityU16 paint, CityU16 brakes)
{
    if(what==MANY_CAR) { to=Take(to,manyCoat[mood][paint],11); Take(to,manyRest[mood][0],13); if(brakes) to[11]=ManyByte(LIGHT); }
    else if(what==MANY_SHADE) { to=Take(to,manyCloth[mood][paint],4); to=Take(to,manyWhite[mood][0],4); to[0]=ManyByte(SHADE); to[1]=ManyByte(STONE2); to[5]=ManyByte((CityU16)(mood==STREET_NIGHT ? STONE2 : PAVE)); }
    else {
        to=Take(to,manySkin[mood][(paint>>1)%3],3); to=Take(to,manyShirt[mood][paint&7],4); to=Take(to,manyTrousers[mood][((paint>>2)+paint)&3],3); to=Take(to,manyHair[mood][(paint>>2)%3],2);
        to[0]=ManyByte((CityU16)(mood==STREET_NIGHT ? PAVE : LIGHT)); to[1]=ManyByte(SHADE);
    }
}
