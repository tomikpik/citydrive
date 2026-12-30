/* The cars of CityDrive as 3D models, painted on the computer into small pictures for the Palm.
 * cars.py runs this. Lengths in units of the
 * game (21 cm); x to the right, y up, z ahead; the middle of the car on the ground is 0. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define EYE 17.0
#define FOCAL 125.0
typedef struct { double x,y,z; } V;
static V v3(double x,double y,double z) { V v; v.x=x; v.y=y; v.z=z; return v; }
static double dot(V a,V b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
static V norm(V a) { double l=sqrt(dot(a,a)); return v3(a.x/l,a.y/l,a.z/l); }
static double clamp(double v,double a,double b) { return v<a ? a : v>b ? b : v; }
static double step(double a,double b,double v) { v=clamp((v-a)/(b-a),0,1); return v*v*(3-2*v); }
static double smax(double a,double b,double k) { double h=k-fabs(a-b); if(h<0) h=0; h/=k; return (a>b ? a : b)+h*h*k*.25; }
/* A curve through points (z, value), smooth, without swinging over. */
typedef struct { double z,v; } P;
static double curve(const P *p,double z)
{
    int i=0,n=0; double h,t,d0,d1,a,b,s;
    while(p[n].z<90) n++;
    if(z<=p[0].z) return p[0].v;
    if(z>=p[n-1].z) return p[n-1].v;
    while(z>p[i+1].z) i++;
    h=p[i+1].z-p[i].z; t=(z-p[i].z)/h; s=(p[i+1].v-p[i].v)/h;
    a=i ? (p[i].v-p[i-1].v)/(p[i].z-p[i-1].z) : s; b=i+2<n ? (p[i+2].v-p[i+1].v)/(p[i+2].z-p[i+1].z) : s;
    d0=a*s<=0 ? 0 : 2*a*s/(a+s); d1=b*s<=0 ? 0 : 2*b*s/(b+s);
    return p[i].v+h*t*(d0+t*((3*s-2*d0-d1)+t*(d0+d1-2*s)));
}
#define END {99,0}
typedef struct {
    double half,wide,round;       /* half the length, half the width, radius of the edges */
    P body[12],roof[12],plan[8];  /* upper side of the lower body, line of the roof, half width along the car */
    double sill;                  /* ground clearance */
    double wheel,rear,front;      /* radius, places of the axles */
    double belt,inner,tumble;     /* cabin: height of its foot, half width there and at the roof */
    double top;                   /* highest point of the roof */
    double pillar[4];             /* places along the car: C, B, A of the side windows; the end of the side glass */
    P load[10]; double floor,broad;           /* what a truck carries: upper side along the car, lower side, half width */
} Model;
enum { SALOON, SPORTS, VAN, TAXI, PICKUP, TRUCK, GARBAGE, TYPES };
static const Model model[TYPES]={
    /* a saloon of the 1980s, 4.6 x 1.75 x 1.40 m */
    {11,4.15,.55, {{-11,4.0},{-10.4,4.35},{-7,4.5},{0,4.55},{4,4.5},{7,4.25},{10.2,3.85},{11,3.5},END},
     {{-7.6,4.3},{-6.4,5.2},{-4.6,6.45},{-3,6.72},{0,6.78},{1.4,6.65},{2.4,6.2},{5.2,4.3},END}, {{-11,3.75},{-9,4.05},{-4,4.15},{4,4.15},{9,4.0},{11,3.6},END},
     .95,1.5,-6.4,6.7,4.4,3.72,2.95,6.78,{-5.2,-1.1,3.6,0}},
    /* a sports car, wide and flat, the engine behind the seats: 4.5 x 1.97 x 1.15 m */
    {10.7,4.7,.7, {{-10.7,3.6},{-10,4.05},{-7,4.2},{-3,4.05},{2,3.8},{4.6,3.65},{7.4,3.35},{9.6,2.5},{10.7,1.9},END},
     {{-6.4,4.1},{-4,4.8},{-2,5.3},{-.8,5.45},{.6,5.4},{1.6,5.1},{5.6,3.4},END}, {{-10.7,4.4},{-8,4.7},{-4,4.65},{0,4.4},{4,4.4},{8,4.3},{10.7,3.6},END},
     .7,1.5,-6,6.1,3.9,3.7,2.6,5.45,{-2.6,-2.6,3.6,0}},
    /* a delivery van, 4.9 x 1.95 x 2.05 m */
    {11.7,4.65,.5, {{-11.7,5.2},{-11,5.3},{6,5.3},{8,5.1},{10.8,4.6},{11.7,4.1},END},
     {{-11.6,9.2},{-11,9.65},{-8,9.8},{0,9.8},{3.6,9.7},{4.8,9.3},{8.6,5.1},END}, {{-11.7,4.45},{-10,4.65},{6,4.65},{10,4.4},{11.7,4.0},END},
     1.1,1.55,-6.8,7.4,5.2,4.6,4.1,9.8,{3.2,3.2,6.6,0}},
    /* a big old saloon as a taxi, 5.2 x 1.9 x 1.45 m */
    {12.3,4.5,.5, {{-12.3,4.2},{-11.8,4.5},{-7.6,4.65},{0,4.65},{4,4.6},{8,4.45},{11.6,4.15},{12.3,3.8},END},
     {{-8.2,4.5},{-6.8,5.6},{-5.4,6.55},{-3.6,6.88},{0,6.95},{1.4,6.8},{2.4,6.3},{4.9,4.4},END}, {{-12.3,4.2},{-10,4.45},{-4,4.5},{4,4.5},{10,4.4},{12.3,4.05},END},
     1.0,1.55,-7,7.3,4.5,4.0,3.2,6.95,{-5.9,-1.4,3.3,0}},
    /* a pickup, 5.3 x 2.0 x 1.8 m */
    {12.6,4.7,.45, {{-12.6,5.0},{-12.2,5.15},{0,5.25},{4,5.2},{8,5.05},{11.6,4.75},{12.6,4.3},END},
     {{-2.6,5.0},{-2.3,7.6},{-1.6,8.45},{0,8.6},{1.6,8.4},{2.5,7.8},{4.6,5.1},END}, {{-12.6,4.5},{-11,4.65},{4,4.7},{10,4.6},{12.6,4.2},END},
     1.5,1.75,-7.6,8.2,5.1,4.3,3.6,8.6,{-1.9,-1.9,3.1,0}},
    /* a big truck with a box, 8 x 2.45 x 3.5 m */
    {19,5.7,.5, {{-19,2.7},{7.0,2.7},{7.6,6.4},{8,6.6},{13.5,6.6},{15,6.3},{18,5.7},{19,5.0},END},
     {{7.4,6.3},{7.6,11.4},{8.6,12.2},{10.4,12.4},{12,12.2},{13,11.4},{15.0,6.4},END}, {{-19,3.2},{7,3.2},{7.6,5.3},{13,5.4},{17,5.2},{19,4.8},END},
     1.6,2.35,-10.5,13.6,6.4,5.1,4.5,12.4,{8.4,8.4,13.6,0}, {{-19,16.2},{6.6,16.2},END},3.9,5.85},
    /* a garbage truck, 7.8 x 2.45 x 3.3 m */
    {18.5,5.7,.5, {{-18.5,2.8},{8.0,2.8},{8.6,5.6},{9,5.8},{17.6,5.8},{18.5,5.4},END},
     {{8.4,5.5},{8.6,11.0},{9.6,11.8},{12,12.0},{15.8,11.7},{16.8,10.9},{18.3,5.6},END}, {{-18.5,3.2},{8,3.2},{8.6,5.3},{16,5.4},{18.5,5.2},END},
     1.6,2.35,-9.5,13.2,5.6,5.2,4.9,12.0,{9.8,13.0,16.6,0}, {{-18.5,8.0},{-17.6,10.4},{-15.2,13.2},{-13.6,14.6},{-12.4,15.0},{6.8,15.0},{7.4,14.4},END},3.2,5.75}
};
static const Model *m; static int type;
static double Wheel(V p,double *r)            /* < 0 inside; r: distance from the axle */
{
    double w=curve(m->plan,p.z),a=hypot(p.y-m->wheel,p.z-m->rear),b=hypot(p.y-m->wheel,p.z-m->front),d=a<b ? a : b;
    *r=d; return smax(d-m->wheel,fabs(fabs(p.x)-(w-.62))-.55,.15);
}
static double Lower(V p)
{
    double w=curve(m->plan,p.z),top=curve(m->body,p.z),y=(p.y-m->sill)/(top-m->sill),x=fabs(p.x),d,r;
    w-=.35*pow(fabs(clamp(y,0,1)-.62)/.62,2.4);                 /* the side bulges, widest at two thirds */
    d=smax(x-w,p.y-top,m->round); d=smax(d,m->sill+.02*fabs(p.z)*(fabs(p.z)>8)-p.y,.4); d=smax(d,fabs(p.z)-m->half,m->round*1.3);
    if(type==PICKUP) { double bed=smax(smax(x-(w-.35),fabs(p.z+7.5)-4.6,.2),3.5-p.y,.2); if(-bed>d) d=-bed; }
    if(x>w-1.5 && p.y<m->wheel*2+.22) { double a=hypot(p.y-m->wheel,p.z-m->rear),b=hypot(p.y-m->wheel,p.z-m->front); r=a<b ? a : b; if(m->wheel+.32-r>d) d=m->wheel+.32-r; }
    return d;
}
static double Cabin(V p)
{
    double r=curve(m->roof,p.z),f=clamp((p.y-m->belt)/(m->top-m->belt),-.2,1),w=m->inner+(m->tumble-m->inner)*f*(.8+.2*f),z0=m->roof[0].z,z1; int n=0;
    while(m->roof[n].z<90) n++;
    z1=m->roof[n-1].z;
    if(p.y<m->belt-1 || p.z<z0-1 || p.z>z1+1) return 9;
    return smax(smax(fabs(p.x)-w,p.y-r,type==2 ? .7 : .8),smax(z0-p.z,p.z-z1,.1),.2);
}
/* Bumpers, mirrors, a wing, a sign. */
static double Extra(V p,int *what)
{
    double x=fabs(p.x),z=fabs(p.z),d,e,w=curve(m->plan,p.z>0 ? m->half : -m->half); *what=0;
    if(type!=1) {
        double y=type>=TRUCK ? 2.5 : type==PICKUP ? 2.5 : 1.95,h=type>=TRUCK ? .6 : .42; if(type>=TRUCK) w=5.2;
        d=smax(smax(x-(w+.28+(z<m->half-.4 ? .25 : 0)),fabs(p.y-y)-h,.35),fabs(z-(m->half-.35))-.75,.35);
    } else d=9;
    if(type>=TRUCK) e=smax(smax(fabs(x-(m->inner+.95))-.35,fabs(p.y-m->belt-2.2)-1.1,.2),fabs(p.z-m->pillar[2]-.4)-.2,.2);
    else e=smax(smax(fabs(x-(m->inner+.55))-.42,fabs(p.y-m->belt-.45)-.27,.2),fabs(p.z-m->pillar[2]-.1)-.22,.2);
    if(e<d) { d=e; *what=1; }
    if(type==GARBAGE) { e=smax(hypot(x-3.2,p.z-10.5)-.45,fabs(p.y-12.4)-.6,.2); if(e<d) { d=e; *what=3; } }
    if(type==TRUCK) { e=smax(hypot(x-5.6,p.z-7.0)-.32,fabs(p.y-9)-6.2,.2); if(e<d) { d=e; *what=4; } }        /* exhaust pipes */
    if(type==1) {
        e=smax(smax(x-4.3,fabs(p.y-4.95)-.13,.1),fabs(p.z+9.7)-.75,.2); if(e<d) { d=e; *what=1; }
        e=smax(smax(fabs(x-3.4)-.12,fabs(p.y-4.4)-.6,.1),fabs(p.z+9.7)-.4,.1); if(e<d) { d=e; *what=1; }
    }
    if(type==3) { e=smax(smax(x-1.5,fabs(p.y-7.35)-.55,.2),fabs(p.z+.8)-.45,.2); if(e<d) { d=e; *what=2; } }
    return d;
}
static double Load(V p)
{
    double z0,z1; int n=0; if(!m->broad) return 9;
    while(m->load[n].z<90) n++;
    z0=m->load[0].z; z1=m->load[n-1].z; if(p.y<m->floor-1.5 || p.z<z0-1.5 || p.z>z1+1.5) return 9;
    return smax(smax(fabs(p.x)-m->broad,p.y-curve(m->load,p.z),.35),smax(m->floor-p.y,fabs(p.z-(z0+z1)/2)-(z1-z0)/2,.2),.3);
}
static double Field(V p) { double r,d=Lower(p),e=Cabin(p); int w; if(e<d) d=e; e=Load(p); if(e<d) d=e; e=Wheel(p,&r); if(e<d) d=e; e=Extra(p,&w); return e<d ? e : d; }
static V Normal(V p)
{
    double e=.02; return norm(v3(Field(v3(p.x+e,p.y,p.z))-Field(v3(p.x-e,p.y,p.z)),Field(v3(p.x,p.y+e,p.z))-Field(v3(p.x,p.y-e,p.z)),Field(v3(p.x,p.y,p.z+e))-Field(v3(p.x,p.y,p.z-e))));
}
/* What is mirrored: a bright horizon, the darker sky above, houses, the road. */
static double World(V d,double yaw)
{
    double a=atan2(d.x,d.z)+yaw,houses=.10+.07*sin(a*3)+.05*sin(a*7+1);
    if(d.y<0) return .16+.10*step(-.35,0,d.y);
    if(d.y<houses) return .30;
    return .95-.50*step(houses,.85,d.y);
}
enum { NOTHING, PAINT, GLASS, NEUTRAL, LAMP, AMBER, FRONT, SHADOW };
typedef struct { int what; double v,up; } Hit;       /* up: height of the place, 0 the ground, 1 the roof */
static Hit hit(int w,double v) { Hit h; h.what=w; h.v=v; h.up=0; return h; }
static Hit Surface(V p,V dir,double yaw)
{
    V n=Normal(p),r; double c,d=Lower(p),e=Cabin(p),g=Load(p),wr,w=Wheel(p,&wr),x=fabs(p.x),z=fabs(p.z),light,mirror,f; int what,k=0; double ex=Extra(p,&what);
    if(e<d) { d=e; k=1; }
    if(w<d) { d=w; k=2; }
    if(ex<d) { d=ex; k=3; }
    if(g<d) { d=g; k=4; }
    c=-dot(n,dir); if(c<0) c=0;
    r=v3(dir.x+2*c*n.x,dir.y+2*c*n.y,dir.z+2*c*n.z); f=.05+.75*pow(1-c,4);
    { V s=norm(v3(0,.62,-.55)); double cy=cos(yaw),sy=sin(yaw); V sun=v3(s.x*cy-s.z*sy,s.y,s.x*sy+s.z*cy); double q=dot(n,sun);        /* it stands behind the camera */
      light=.16+.36*(.5+.5*n.y)+.52*(q>0 ? q : 0); if(p.y<1.6 && n.y<.3) light*=.45+.55*clamp(p.y/1.6,0,1); }
    mirror=World(r,yaw);
    if(k==2) {                                /* a wheel */
        double a; if(wr>m->wheel*.70) return hit(NEUTRAL,.05+.10*light);
        a=atan2(p.y-m->wheel,p.z-(fabs(p.z-m->rear)<fabs(p.z-m->front) ? m->rear : m->front));
        if(wr<m->wheel*.18) return hit(NEUTRAL,.75);
        return hit(NEUTRAL,type==1 ? cos(a*5)>.1 ? .75 : .12 : type==2 ? .55-.25*(wr>m->wheel*.45) : wr>m->wheel*.55 ? .85 : .5+.25*cos(a*12));
    }
    if(k==3) {
        if(what==0) return hit(NEUTRAL,p.y>2.12 ? .92 : p.y>1.75 ? .30+.5*mirror : .16+.2*light);           /* chrome over rubber */
        if(what==3) return hit(AMBER,1);
        if(what==4) return hit(NEUTRAL,.35+.6*mirror);
        if(what==2) return hit(p.y>7.0 && x<1.25 && fabs(n.z)>.5 ? NEUTRAL : NEUTRAL,fabs(n.z)>.5 && x<1.2 && fabs(p.y-7.35)<.3 ? .15 : .98);
        return hit(PAINT,.62*light+mirror*f);
    }
    if(k==4) {                                /* the load */
        double y=p.y;
        if(type==TRUCK) {                     /* a white box with stripes in the colours of the evening */
            if(n.z<-.6) {
                if(x<.1 || (x>2.6 && x<2.75)) return hit(NEUTRAL,.35);
                if(y<4.6) return hit(((int)floor((p.x+20)/1.2)&1) ? LAMP : NEUTRAL,.9);
                if(x>5.3 && y>14.9) return hit(LAMP,.8);
                return hit(NEUTRAL,.42+.42*light+.1*mirror);
            }
            if(fabs(n.x)>.6) {
                double s=y+(p.z+19)*.16; if(s>9.0 && s<10.2) return hit(AMBER,.8);
                if(s>=10.2 && s<11.4) return hit(PAINT,.55);
                if(s>=11.4 && s<12.0) return hit(PAINT,.25);
                if(y<4.3 || y>15.8 || p.z>6.2 || p.z<-18.6) return hit(NEUTRAL,.55);
            }
            return hit(NEUTRAL,.45+.55*light+.08*mirror);
        }
        /* garbage: a green or white tank with ribs, a dark mouth behind */
        if(n.z<-.25 && p.z<-13) {
            if(x<4.7 && y>3.9 && y<9.3) return hit(NEUTRAL,y<4.6 ? .5 : .02+.10*(fmod(y,1.3)<.25));
            if(x>=4.7 && y>3.6 && y<5.2) return hit(y>4.7 ? AMBER : LAMP,.8);
            if(y>=9.3 && y<9.9) return hit(((int)floor((p.x+20)/1.1)&1) ? AMBER : NEUTRAL,.04);
            return hit(PAINT,.62*light+mirror*f);
        }
        if(fabs(n.x)>.6) {
            double q=fmod(p.z+40,2.3); if(y>13.9 || y<3.9) return hit(PAINT,.3+.3*light);
            if(p.z<-13.2 && p.z>-13.5) return hit(PAINT,.08);
            if(p.z>-12.6 && q<.35) return hit(PAINT,.80); 
            if(p.z>-12.6 && q>.35 && q<.75) return hit(PAINT,.22);
        }
        return hit(PAINT,.62*light+mirror*f);
    }
    if(k==1) {                                /* the cabin */
        double sill=type>=TRUCK ? .5 : .12,roof=curve(m->roof,p.z),slope=curve(m->roof,p.z+.05)-curve(m->roof,p.z-.05),side=fabs(n.x),wide=m->inner+(m->tumble-m->inner)*clamp((p.y-m->belt)/(m->top-m->belt),0,1); int glass=0; double rim=0;
        if(side>.6) {
            if(p.y>m->belt+sill && p.y<m->top-(type>=TRUCK ? 1.5 : .62) && p.y<roof-.42 && p.z>m->pillar[0] && p.z<m->pillar[2]+(type>=TRUCK ? .4 : 2.2) && fabs(p.z-m->pillar[1])>.16) glass=1;
            if(type==1 && p.z<m->pillar[0]) glass=0;
        } else if(fabs(slope)>.012 && x<wide-.42 && p.y>m->belt+.25 && p.y<m->top-(type>=TRUCK ? 1.3 : .32)) {
            glass=1; if(p.z<0 && type==1) { rim=1; }
            if(p.z<0 && type==2) glass=0;
            if(type>=TRUCK && p.z<10) glass=0;
        } else if(type==2 && p.z<-11 && p.y>6.4 && p.y<8.9 && x>.25 && x<3.5) glass=1;
        if(type==2 && p.z<-11.2 && !glass && x<.09) return hit(PAINT,.05);
        if(glass) {
            double in=.05; f=.07+.85*pow(1-c,3);
            if(rim && fmod(p.z+20,.8)<.36) return hit(PAINT,.30+.25*light);            /* a louvre */
            /* The seats, and the light through the other windows. */
            if(p.y>m->belt+.25 && p.y<m->top-1.0 && !(x>.75 && x<2.0 && p.y<m->belt+1.35)) in=.17;
            return hit(GLASS,in+mirror*f*1.1);
        }
        if(type<TRUCK && side>.6 && p.y>m->belt && p.y<m->belt+.12) return hit(NEUTRAL,.8);             /* a bright strip below the windows */
        return hit(PAINT,.62*light+mirror*f);
    }
    /* the lower body */
    if(m->wheel+.45-(hypot(p.y-m->wheel,p.z-m->rear)<hypot(p.y-m->wheel,p.z-m->front) ? hypot(p.y-m->wheel,p.z-m->rear) : hypot(p.y-m->wheel,p.z-m->front))>0 && x<curve(m->plan,p.z)-.25 && fabs(n.x)<.7) return hit(NEUTRAL,.02);
    if(p.y<m->sill+.45) return hit(NEUTRAL,.06+.1*light);
    if(type>=TRUCK && p.z<m->roof[0].z-.4) return hit(NEUTRAL,.06+.12*light);      /* the frame */
    if(type==PICKUP && p.z<-2.8 && p.z>-12.2 && x<curve(m->plan,p.z)-.3 && p.y<5.1) return hit(NEUTRAL,n.y>.6 ? .14+.12*light+(fmod(p.x+10,.8)<.25 ? .12 : 0) : .10+.2*light);
    if(n.z<-.55 && z>m->half-1.2) {           /* behind */
        double y=p.y;
        if(type==1) {
            if(y>2.35 && y<3.45 && x<4.1) { if(x>1.9 && x<3.9 && y>2.5 && y<3.3) return hit(LAMP,fmod(y,.36)<.12 ? .1 : .8); return hit(NEUTRAL,fmod(y,.36)<.14 ? .3 : .05); }
            if(x<1.25 && y>1.3 && y<2.0) return hit(NEUTRAL,.9);
            if(y<1.5) return hit(NEUTRAL,fabs(x-2.5)<.3 && y>.95 ? .75 : .08);
        } else if(type==2) {
            if(x>3.55 && x<4.3 && y>2.9 && y<5.2) return hit(y>4.0 && y<4.5 ? AMBER : LAMP,.8);
            if(x<.07) return hit(PAINT,.05);
            if(p.x<-1 && p.x>-3.2 && y>2.8 && y<3.6) return hit(NEUTRAL,.9);
        } else if(type==PICKUP) {
            if(x>3.45 && x<4.35 && y>3.1 && y<4.6) return hit(y>4.2 ? AMBER : LAMP,.8);
            if(x<1.2 && y>1.9 && y<2.5) return hit(NEUTRAL,.92);
            if(x<3.2 && y>3.35 && y<4.55) return hit(PAINT,.28+.35*light+(y<3.5 ? .4 : 0));      /* the tail gate, sunk */
        } else {
            double lo=2.62,hi=type==3 ? 3.75 : 3.62;
            if(y>lo && y<hi && x>1.75 && x<3.85) { if(x<2.3) return hit(AMBER,.7); if(fmod(y-lo,.34)<.06) return hit(LAMP,.35); return hit(LAMP,.8); }
            if(x<1.25 && y>lo+.05 && y<lo+.75) return hit(NEUTRAL,.92);
            if(y>lo-.12 && y<hi+.12 && x<3.97) return hit(NEUTRAL,.12);
        }
    }
    if(n.z>.45 && z>m->half-1.4) {            /* in front */
        double y=p.y;
        if(type==1) {
            if(y<1.6 && x<2.4) return hit(NEUTRAL,.06);
            if(x>2.4 && x<3.5 && y<1.75) return hit(AMBER,.8);
        } else {
            double lo=type>=TRUCK ? 3.3 : type==PICKUP ? 3.2 : 2.55,hi=type>=TRUCK ? 5.0 : type==PICKUP ? 4.5 : type==2 ? 3.7 : 3.4;
            if(y>lo && y<hi) { if(x>2.0 && x<3.55) return hit(FRONT,1); if(x>=3.55 && x<3.9) return hit(AMBER,.8); if(x<1.9) return hit(NEUTRAL,fmod(y,.3)<.1 ? .6 : .08); }
        }
    }
    if(type==1 && n.y>.6 && p.z>7.0 && p.z<8.8 && x>1.9 && x<3.6) light*=(p.z<7.1 || p.z>8.7 || x<2.0 || x>3.5) ? .45 : 1.0;      /* covers of the lamps */
    if(type==1 && fabs(n.x)>.5 && p.z>-4.2 && p.z<2.6 && p.y>1.7 && p.y<3.3 && fmod(p.y,.4)<.17) return hit(PAINT,.06);            /* ribs before the engine */
    if(fabs(n.x)>.5) {                        /* the sides: doors, a trim, handles */
        double a=type==TRUCK ? 8.3 : type==GARBAGE ? 9.4 : type==PICKUP ? 3.0 : type==2 ? 7.0 : type==1 ? 3.2 : 3.4,b=type==TRUCK ? 13.2 : type==GARBAGE ? 14.4 : type==PICKUP ? -2.5 : type==2 ? 2.4 : type==1 ? -2.2 : -1.1,q=type==0 || type==3 ? -4.9 : 99; int line=fabs(p.z-a)<.07 || fabs(p.z-b)<.07 || fabs(p.z-q)<.07;
        if(line && p.y>1.4) return hit(PAINT,.10);
        if(type==2 && p.y>2.7 && p.y<4.3 && p.z<7) { return p.y<3.2 ? hit(LAMP,.75) : p.y<3.75 ? hit(AMBER,.7) : hit(NEUTRAL,.92); }
        if(type==3 && p.y>3.0 && p.y<4.0) { int s=(int)floor((p.z+40)/.95),t=p.y>3.5; return hit(NEUTRAL,(s+t)&1 ? .95 : .06); }
        if(type==0 && p.y>2.45 && p.y<2.68) return hit(NEUTRAL,.15);
        if((type==0 || type==3) && p.y>3.95 && p.y<4.12 && (fabs(p.z-b-.7)<.35 || fabs(p.z-q-.7)<.35)) return hit(NEUTRAL,.9);
        if(type==PICKUP && p.y>2.7 && p.y<3.5) return hit(NEUTRAL,p.y<3.0 || p.y>3.3 ? .85 : .55);
        if(type<TRUCK && z>m->half-1.1 && p.y>2.7 && p.y<3.4) return hit(p.z<0 ? LAMP : AMBER,.7);
    }
    if(n.y>.7 && p.z>4 && type!=1 && fabs(x-2.4)<.08) light*=.75;
    return hit(PAINT,.62*light+mirror*f);
}
/* One ray, dir from the eye. */
static Hit Ray(V eye,V dir,double yaw)
{
    double t,t0=1e9,last,now,far; V p; double b=m->half+1.4;
    /* the box around the car */
    { double lo=0,hi=1e9; const double o[3]={eye.x,eye.y,eye.z},d[3]={dir.x,dir.y,dir.z},mn[3]={-m->wide-1.3,0,-b},mx[3]={m->wide+1.3,(m->broad ? 16.2 : m->top)+1.4,b}; int i;
      for(i=0;i<3;i++) { double u=(mn[i]-o[i])/(d[i]==0 ? 1e-9 : d[i]),v=(mx[i]-o[i])/(d[i]==0 ? 1e-9 : d[i]); if(u>v) { double s=u; u=v; v=s; } if(u>lo) lo=u; if(v<hi) hi=v; }
      if(lo<hi) { t0=lo; far=hi; } else far=0; }
    if(t0<far) for(last=1,t=t0;t<far;t+=.12) {
        p=v3(eye.x+dir.x*t,eye.y+dir.y*t,eye.z+dir.z*t); now=Field(p);
        if(now<=0) { double a=t-.12,c=t; int i; for(i=0;i<12;i++) { double q=(a+c)/2; p=v3(eye.x+dir.x*q,eye.y+dir.y*q,eye.z+dir.z*q); if(Field(p)>0) a=q; else c=q; } { Hit h=Surface(p,dir,yaw); h.up=p.y/(m->broad ? 12 : m->top); return h; } }
        last=now; if(now>.9) t+=(now-.5)*.4;
    }
    (void)last;
    if(dir.y<0) {                             /* its shadow, dense below the car and soft beside it */
        double x,z,w; t=-eye.y/dir.y; x=fabs(eye.x+dir.x*t); z=eye.z+dir.z*t; w=curve(m->plan,clamp(z,-m->half,m->half));
        return hit(SHADOW,1-step(-3,1.6,fmax(x-w,fabs(z)-m->half)));
    }
    return hit(NOTHING,0);
}
/* The picture of a car straight ahead, "far" units away, turned by yaw (1024 a turn, to the right).
 * Rows and columns are those of the screen: the car stands at column 0, the horizon is row 0.
 * Colours: numbers that the game turns into those of a paint, see cars.py. */
