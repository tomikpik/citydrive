/* In the second part of the program (front.h): it runs only at the start. No tables in its functions. */
#include "art.h"
#define Set(c) MQWrite(GE12,((CityU16)(c)<<8)|(c))
#define Back(c) MQWrite(GE13,((CityU16)(c)<<8)|(c))
#define Box(x,y,w,h,phase) do { MQWrite(GE01,((CityU32)(h)<<16)|(w)); MQWrite(GE02,((CityU32)(y)<<16)|(x)|(phase)); } while(0)
static void Clear(volatile CityU8 *p) FRONT;
static CityU16 Same(volatile CityU8 *p, const CityU8 *line, CityU16 ox, CityU16 oy, CityU8 other) FRONT;
static CityU16 Lines(volatile CityU8 *p, CityU32 offset) FRONT;
static void Put(CityU8 *to, CityU16 w, CityU16 h, CityU16 from, const CityU8 (*ramp)[2], const CityU8 *palette) FRONT;
#define PHASE(x,y) (((CityU32)((y)&7)<<29)|((CityU32)((x)&7)<<13))
static void Clear(volatile CityU8 *p) { CityU16 i; for(i=0;i<160*32U;i++) p[i]=0x11; }
/* A rectangle at 3,2 of 11 by 9 with the pattern shifted by ox, oy? else: what lies outside it. */
static CityU16 Same(volatile CityU8 *p, const CityU8 *line, CityU16 ox, CityU16 oy, CityU8 other)
{
    CityU16 x,y; CityU8 want;
    for(y=0;y<14;y++) for(x=0;x<20;x++) {
        want=0x11;
        if(x>=3 && x<14 && y>=2 && y<11) want=(CityU8)((line[(y+oy)&7]>>(7-((x+ox)&7)))&1 ? 0x22 : other);
        if(p[y*160+x]!=want) return 0;
    }
    return 1;
}
CityU16 artLines[6];
void ArtLine(CityU16 x, CityU16 y, CityU16 major, CityU16 minor, CityU16 quadrant)
{
    MQWrite(GE03,((CityU32)minor<<16)|y); MQWrite(GE01,((CityU32)LINE_LENGTH(major)<<16)|LINE_ERROR(major));
    MQWrite(GE02,((CityU32)LINE_MAJOR(major,quadrant)<<16)|x);
}
/* A fan of eight lines around 20,20, each alone in the page. All pixels must lie within
 * one of the exact line, one for each step; the last may be missing or one too many.
 * Then two that leave the clipping rectangle 0..159, 0..39 to the right and below. */
