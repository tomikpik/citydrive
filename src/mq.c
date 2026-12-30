#include "mq.h"

#define SWAP(v) ((CityU16)(((CityU16)(v)>>8)|((CityU16)(v)<<8)))
#define SAVED 16
/* GE00 is not here: writing a command back would run it. */
static const CityU16 savedReg[SAVED] = {
    0x204,0x208,0x20C,0x210,0x214,0x218,0x21C,0x220,0x224,0x228,0x22C,0x230,
    0x240,0x244,0x248,0x24C
};
static CityU32 saved[SAVED];
CityU16 mqFree;
CityU8 mqFailed;
CityU32 mqBase;

CityU32 MQRead(CityU16 off)
{
    CityU16 low=MQ_R(off), high=MQ_R((CityU16)(off+2));
    return ((CityU32)SWAP(high)<<16)|SWAP(low);
}
static void Raw(CityU16 off, CityU32 v)
{
    CityU16 low=(CityU16)v, high=(CityU16)(v>>16);
    MQ_W(off,SWAP(low)); MQ_W((CityU16)(off+2),SWAP(high));
}
void MQRoom(void)
{
    CityU16 n; CityU32 i;
    for(i=0;i<200000UL;i++) {
        n=SWAP(MQ_R(CC01))&0x1F;
        if(n>=8) { mqFree=n; return; }
    }
    mqFailed=1; mqFree=16;
}
void MQWrite(CityU16 off, CityU32 v)
{
    if(!mqFree) MQRoom();
    --mqFree; Raw(off,v);
}
void MQIdle(void)
{
    CityU32 i;
    for(i=0;i<200000UL;i++)
        if(!(SWAP(MQ_R(CC01+2))&1) && (SWAP(MQ_R(CC01))&0x1F)==16) { mqFree=16; return; }
    mqFailed=1; mqFree=16;
}
void MQBegin(CityU32 base)
{
    CityU16 i;
    mqBase=base; MQIdle();
    for(i=0;i<SAVED;i++) saved[i]=MQRead(savedReg[i]);
    MQWrite(GE00,0);                      /* NOP: GE02 starts nothing */
    MQWrite(GE0A,CITY_WIDTH);
    MQWrite(GE0B,base);
    MQWrite(GE0C,0);
    MQWrite(GE00,GE_FILL);
}
void MQEnd(void)
{
    CityU16 i;
    MQWrite(GE00,0);
    MQIdle();
    for(i=0;i<SAVED;i++) MQWrite(savedReg[i],saved[i]);
    MQIdle();
}
void MQColor(CityU8 c) { MQWrite(GE12,((CityU16)c<<8)|c); }
void MQCopy(CityU16 sx, CityU16 sy, CityU16 dx, CityU16 dy, CityU16 w, CityU16 h)
{
    MQWrite(GE03,((CityU32)sy<<16)|sx);
    MQWrite(GE01,((CityU32)h<<16)|w);
    MQWrite(GE02,((CityU32)dy<<16)|dx);
}
void MQBlit(CityU32 command, CityU8 color, CityU32 from, CityU16 fromX, CityU32 to, CityU16 toX, CityU16 w)
{
    MQWrite(GE00,0); MQWrite(GE0B,0);
    MQColor(color); MQWrite(GE00,command);
    MQCopy(fromX,(CityU16)(from/CITY_WIDTH),toX,(CityU16)(to/CITY_WIDTH),w,CITY_HEIGHT);
}
CityU16 mqNew=0x1F;
void MQJoin(CityU32 from, CityU32 to) { MQBlit(GE_JOIN,mqNew,from,0,to,0,CITY_WIDTH); }