enum { CLEAR, BLACK, COAT, SHADE=13, GREY, GREY2, PALE, PALE2, WHITE, PANE, PANE2, PANE3, PANE4, ORANGE, TAIL, HEAD };
static int Above(const double *from,int n,double v) { int i=0; while(i<n && v>from[i]) i++; return i; }
/* up: paint mirrors the ground below and the sky above. That chooses among the finer steps only, 16 colours do not see it. */
static int Colour(int what,double v,double up)
{
    /* Steps of brightness. Those of the 16 colours are among them (.145 .385 .61 .81 .97, .14 .43 .81, .125 .31 .55 .805), so that photo.c can join the finer ones. */
    static const double paint[11]={.145,.265,.385,.46,.535,.61,.675,.74,.81,.89,.97},pane[5]={.14,.285,.43,.62,.81},grey[6]={.125,.31,.43,.55,.68,.805};
    static const int coarse[12]={0,1,1,2,2,2,3,3,3,4,4,5},panes[6]={BLACK,PANE,PANE2,PANE3,PANE4,WHITE},greys[7]={BLACK,SHADE,GREY,GREY2,PALE,PALE2,WHITE}; int i,k;
    switch(what) {
    case PAINT: i=Above(paint,11,v); if(!i) return BLACK;
        k=Above(paint,11,v+.30*(clamp(up,0,1)-.55)); while(coarse[k]<coarse[i]) k++;
        while(coarse[k]>coarse[i]) k--;
        return COAT+k-1;
    case GLASS: return panes[Above(pane,5,v)];
    case NEUTRAL: return greys[Above(grey,6,v)];
    case LAMP: return v>.45 ? TAIL : BLACK;
    case FRONT: return HEAD;
    case AMBER: return ORANGE;
    default: return v>.80 ? BLACK : v>.22 ? SHADE : CLEAR;      /* the game draws the soft edge of the shadow */
    }
}
#define W 256
#define H 160
/* cars TYPE  then lines "distance yaw" on the standard input. For each: left, top, width, height as text
 * and the pixels, a letter each ('a' = 0). Two more columns or rows are never needed.
 * cars TYPE FOCAL EYE: larger, seen from another height; two letters for a pixel: what it is, and its
 * brightness ('0' = 0, 'p' = 1 and more). For the menu, see menu.py. */