/* Each of the ten lines is tried on its own: a bit for every one that comes out right. */
CityU16 artGood; ArtBad artBad[ART_BAD];
static const CityI8 to[10][2]={{13,5},{5,13},{-5,13},{-13,5},{-13,-5},{-5,-13},{5,-13},{13,-5},{40,20},{6,24}};
static CityU16 Lines(volatile CityU8 *p, CityU32 offset)
{
    CityU16 n,i,j,count,good=0,right,x0,y0,major,minor,a,b,listed=0; CityI16 dx,dy,x,y,e; volatile CityU8 *q; ArtBad *bad;
    for(n=0;n<ART_BAD;n++) artBad[n].count=0xFFFF;
    for(n=0;n<10 && !mqFailed;n++) {
        for(i=0;i<160*48U;i++) p[i]=0x11;
        x0=n<8 ? 20 : n==8 ? 150 : 40; y0=n<8 ? 20 : n==8 ? 10 : 30; dx=to[n][0]; dy=to[n][1];
        a=(CityU16)(dx<0 ? -dx : dx); b=(CityU16)(dy<0 ? -dy : dy); major=a>b ? a : b; minor=a>b ? b : a;
        i=n<8 ? n : n==8 ? 0 : 1;
        MQBegin(offset); MQWrite(GE05,0); MQWrite(GE06,((CityU32)39<<16)|159); MQColor(0x22); MQWrite(GE00,GE_LINE);
        ArtLine(x0,y0,major,minor,i); MQWrite(GE00,0); MQEnd();
        if(n==0) for(j=0,q=p+20*160U+20;j<6;j++,q+=160) for(artLines[j]=i=0;i<16;i++) artLines[j]=(CityU16)((artLines[j]<<1)|(q[i]==0x22));
        bad=&artBad[listed<ART_BAD ? listed : ART_BAD-1];
        for(i=0,count=0,right=1,q=p;i<160*48U;i++,q++) {
            if(*q==0x11) continue;
            if(*q!=0x22) right=0;
            x=(CityI16)(i%160)-(CityI16)x0; y=(CityI16)(i/160)-(CityI16)y0;
            if(listed<ART_BAD && count<ART_DOTS) { bad->x[count]=(CityU8)(i%160); bad->y[count]=(CityU8)(i/160); }
            count++;
            if(n>=8 && (y+(CityI16)y0>39 || x<0)) right=0;                       /* not cut off */
            e=(CityI16)(x*dy-y*dx); if(e>(CityI16)major || e<-(CityI16)major) right=0;      /* one pixel beside it */
            e=(CityI16)(a>b ? (dx<0 ? -x : x) : (dy<0 ? -y : y)); if(e<0 || e>(CityI16)major+1) right=0;
        }
        i=n<8 ? (CityU16)(major+1) : 10; if(count+1<i || count>i+1) right=0;
        if(right) good|=(CityU16)(1<<n); else if(listed<ART_BAD) { bad->line=n; bad->count=count; listed++; }
    }
    return good;
}
static const CityU8 lines[8]={0x80,0x41,0x20,0x13,0x08,0x05,0xC2,0x01};
CityU16 ArtTest(volatile CityU8 *p, CityU32 offset)
{
    CityU16 flags=0,x,y,i;
    CityU32 a=((CityU32)lines[3]<<24)|((CityU32)lines[2]<<16)|((CityU16)lines[1]<<8)|lines[0],
            b=((CityU32)lines[7]<<24)|((CityU32)lines[6]<<16)|((CityU16)lines[5]<<8)|lines[4];
    Clear(p); MQBegin(offset); MQWrite(GE10,a); MQWrite(GE11,b); Set(0x22); Back(0x33);
    MQWrite(GE00,GE_MIX); Box(3,2,11,9,0); MQEnd();
    if(Same(p,lines,0,0,0x33)) flags=ART_MIX;
    else if(Same(p,lines,5,6,0x33)) {         /* from the corner: is the offset good for x and y? */
        Clear(p); MQBegin(offset); MQWrite(GE10,a); MQWrite(GE11,b); Set(0x22); Back(0x33);
        MQWrite(GE00,GE_MIX); Box(3,2,11,9,PHASE(3,2)); MQEnd();
        if(Same(p,lines,0,0,0x33)) flags=ART_MIX|ART_ANCHOR;
    }
    if(flags) {
        Clear(p); MQBegin(offset); MQWrite(GE10,a); MQWrite(GE11,b); Set(0x22); Back(0x33);
        MQWrite(GE00,GE_DIM); Box(3,2,11,9,flags&ART_ANCHOR ? PHASE(3,2) : 0); MQEnd();
        if(Same(p,lines,0,0,0x11)) flags|=ART_DIM;
    }
    Clear(p); for(y=0;y<9;y++) for(x=0;x<11;x++) p[(y+20)*160+x+37]=(CityU8)((lines[y&7]>>(7-(x&7)))&1 ? 0x22 : ART_KEY);
    MQBegin(0); MQWrite(GE04,(ART_KEY<<8)|ART_KEY); MQWrite(GE00,GE_SPRITE);
    MQCopy(37,(CityU16)(offset/160+20),3,(CityU16)(offset/160+2),11,9); MQEnd();
    if(Same(p,lines,5,6,0x11)) flags|=ART_SPRITE;
    artGood=0; if(flags&ART_MIX) artGood=Lines(p,offset);
    if((artGood&ART_WAYS)==ART_WAYS) flags|=ART_LINE;
    for(y=0;y<20;y++) for(x=0;x<160;x++) p[y*160+x]=(CityU8)(y<2 ? x+y*31 : 0x11);
    MQBegin(0); MQWrite(GE00,GE_COPY); MQCopy(120,(CityU16)(offset/160),3,(CityU16)(offset/160+10),150,1);
    MQWrite(GE00,GE_XOR); MQCopy(120,(CityU16)(offset/160),3,(CityU16)(offset/160+15),150,1); MQEnd();
    for(x=0,y=ART_ROAD;x<160;x++) if(p[10*160+x]!=(CityU8)(x<3 || x>=153 ? 0x11 : x<43 ? x+117 : x-43+31)) y=0;
    for(x=0;x<160;x++) if(p[9*160+x]!=0x11 || p[11*160+x]!=0x11) y=0;
    flags|=y;
    for(x=0;x<160;x++) if(p[15*160+x]!=(CityU8)(p[10*160+x]^(x<3 || x>=153 ? 0 : 0x11))) y=0;
    if(y) flags|=ART_GRAIN;
    /* Can a rectangle, and a pattern with holes, set bits of what is there? */
    Clear(p); MQBegin(offset); MQWrite(GE10,a); MQWrite(GE11,b); Set(0x22); MQWrite(GE00,GE_SHADE); Box(3,2,11,9,0); MQEnd();
    for(x=1,y=0;y<14;y++) for(i=0;i<20;i++) if(p[y*160+i]!=(CityU8)(i>=3 && i<14 && y>=2 && y<11 ? 0x33 : 0x11)) x=0;
    if(x) flags|=ART_SHADE;
    if(flags&ART_DIM) {
        Clear(p); MQBegin(offset); MQWrite(GE10,a); MQWrite(GE11,b); Set(0x22); MQWrite(GE00,GE_SOFT); Box(3,2,11,9,flags&ART_ANCHOR ? PHASE(3,2) : 0); MQEnd();
        for(x=1,y=0;y<14;y++) for(i=0;i<20;i++) if(p[y*160+i]!=(CityU8)(i>=3 && i<14 && y>=2 && y<11 && ((lines[y&7]>>(7-(i&7)))&1) ? 0x33 : 0x11)) x=0;
        if(x) flags|=ART_SOFT;
    }
    return mqFailed ? 0 : flags;
}

