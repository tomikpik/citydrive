/* Small things along the streets, on the beach and in the gardens, from a few rectangles each. In the second part of
 * the program, see front.h. */
#include "props.h"
#include "cell.h"
#include "car.h"
#include "mq.h"
/* From the feet: left, right, low, high, in quarters of a unit; colour. 99 in the first ends a thing. */
typedef struct { CityI8 l,r; CityU8 low,high,color; } Piece;
static const Piece pieces[]={
    {-3,3,0,12,RED},{-2,2,12,15,BRICK},{-4,4,6,8,RED},{99,0,0,0,0},                                         /* 0 a hydrant */
    {-9,9,0,46,GLASS2},{-7,7,18,38,GLASS},{-1,1,4,40,LIGHT},{-10,10,40,46,RED},{99,0,0,0,0},                 /* 4 a phone booth */
    {-16,16,7,10,BRICK2},{-16,16,12,18,BRICK2},{-14,-12,0,7,DARK},{12,14,0,7,DARK},{99,0,0,0,0},             /* 9 a bench */
    {-5,5,3,22,SKY},{-4,4,14,18,LIGHT},{-5,-3,0,3,DARK},{3,5,0,3,DARK},{99,0,0,0,0},                         /* 14 a letter box */
    {-1,1,0,20,DARK},{-3,3,17,26,STONE2},{-2,2,21,24,LIGHT},{99,0,0,0,0},                                    /* 19 a parking meter */
    {-5,5,0,17,LEAF},{-6,6,14,17,DARK},{99,0,0,0,0},                                                         /* 23 a litter bin */
    {-18,-15,0,22,BRICK2},{15,18,0,22,BRICK2},{-22,22,20,24,LIGHT},{-16,16,24,46,HAZE},{-9,3,30,42,DARK},{-22,22,46,51,RED},{-1,1,51,70,DARK},{1,12,60,70,RED},{99,0,0,0,0}  /* 26 a tower of the lifeguards */
};
static const CityU8 cabin[4]={HAZE,SKY,GRASS,GLASS},mark[3]={0,17,30},warm[3]={6,6,4};
/* Landmarks: the same in halves of a unit. */
static const Piece marks[]={
    {-18,18,0,10,STONE2},{-13,13,10,38,LIGHT},{-12,12,38,62,RED},{-11,11,62,88,LIGHT},{-10,10,88,112,RED},{-9,9,112,132,LIGHT},{5,13,10,38,STONE},{5,12,38,62,BRICK2},{4,11,62,88,STONE},{4,10,88,112,BRICK2},
        {3,9,112,132,STONE},{-13,13,132,136,DARK},{-7,7,136,150,LIGHT},{-1,1,136,150,DARK},{-8,8,150,155,RED},{-3,3,155,161,RED},{99,0,0,0,0},                        /* 0 a lighthouse */
    {-58,-30,0,13,GLASS2},{30,58,0,13,BRICK2},{30,56,13,26,SKY},{-27,-23,0,118,RED},{23,27,0,118,RED},{-27,27,56,60,RED},{-90,70,118,126,RED},{-90,70,116,118,BRICK2},{-3,1,126,172,RED},
        {-56,-46,106,118,LIGHT},{-72,-71,58,118,DARK},{-86,-58,46,58,GRASS},{99,0,0,0,0},                                                                               /* 17 a crane of the port */
    {-17,-15,0,92,DARK},{15,17,0,92,DARK},{-6,-5,0,92,DARK},{5,6,0,92,DARK},{-16,16,44,46,DARK},{-21,21,90,120,LIGHT},{7,21,90,120,STONE},{-21,21,100,109,BRICK},{7,21,100,109,BRICK2},
        {-23,23,88,91,STONE2},{-15,15,120,126,BRICK2},{-7,7,126,131,BRICK2},{99,0,0,0,0}                                                                                /* 30 a water tower */
};
static void Pieces(const Piece *p, const Edge *e, CityI16 wide, CityU16 high, CityU16 number) FRONT;
#define SILHOUETTE 9
static void Pieces(const Piece *p, const Edge *e, CityI16 wide, CityU16 high, CityU16 number)       /* wide, high: so many eighths a step, wide times 64 */
{
    CityI16 x=e->lo.x,y=e->lo.y,k=e->k,l,r; CityU16 c;
    for(;p->l!=99;p++) {
        l=(CityI16)(x+HIGH(MUL((p->l*wide)>>6,k)*2)); r=(CityI16)(x+HIGH(MUL((p->r*wide)>>6,k)*2)); if(r<=l) r=(CityI16)(l+1);
        c=p->color; if(number==SILHOUETTE) c=GLASS; else if(number<4 && c==HAZE) c=cabin[number];
        Color(c); Rect(l,(CityI16)(y-HIGH(MUL(p->high*high,k)*2)),r,(CityI16)(y-HIGH(MUL(p->low*high,k)*2)));
    }
}
static const CityU8 first[8]={0,4,9,14,19,23,19,9};
void Thing(const Edge *e, CityU16 kind, CityU16 number)
{
    CityI16 x=e->lo.x,y=e->lo.y,u=HIGH(MUL(16,e->k)*2);
    if(kind!=LIFEGUARD || u>1) { Dim(); Area((CityI16)(x-(u>>1)-1),(CityI16)(y-(u>>2)),(CityI16)(x+u+(u>>1)+1),(CityI16)(y+1+(u>>3))); Undim(); }
    Pieces(pieces+(kind==LIFEGUARD ? 26 : first[kind&7]),e,128,2,(CityU16)(kind==LIFEGUARD ? number&3 : 8));
}
void Landmark(const Edge *e, CityU16 kind, CityI16 turn, CityU16 far)
{
    if(kind!=CRANE) turn=256; else { if(turn<0) turn=(CityI16)-turn; if(turn<40) turn=40; }
    Pieces(marks+mark[kind],e,turn,4,(CityU16)(far ? SILHOUETTE : 8));
}
CityU8 StreetColor(CityU16 c, CityU16 shaded, CityU16 part)
{
    const StreetRgb *rgb=StreetColors(); CityU16 v=rgb[c][part];
    if(!shaded) return (CityU8)v;
    if(mood!=STREET_NIGHT) return (CityU8)((v+rgb[DARK][part])>>1);        /* what the sky still lights */
    v=(CityU16)((v*5+(rgb-STREET_NIGHT*STREET_COLORS)[c][part]*warm[part])>>3); return (CityU8)(v>255 ? 255 : v);       /* as in the sun, but warmer */
}