int main(int argc,char **argv)
{
    double far,turn,focal=FOCAL,high=EYE; static unsigned char pic[H][W]; static double bright[H][W]; static double sum[8],cnt[8],rise[8]; const int N=6;
    if(argc<2) return 1;
    type=atoi(argv[1]); m=&model[type]; if(argc>3) { focal=atof(argv[2]); high=atof(argv[3]); }
    while(scanf("%lf %lf",&far,&turn)==2) {
        double yaw=turn*M_PI/512,cy=cos(yaw),sy=sin(yaw); int x,y,i,j,k,x0=W,x1=-1,y0=H,y1=-1; V eye=v3(far*sy,high,-far*cy);
        for(y=0;y<H;y++) for(x=0;x<W;x++) {
            int best=0; for(k=0;k<8;k++) sum[k]=cnt[k]=rise[k]=0;
            for(j=0;j<N;j++) for(i=0;i<N;i++) {
                double u=((x+(i+.5)/N)-W/2)/focal,v=-((y+(j+.5)/N)-20)/focal; V d=norm(v3(u*cy-sy,v,u*sy+cy)); Hit h=Ray(eye,d,yaw); cnt[h.what]++; sum[h.what]+=h.v; rise[h.what]+=h.up;
            }
            for(k=1;k<SHADOW;k++) if(cnt[k]>cnt[best]) best=k;
            if(cnt[0]+cnt[SHADOW]>N*N/2) best=0;
            if(!best || cnt[best]==0) best=cnt[SHADOW]>=N*N/2 ? SHADOW : 0;
            if(argc>3) { bright[y][x]=best ? sum[best]/cnt[best] : 0; pic[y][x]=(unsigned char)(best==SHADOW && bright[y][x]<.3 ? 0 : best); }
            else if(best && best<SHADOW) {         /* light parts of another kind shine through */
                double all=0,s=0; for(k=1;k<SHADOW;k++) { all+=cnt[k]; s+=sum[k]; }
                pic[y][x]=(unsigned char)Colour(best,sum[best]/cnt[best]*.65+s/all*.35,rise[best]/cnt[best]);
            } else pic[y][x]=best ? (unsigned char)Colour(best,sum[best]/cnt[best],0) : CLEAR;
            if(pic[y][x]) { if(x<x0) x0=x; if(x>x1) x1=x; if(y<y0) y0=y; if(y>y1) y1=y; }
        }
        printf("%g %g %d %d %d %d ",far,turn,x0-W/2,y0-20,x1-x0+1,y1-y0+1);
        for(y=y0;y<=y1;y++) for(x=x0;x<=x1;x++) { putchar('a'+pic[y][x]); if(argc>3) putchar('0'+(int)(clamp(bright[y][x],0,1)*64)); }
        putchar('\n');
    }
    return 0;
}
