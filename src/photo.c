/* Cars, people and sunshades as pictures. They were painted on a computer from 3D models (models/cars.py, people.py) from
 * all sides and in many sizes. Here one is laid into spare video memory with the colours of its paint or
 * clothes, cars also made a little smaller, and the chip puts it on the picture. */
#include "cell.h"
#include "mq.h"

const CityU8 *streetPhoto[2*CAR_TYPES],*streetFolk[STREET_FOLK];         /* the resources, 0 = none */
static CityU8 *video; static CityU16 keepRow;
/* Order of the pictures in a resource: the own car, 0 to 60 in steps of 4 (1024 a turn), then for every
 * distance half a turn in steps of 16 or 32. */
#define OWN 16
#define SIZES 6
static const CityU8 distance[SIZES]={40,52,68,88,115,150},start[SIZES]={OWN,OWN+33,OWN+66,OWN+83,OWN+100,OWN+117};
#define FINE 2                    /* so many with steps of 16 */
/* A picture may lie in the second resource of the car. */
static const CityU8 *At(CityU16 type, CityI32 place) { return place<65536L ? streetPhoto[type]+place : streetPhoto[CAR_TYPES+type]+(place-65536L); }
#ifdef CITY_PALM
#define INDEX(p,i) (((const CityI32 *)(p))[i])
#else
#define INDEX(p,i) ((CityI32)(p)[(i)*4]<<24|(CityI32)(p)[(i)*4+1]<<16|(CityI32)(p)[(i)*4+2]<<8|(p)[(i)*4+3])
#endif
/* The spare memory: two places for the own car, below them shelves for the others. What is
 * there is used again while it fits. */
#define ROWS ((CityI16)(STREET_KEEP/CITY_WIDTH))
#define OWN_W (CITY_WIDTH/2)
#define OWN_H 66
#define KEPT 28
typedef struct { CityU16 key[7]; CityU8 x,y,w,h,late,whole; } Kept;       /* late: pictures shown in its place of late */
#define HASTE 700                 /* pixels */
CityU16 streetHaste; static CityU16 painted; void Painted(void) { painted=0; }
static Kept kept[KEPT]; static CityU16 count,turn; static CityI16 shelfX,shelfY,shelfH;
void ForgetCars(void)
{
    CityU16 i; for(i=0;i<2;i++) kept[i].w=0;
    count=2; shelfX=shelfH=0; shelfY=OWN_H;
}
void KeepCars(CityU32 page, CityU8 *screen)
{
    keepRow=0; video=screen; if(page!=0xFFFFFFFFUL) keepRow=(CityU16)(page/CITY_WIDTH);
    ForgetCars();
}
/* Colours 2 to 6 of every paint, from its shadows to a gleam; the others are the same for all. */
static const CityU8 coat[8][5]={ {BRICK2,RED,BRICK,HAZE,LIGHT},{STONE2,PAVE,STONE,LIGHT,LIGHT},{STONE2,STONE,LIGHT,LIGHT,LIGHT},{GLASS2,GLASS2,GLASS,STONE,LIGHT},
    {LEAF,LEAF,GRASS,STONE,LIGHT},{BRICK2,BRICK,HAZE,STONE,LIGHT},{DARK,GLASS2,SKY,HAZE,LIGHT},{DARK,SHADE,STONE2,HAZE,LIGHT} };
/* The same for clothes, skin and hair, and the cloth of the sunshades. The first ones are those of the player. */
static const CityU8 shirt[8][4]={ {GLASS2,GLASS2,GLASS,STONE},{BRICK2,RED,BRICK,STONE},{STONE2,PAVE,STONE,LIGHT},{BRICK2,BRICK,HAZE,LIGHT},{GLASS2,SKY,SKY,HAZE},{LEAF,LEAF,GRASS,STONE},{STONE2,STONE,LIGHT,LIGHT},{DARK,SHADE,GLASS2,SKY} },
    trousers[4][3]={ {STONE2,STONE,LIGHT},{SHADE,GLASS2,GLASS},{DARK,SHADE,STONE2},{BRICK2,RED,BRICK} },skin[3][3]={ {BRICK2,PAVE,STONE},{SHADE,BRICK2,STONE2},{STONE2,HAZE,LIGHT} },hair[3][2]={ {SHADE,BRICK2},{BRICK2,PAVE},{STONE2,STONE} },
    cloth[4][4]={ {BRICK2,RED,BRICK,HAZE},{GLASS2,GLASS2,GLASS,GLASS},{RED,BRICK,HAZE,HAZE},{GLASS2,SKY,SKY,SKY} };