const CityU8 *artCrowns,*artGround;
/* ---- clouds ---- made here from round blobs with light from the upper left */
typedef struct { CityI8 x,y,r; } Blob;
static CityU8 master[CLOUD_W*CLOUD_H];          /* brightness 1 to 9, 0 outside */
static void Blobs(const Blob *b, CityU16 n, CityU16 w, CityU16 h) FRONT;
static void Blobs(const Blob *b, CityU16 n, CityU16 w, CityU16 h)
{
    CityU16 x,y,i; CityU8 *m=master; CityI16 dx,dy,r,l,k;
    for(y=0;y<h;y++) for(x=0;x<w;x++,m++) {
        *m=0;
        for(i=n;i--;) {                       /* the last one is in front */
            dy=(CityI16)(y-b[i].y); r=b[i].r; if(dy>r || dy<-r) continue;
            dx=(CityI16)(x-b[i].x); if(dx>r || dx<-r) continue;
            k=3;
            if(dx*dx+dy*dy>r*r-k*(r>>1)+r) continue;
            l=(CityI16)(5-(dx*3+dy*5)/r); if(y+3>h) l=2;
            *m=(CityU8)(l<1 ? 1 : l>9 ? 9 : l); break;
        }
    }
}
void ArtRoad(CityU8 *bits, const CityU8 *palette, CityU16 grain)
{
    CityU8 color[4]; const CityU8 *p=artGround; CityU16 i,j,v;
    color[0]=color[3]=grain ? 0 : palette[ROAD]; color[1]=grain ? palette[ROAD]^palette[SHADE] : palette[SHADE]; color[2]=grain ? palette[ROAD]^palette[STONE2] : palette[PAVE];
    for(i=0;i<(ROAD_LINES*ROAD_ZONES+1)*(CITY_WIDTH/4);i++) { v=p ? *p++ : 0; for(j=0;j<4;j++,v<<=2) *bits++=color[(v>>6)&3]; }
}
/* Two colours for every brightness, mixed as on a chess board. */
static const CityU8 vapour[10][2]={{0,0},{HAZE,HAZE},{HAZE,HAZE},{HAZE,HAZE},{HAZE,LIGHT},{HAZE,LIGHT},{LIGHT,LIGHT},{LIGHT,LIGHT},{LIGHT,LIGHT},{LIGHT,LIGHT}};
static void Put(CityU8 *to, CityU16 w, CityU16 h, CityU16 from, const CityU8 (*ramp)[2], const CityU8 *palette)
{
    CityU16 x,y,at,step=(CityU16)((from<<8)/w); const CityU8 *m; CityU8 v;
    for(y=0;y<h;y++,to+=160) {
        m=master+((CityU16)(y*step+(step>>1))>>8)*from;
        for(x=0,at=(CityU16)(step>>1);x<w;x++,at=(CityU16)(at+step)) {
            v=m[at>>8]; to[x]=v ? palette[ramp[v][(x^y)&1]] : ART_KEY;
        }
    }
}
/* With many colours: one more between them (21), green ones, the haze over the far shore. See models/colors.py. */
static const CityU8 mist[10][2]={{0,0},{HAZE,HAZE},{HAZE,HAZE},{HAZE,21},{21,21},{21,21},{21,LIGHT},{LIGHT,LIGHT},{LIGHT,LIGHT},{LIGHT,LIGHT}};
static const CityU8 leaves[8]={0,DARK,LEAF,25,GRASS,STONE,BRICK2,STONE2};
static const CityU8 leaf[8]={0,DARK,LEAF,LEAF,GRASS,STONE,BRICK2,STONE2};
static const Blob puff[2][5]={ {{9,12,7},{40,12,7},{17,9,8},{33,9,8},{25,8,8}},{{7,13,5},{43,13,5},{15,11,6},{36,10,7},{26,9,8}} };
/* The far shore: trees and, paler, the towers of other towns. Heights of 4 columns. */
static const CityU8 hill[48]={1,2,2,1,2,2,3,2,2,1,2,2,3,2,2,2,3,2,2,1,2,1,1,2,2,3,2,2,1,1,2,2,1,2,2,3,3,2,2,2,1,2,2,1,2,2,1,1},
    town[48]={0,0,0,0,0,0,0,0,0,0,0,0,0,6,6,9,0,7,7,5,11,11,6,8,0,0,0,0,0,0,0,0,0,0,0,0,0,7,5,8,8,6,10,5,7,7,0,0};
