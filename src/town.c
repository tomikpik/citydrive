/* The plan of the town, see tests/make_map.py. */
#include "car.h"
static const CityI16 sine[64]={
    0,25,50,74,98,121,142,162,181,198,213,226,237,245,251,255,
    256,255,251,245,237,226,213,198,181,162,142,121,98,74,50,25,
    0,-25,-50,-74,-98,-121,-142,-162,-181,-198,-213,-226,-237,-245,-251,-255,
    -256,-255,-251,-245,-237,-226,-213,-198,-181,-162,-142,-121,-98,-74,-50,-25
};
CityI16 CitySine(CityU16 angle)
{
    CityU16 i=(CityU16)((angle>>4)&63),f=(CityU16)(angle&15);
    return (CityI16)((sine[i]*(CityI16)(16-f)+sine[(i+1)&63]*(CityI16)f)/16);
}
#ifdef CITY_PALM
const CityU8 *cityTown;           /* a resource of the program, see main.c: the code is long enough without it */
#else
#include "map.h"
const CityU8 *cityTown=town;
#endif
const CityU8 *CityBlock(CityI16 column, CityI16 row) { return cityTown+(((CityU16)(row&31)<<5|(column&31))<<1); }
/* The numbers are those of LOTS in tests/make_map.py. */
Lot cityPlan[38]={
    {WATER,0,0,0},{BEACH,0,0,0},{PARK,0,0,0},{GREEN,0,0,0},
    {HOUSE,14,0,WALL_CREAM},{HOUSE,14,0,WALL_ROSE},{HOUSE,14,0,WALL_STONE},{HOUSE,15,0,WALL_SKY},
    {FLATS,46,0,WALL_ROSE},{FLATS,32,0,WALL_CREAM},{FLATS,60,0,WALL_SKY},{FLATS,46,0,WALL_SAGE},
    {FLATS,32,0,WALL_BRICK},{OFFICE,71,43,WALL_CREAM},{FLATS,46,0,WALL_STONE},{FLATS,32,0,WALL_ROSE},
    {FLATS,60,0,WALL_BRICK},{FLATS,46,0,WALL_CREAM},{FLATS,74,0,WALL_ROSE},{FLATS,32,0,WALL_SAGE},{OFFICE,71,43,WALL_CONCRETE},{FLATS,46,0,WALL_STONE},
    {OFFICE,85,43,WALL_STONE},{OFFICE,85,57,WALL_BRICK},{OFFICE,113,57,WALL_CREAM},{OFFICE,71,43,WALL_SKY},
    {TOWER,107,22,WALL_GLASS},{TOWER,121,22,WALL_NAVY},{TOWER,79,22,WALL_GLASS},{TOWER,135,22,WALL_GLASS},
    {SHED,22,0,WALL_CONCRETE},{SHED,28,0,WALL_BRICK},{SHED,18,0,WALL_SKY},
    {BEACH,82,1,LIGHTHOUSE},{GREEN,86,1,CRANE},{GREEN,72,0,WATER_TOWER},{GREEN,92,0,WHEEL},{TOWER,177,22,WALL_NAVY}
};
const Lot *CityLot(CityI16 column, CityI16 row) { return BlockLot(CityBlock(column,row)); }
/* 0 to 256: how far a place (1/256 units from the middle of its block) is from one crossing to the next. */
static CityI16 Part(CityI32 v)
{
    CityI16 d=(CityI16)((v>>8)+LOT); if(d<=0) return 0;
    return (CityI16)(d>=2*LOT ? 256 : (CityU16)(d*186)>>6);
}
CityI16 CityHeight(CityI32 x, CityI32 z)
{
    CityI16 column=(CityI16)((x+BLOCK/2*256L)>>15),row=(CityI16)((z+BLOCK/2*256L)>>15),a,b,c,d,u,v;
    a=BlockHeight(BLOCK_AT(column-1,row-1)); b=BlockHeight(BLOCK_AT(column,row-1));
    c=BlockHeight(BLOCK_AT(column,row)); d=BlockHeight(BLOCK_AT(column-1,row));
    if(a==b && b==c && c==d) return a;
    u=Part(x-column*(BLOCK*256L)); v=Part(z-row*(BLOCK*256L));
    a=(CityI16)(a+(MUL(b-a,u)>>8)); d=(CityI16)(d+(MUL(c-d,u)>>8)); return (CityI16)(a+(MUL(d-a,v)>>8));
}

/* Streets that leave the crossing north-east of a block: 1 north, 2 east, 4 south, 8 west. */
CityU16 CityWays(CityU16 column, CityU16 row)
{
    const CityU8 *b=BLOCK_AT(column,row); CityU16 w=0;
    if(BLOCK_AT(column,row+1)[0]&BLOCK_EAST) w=1;
    if(BLOCK_AT(column+1,row)[0]&BLOCK_NORTH) w|=2;
    if(b[0]&BLOCK_EAST) w|=4;
    if(b[0]&BLOCK_NORTH) w|=8;
    return w;
}