#define HUE(c) ((CityU8)tint[c].fore)
static CityU8 colors[32]; static CityU16 mixed=0xFFFF;
/* Colours of some brightness, after dark all a step darker. */
static void Ramp(CityU16 at, const CityU8 *from, CityU16 n)
{
    CityU16 i,night=(CityU16)(mood==STREET_NIGHT); for(i=0;i<n;i++) colors[at+i]=HUE(night ? i ? from[i-1] : DARK : from[i]);
}
/* look: 0 to 3 what it is (0 to 6 a car, IS_FOLK three kinds of people, IS_PLAYER, IS_SHADE), 4 to 7 its paint or clothes, 8 mirrored, 9 brakes, 11 lying. */
#define IS_FOLK 8
#define IS_PLAYER 11
#define IS_SHADE 12
#define MIRROR 256
#define BRAKES 512
#define LIES 2048
static void Mix(CityU16 look)
{
    /* The pictures have 11 steps of paint, 16 colours have 5: the finer ones are joined. */
    static const CityU8 step[11]={0,0,1,1,1,2,2,2,3,3,4},rest[13]={SHADE,STONE2,STONE2,PAVE,PAVE,LIGHT,GLASS2,GLASS2,GLASS,GLASS,HAZE,RED,LIGHT}; CityU16 i,paint=(CityU16)((look>>4)&15),what=(CityU16)(look&15),night=(CityU16)(mood==STREET_NIGHT);
    look=(CityU16)((look&~MIRROR)|(night<<12)|(streetMany<<13)); if(look==mixed) return;
    mixed=look; colors[0]=ART_KEY; colors[1]=HUE(DARK);
    if(streetMany) { ManyPaint(colors+2,(CityU16)(what<IS_FOLK ? MANY_CAR : what==IS_SHADE ? MANY_SHADE : MANY_FOLK),paint,(CityU16)(look&BRAKES)); return; }
    if(what<IS_FOLK) {
        CityU8 five[5]; for(i=0;i<5;i++) five[i]=(CityU8)(night ? i ? coat[paint][i-1] : DARK : coat[paint][i]);
        for(i=0;i<11;i++) colors[2+i]=HUE(five[step[i]]);
        for(i=0;i<13;i++) colors[13+i]=HUE(rest[i]);
        if(night) colors[18]=HUE(PAVE);         /* no gleaming chrome */
        if(look&BRAKES) colors[24]=HUE(LIGHT);
    } else if(what==IS_SHADE) {
        static const CityU8 white[4]={STONE2,PAVE,STONE,LIGHT};
        Ramp(2,cloth[paint],4); Ramp(6,white,4); colors[10]=HUE(SHADE); colors[11]=HUE(STONE2); colors[15]=HUE(night ? STONE2 : PAVE);
    } else {
        Ramp(2,skin[(paint>>1)%3],3); Ramp(5,shirt[paint&7],4); Ramp(9,trousers[((paint>>2)+paint)&3],3); Ramp(12,hair[(paint>>2)%3],2); colors[14]=HUE(night ? PAVE : LIGHT); colors[15]=HUE(SHADE);
    }
}
/* Where the columns of a picture begin: cut[0] to cut[w]. */
static CityI16 cut[162];
#ifdef CITY_PALM
/* One row: n runs from p, to the bytes from "to" on; what is left up to "wide" gets the colour 0. */
void StreetRun(const CityU8 *p, CityU16 n, CityU8 *to, const CityI16 *cut, const CityU8 *colors, CityI16 wide);
void StreetRunBack(const CityU8 *p, CityU16 n, CityU8 *to, const CityI16 *cut, const CityU8 *colors, CityI16 wide);
__asm__("
    .text
    .even
    .globl StreetRun
StreetRun:
    moveml %d3-%d5/%a2-%a3,%sp@-
    lea    %sp@(24),%a0
    moveal %a0@+,%a1
    movew  %a0@+,%d0
    movel  %a0@+,%d4
    moveal %a0@+,%a2
    moveal %a0@+,%a3
    movew  %a0@,%d5
    moveal %d4,%a0
    movew  %a2@,%d4
    bras   Rn_next
Rn_loop:
    moveq  #0,%d1
    moveb  %a1@+,%d1
    moveq  #31,%d2
    andw   %d1,%d2
    moveb  %a3@(0,%d2:w),%d3
    subw   %d2,%d1
    lsrw   #4,%d1
    lea    %a2@(2,%d1:w),%a2
    movew  %a2@,%d1
    subw   %d4,%d1
    bles   Rn_next
    addw   %d1,%d4
    subqw  #1,%d1
Rn_fill:
    moveb  %d3,%a0@+
    dbra   %d1,Rn_fill
Rn_next:
    dbra   %d0,Rn_loop
    moveb  %a3@,%d3
    subw   %d4,%d5
    bras   Rn_last
Rn_rest:
    moveb  %d3,%a0@+
Rn_last:
    dbra   %d5,Rn_rest
    moveml %sp@+,%d3-%d5/%a2-%a3
    rts
    .globl StreetRunBack
StreetRunBack:
    moveml %d3-%d5/%a2-%a3,%sp@-
    lea    %sp@(24),%a0
    moveal %a0@+,%a1
    movew  %a0@+,%d0
    movel  %a0@+,%d5
    moveal %a0@+,%a2
    moveal %a0@+,%a3
    moveal %d5,%a0
    movew  %a2@,%d4
    addaw  %d4,%a0
    bras   Rb_next
Rb_loop:
    moveq  #0,%d1
    moveb  %a1@+,%d1
    moveq  #31,%d2
    andw   %d1,%d2
    moveb  %a3@(0,%d2:w),%d3
    subw   %d2,%d1
    lsrw   #4,%d1
    lea    %a2@(2,%d1:w),%a2
    movew  %d4,%d1
    subw   %a2@,%d1
    bles   Rb_next
    subw   %d1,%d4
    subqw  #1,%d1
Rb_fill:
    moveb  %d3,%a0@-
    dbra   %d1,Rb_fill
Rb_next:
    dbra   %d0,Rb_loop
    moveb  %a3@,%d3
    bras   Rb_last
Rb_rest:
    moveb  %d3,%a0@-
Rb_last:
    dbra   %d4,Rb_rest
    moveml %sp@+,%d3-%d5/%a2-%a3
    rts
");
#else
static void StreetRun(const CityU8 *p, CityU16 n, CityU8 *to, const CityI16 *at, const CityU8 *c, CityI16 wide)
{
    CityI16 x=*at; for(;n;n--,p++) { at+=(*p>>5)+1; while(x<*at) { to[x-0]=c[*p&31]; x++; } }
    while(x<wide) to[x++]=c[0];
}
static void StreetRunBack(const CityU8 *p, CityU16 n, CityU8 *to, const CityI16 *at, const CityU8 *c, CityI16 wide)
{
    CityI16 x=*at; (void)wide; for(;n;n--,p++) { at+=(*p>>5)+1; while(x>*at) to[--x]=c[*p&31]; }
    while(x>0) to[--x]=c[0];
}
#endif
/* A place of w x h; the chip has to be ready with what it copies from there. */
static Kept *Place(CityI16 w, CityI16 h, CityU16 own)
{
    Kept *k;
    if(own && w<=OWN_W && h<=OWN_H) { turn^=1; k=&kept[turn]; k->x=(CityU8)(turn ? OWN_W : 0); k->y=0; }
    else {
        if(h>ROWS-OWN_H) return 0;
        if(shelfX+w>CITY_WIDTH) { shelfX=0; shelfY=(CityI16)(shelfY+shelfH); shelfH=0; }
        if(count==KEPT || shelfY+h>ROWS) { MQIdle(); count=2; shelfX=shelfH=0; shelfY=OWN_H; }
        k=&kept[count++]; k->x=(CityU8)shelfX; k->y=(CityU8)shelfY; shelfX=(CityI16)(shelfX+w); if(h>shelfH) shelfH=h;
    }
    k->w=(CityU8)w; k->h=(CityU8)h; return k;
}
/* The angle from which the car is seen, not that to the camera: it matters at the sides of the picture. */
static CityU16 Bearing(CityI32 x, CityI32 z)
{
    CityI16 r=DIV(x*128,(CityI16)(z>>1)); return (CityU16)DIV(MUL(163,r),(CityI16)(256+(MUL(MUL(r,r)>>8,72)>>8)));     /* x/z / (1 + 0.28 x/z x/z) */
}
/* Puts the packed picture p down, x, y: the ground below its middle. f: its size, step: the way in it for one row, both times 256. */
static CityU16 Paste(CityI16 x, CityI16 y, const CityU8 *p, CityU16 look, CityU16 f, CityU16 step, CityU16 own)
{
    Kept *k,*like=0; CityU16 i,now,high=p[3],key[7]; CityI16 w=p[2],h,x0=(CityI16)(CityI8)p[0],left,top,rows,cols,row,skip;
    if(look&MIRROR) x0=(CityI16)(-x0-w);
    if(f==256) { left=(CityI16)(x+x0); cols=w; top=(CityI16)(y+(CityI8)p[1]); rows=(CityI16)high; }
    else {
        left=(CityI16)(x+(MUL(x0,f)>>8)); cols=(CityI16)(MUL(w,f)>>8);
        top=(CityI16)(y+(MUL((CityI16)(CityI8)p[1],f)>>8)); rows=(CityI16)(MUL(high,f)>>8);
    }
    if(!cols || !rows || left>=CITY_WIDTH || left+cols<=0 || top>=CITY_HEIGHT || top+rows<=0) return 1;
    x=left<0 ? 0 : left; w=(CityI16)(left+cols>CITY_WIDTH ? CITY_WIDTH-x : left+cols-x);
    skip=(CityI16)(top<0 ? -top : 0); h=(CityI16)(top+rows>CITY_HEIGHT ? CITY_HEIGHT-top-skip : rows-skip);
    key[0]=(CityU16)(unsigned long)p; key[1]=look; key[2]=f; key[3]=(CityU16)(x-left); key[4]=(CityU16)skip; key[5]=(CityU16)w; key[6]=(CityU16)h;
    for(i=0,k=kept;i<count;i++,k++) if(k->key[0]==key[0] && k->w && k->key[1]==key[1] && k->key[2]==key[2] && k->key[3]==key[3] && k->key[4]==key[4] && k->key[5]==key[5] && k->key[6]==key[6]) break;
    if(i==count) {
        CityU8 *to; CityU16 a; CityU32 at_;
        /* Once enough was painted for this picture, a car nearly as large will do, three times at most. */
        if(streetHaste && painted>HASTE && !own && w==cols && h==rows && w>12) for(i=2,k=kept+2;i<count;i++,k++) {
            CityI16 d=(CityI16)(k->w-w),e=(CityI16)(k->h-h),t=(CityI16)(2+(w>>3)); if(k->key[1]==look && !k->key[3] && !k->key[4] && k->late<3 && k->whole && d<=t && d>=-t && e<=t && e>=-t) like=k;
        }
        if(like) { like->late++; Sprite(2,like->x,like->y,(CityI16)(x+((w-(CityI16)like->w)>>1)),(CityI16)(top+h-(CityI16)like->h),like->w,like->h); return 1; }
        k=Place(w,h,own); if(!k) return 0;
        for(i=0;i<7;i++) k->key[i]=key[i];
        k->late=0; k->whole=(CityU8)(w==cols && h==rows); painted=(CityU16)(painted+w*h);
        Mix(look);
        /* The columns, cut off at the sides of the picture. */
        { CityI16 c,shift=(CityI16)(look&MIRROR ? left+cols-x : left-x),n=p[2]; CityU32 q=0; CityI16 *t=cut;
          for(i=0;(CityI16)i<=n;i++,q+=f) { c=(CityI16)(q>>8); c=(CityI16)(look&MIRROR ? shift-c : shift+c); *t++=c<0 ? 0 : c>w ? w : c; }
          if(look&MIRROR) cut[n]=0; else cut[n]=w; }
        p+=4; at_=(CityU32)(CityU16)skip*step+(step>>1); row=0; to=video+(CityU32)(CityU16)(keepRow+k->y)*CITY_WIDTH+k->x;
        for(a=(CityU16)h;a;a--,at_+=step,to+=CITY_WIDTH) {
            now=(CityU16)(at_>>8); if(now>=high) now=(CityU16)(high-1);
            while(row<(CityI16)now) { p+=*p+1; row++; }
            if(look&MIRROR) StreetRunBack(p+1,*p,to,cut,colors,w); else StreetRun(p+1,*p,to,cut,colors,w);
        }
        streetMade++;
    }
    Sprite(2,k->x,k->y,x,(CityI16)(top+skip),w,h);
    return 1;
}
#define NEAREST (16*256L)         /* cars nearer than that are left out: mostly below the picture */
/* own: at its usual place, turned by yaw, a multiple of 4 up to KEPT_TURN. down: rows lower. Returns 0 if there is no picture. */
static CityU16 Photo(const Spot *at, CityU16 yaw, CityU16 type, CityU16 paint, CityU16 brakes, CityU16 own, CityI16 down)
{
    const CityU8 *base=streetPhoto[type]; Edge e; CityU16 s,i,f=256,step=256,look=(CityU16)(type|(paint<<4)|(brakes ? BRAKES : 0));
    if(!keepRow || !base || !(soft&ART_SPRITE) || at->z<NEAREST) return 0;
    e.s=*at; Uprights(&e,1); if(!e.k) return 0;
    if(!own) yaw=(CityU16)(yaw-Bearing(at->x,at->z));
    yaw&=1023; if(yaw>512) { look|=MIRROR; yaw=(CityU16)(1024-yaw); }
    if(own) s=(CityU16)(yaw>>2);
    else {
        for(s=0;s<SIZES-1 && distance[s+1]*272L<=at->z;s++) { }             /* a little larger than painted at most */
        for(;;s++) {
            i=(CityU16)(start[s]+(s<FINE ? (yaw+8)>>4 : (yaw+16)>>5)); if(INDEX(base,i) || s==SIZES-1) break;
        }
        /* Sizes half a pixel apart: a picture serves for a while as the car comes nearer. */
        f=(CityU16)(((CityU32)distance[s]<<15)/(CityU16)(at->z>>1)); s=i;
        i=(CityU16)(INDEX(base,s) ? At(type,INDEX(base,s))[2] : 0); i=(CityU16)(i>=40 ? 2 : i>=20 ? 4 : 8); f=(CityU16)((f+i)&~(CityU16)(2*i-1)); step=(CityU16)(65536UL/f);
    }
    if(!INDEX(base,s)) return 0;
    return Paste(e.lo.x,(CityI16)(e.lo.y+down),At(type,INDEX(base,s)),look,f,step,own);
}
/* ---- people and sunshades ---- one picture for every distance, a sixth farther each time: 24 29 35, 42 50 60 72 86 103 124 149 units */
#define NEAR_SIZES 3
static CityU16 Size(CityU16 z)                /* 1/256 units */
{
    static const CityU8 to[10]={26,32,38,46,55,66,79,94,113,136}; CityU16 s; z>>=8; for(s=0;s<10 && z>=to[s];s++) { } return s;
}
/* From an angle to the camera to the one seen at column x. */
#define SEEN(yaw,x) ((CityU16)((yaw)-(CityU16)(MUL((x)-CITY_WIDTH/2,307)>>8)))
/* z: distance; yaw: direction, seen from behind 0; pose: 0 to 7. */
CityU16 Person(CityI16 x, CityI16 y, CityU16 z, CityU16 yaw, CityU16 pose, CityU16 kind, CityU16 clothes)
{
    CityU16 s=Size(z),far=(CityU16)(s>=NEAR_SIZES),look=(CityU16)((IS_FOLK+kind)|(clothes<<4)|(far<<10)),a=(CityU16)(((SEEN(yaw,x)+32)>>6)&15); const CityU8 *p=streetFolk[kind*2+far];
    if(!keepRow || !p || !(soft&ART_SPRITE) || z>=170*256U) return 0;
    if(a>8) { look|=MIRROR; a=(CityU16)(16-a); pose^=4; }
    if(far) s=(CityU16)(s-NEAR_SIZES);
    s=(CityU16)((s*9+a)*8+pose); return Paste(x,y,p+INDEX(p,s),look,256,256,0);
}
CityU16 Lying(CityI16 x, CityI16 y, CityU16 z, CityU16 yaw, CityU16 kind, CityU16 clothes)
{
    CityU16 look=(CityU16)((IS_FOLK+kind)|(clothes<<4)|LIES),a=(CityU16)(((SEEN(yaw,x)+64)>>7)&7); const CityU8 *p=streetFolk[STREET_LYING];
    if(!keepRow || !p || !(soft&ART_SPRITE) || z<16*256U || z>=170*256U) return 0;
    if(a>4) { look|=MIRROR; a=(CityU16)(8-a); }
    return Paste(x,y,p+INDEX(p,(kind*11+Size(z))*5+a),look,256,256,0);
}
/* The player; pose 8: stands. Painted for FOOT_BACK. */
CityU16 Player(const Spot *at, CityI16 yaw, CityU16 pose)
{
    Edge e; const CityU8 *p=streetFolk[STREET_PLAYER]; CityU16 f=256,step=256,look=IS_PLAYER;
    if(!keepRow || !p || !(soft&ART_SPRITE) || at->z<16*256L) return 0;
    e.s=*at; Uprights(&e,1); if(!e.k) return 0;
    if(yaw<0) { yaw=(CityI16)-yaw; look|=MIRROR; if(pose<8) pose^=4; }
    yaw=(CityI16)((yaw+8)>>4); if(yaw>6) yaw=6;
    if(at->z!=FOOT_BACK*16L) { f=(CityU16)(((CityU32)(FOOT_BACK/16)<<15)/(CityU16)(at->z>>1)); step=(CityU16)(at->z/(FOOT_BACK/16)); }
    return Paste(e.lo.x,e.lo.y,p+INDEX(p,yaw*9+(CityI16)pose),look,f,step,1);
}
CityU16 Sunshade(CityI16 x, CityI16 y, CityU16 z, CityU16 yaw, CityU16 color)
{
    CityU16 look=(CityU16)(IS_SHADE|(color<<4)),a=(CityU16)(((SEEN(yaw,x)+32)>>6)&15); const CityU8 *p=streetFolk[STREET_SHADE];
    if(!keepRow || !p || !(soft&ART_SPRITE) || z>=170*256U) return 0;
    if(a>8) { look|=MIRROR; a=(CityU16)(16-a); }
    return Paste(x,y,p+INDEX(p,Size(z)*9+a),look,256,256,0);
}
CityU16 streetMade;
void Vehicle(const Spot *at, CityU16 yaw, CityU16 type, CityU16 paint, CityU16 brakes, CityU16 own, CityI16 down)
{
    const CarType *t=streetFar.kind(type); CityI16 sine=CitySine((CityU16)(yaw&1023)),cosine=CitySine((CityU16)((yaw+256)&1023));
    static const CityU8 plain[8]={RED,HAZE,LIGHT,GLASS,LEAF,BRICK,GLASS2,DARK}; Edge e; CityI16 w,h;
    if(at->z<NEAREST) return;
    if(at->z<110*256L && at->z>=24*256L) CarShade(at,sine,cosine,t);
    if(Photo(at,yaw,type,paint,brakes,own,down)) return;
    e.s=*at; Uprights(&e,1); w=(CityI16)(1+HIGH(MUL(t->wide>>1,e.k)*2)); h=(CityI16)(1+HIGH(MUL(t->belt,e.k)*2)); down=(CityI16)(down+e.lo.y);
    Color(plain[paint&7]); Rect((CityI16)(e.lo.x-w),(CityI16)(down-h),(CityI16)(e.lo.x+w),down);
    Color(DARK); w=(CityI16)(w>>1); Rect((CityI16)(e.lo.x-w),(CityI16)(down-HIGH(MUL(t->roof,e.k)*2)),(CityI16)(e.lo.x+w),(CityI16)(down-h));
}