/* Where ArtTree (near.c) finds them: four shelves in a page of 160 x 160. */
void ArtPage(CityU8 *bits, CityU16 kind, const CityU8 *palette)
{
    const CityU8 *p=artCrowns,*green=streetMany ? leaves : leaf;
    CityU16 i,x,y;
    /* The crowns: rows of runs as in photo.c, 18 sizes of the leafy tree, then of the palm. */
    if(p) for(i=0;i<2*ART_SIZES;i++) {
        CityU16 s=(CityU16)ArtWidth(i%ART_SIZES),n,k; CityU8 *to=bits+ArtTree((CityU16)(i%ART_SIZES)).y*160U+ArtTree((CityU16)(i%ART_SIZES)).x;
        if((i>=ART_SIZES)!=(kind!=0)) { for(y=0;y<s;y++) p+=*p+1; continue; }
        for(y=0;y<s;y++,to+=160) {
            for(x=0,n=*p++;n;n--,p++) for(k=(CityU16)((*p>>4)+1);k;k--) { to[x]=(*p&15) ? palette[green[*p&15]] : ART_KEY; x++; }
            while(x<s) to[x++]=ART_KEY;
        }
    }
    if(kind) for(y=0;y<HILL_H;y++) for(x=0;x<2*HILL_W;x++) {
        CityU16 up=(CityU16)(HILL_H-y); CityU8 v=0,odd=(CityU8)((x^y)&1); i=x>>2;
        if(streetMany) v=(CityU8)(up<=hill[i] || (up<=town[i] && (x&3)==3) ? 29 : up<=town[i] ? 24 : 0);
        else if(up<=hill[i]) v=odd ? GLASS : HAZE; else if(up<=town[i]) v=odd && (y&1) ? GLASS : HAZE;
        if(!streetMany && up<=town[i] && up>hill[i] && (x&3)==3) v=GLASS;
        bits[(HILL_Y+y+(x>=HILL_W ? HILL_H : 0))*160U+HILL_X+(x>=HILL_W ? x-HILL_W : x)]=v ? palette[v] : ART_KEY;
    }
    if(!kind) for(i=0;i<2;i++) { Blobs(puff[i],5,CLOUD_W,CLOUD_H); Put(bits+CLOUD_Y*160U+CLOUD_X+i*(CLOUD_W+1),CLOUD_W,CLOUD_H,CLOUD_W,streetMany ? mist : vapour,palette); }
}
