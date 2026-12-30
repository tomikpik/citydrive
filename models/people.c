/* The people of CityDrive as 3D models with joints, painted on the computer into small pictures for the Palm. people.py
 * runs this. Lengths in units of the game (21 cm); x to the right, y up, z ahead; a person is 8.5 units tall. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#define EYE 17.0
#define FOCAL 125.0
typedef struct { double x,y,z; } V;
static V v3(double x,double y,double z) { V v; v.x=x; v.y=y; v.z=z; return v; }
static V add(V a,V b) { return v3(a.x+b.x,a.y+b.y,a.z+b.z); }
static V sub(V a,V b) { return v3(a.x-b.x,a.y-b.y,a.z-b.z); }
static V mul(V a,double k) { return v3(a.x*k,a.y*k,a.z*k); }
static double dot(V a,V b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
static double len(V a) { return sqrt(dot(a,a)); }
static V norm(V a) { return mul(a,1/len(a)); }
static double clamp(double v,double a,double b) { return v<a ? a : v>b ? b : v; }
static double step(double a,double b,double v) { v=clamp((v-a)/(b-a),0,1); return v*v*(3-2*v); }
static double smin(double a,double b,double k) { double h=k-fabs(a-b); if(h<0) h=0; h/=k; return (a<b ? a : b)-h*h*k*.25; }
static double smax(double a,double b,double k) { return -smin(-a,-b,k); }
static double table(const double (*p)[2],int n,double y)      /* smooth through (y, value) */
{
    int i=0; double t; if(y<=p[0][0]) return p[0][1];
    if(y>=p[n-1][0]) return p[n-1][1];
    while(y>p[i+1][0]) i++;
    t=(y-p[i][0])/(p[i+1][0]-p[i][0]); t=t*t*(3-2*t)*.6+t*.4; return p[i][1]+(p[i+1][1]-p[i][1])*t;
}
enum { NONE, SKIN, SHIRT, PANTS, HAIR, SHOE, DARKER, SHADOW, KINDS };      /* materials */
enum { PLAYER, GUY, WOMAN, RUNNER, TYPES };
#define LYING 9                               /* on the back, arms and legs apart; the head away from where the feet point to */
#define STANDING 8                            /* the pose after the eight of a step to the left and one to the right */
typedef struct { V a,b; double ra,rb; int what,limb; } Bone;
static Bone bone[40]; static int bones,type,lie;
/* The model always stands upright: for one that lies the eye and the light are turned instead. */
static V Turned(V a) { return lie ? v3(a.x,-a.z,a.y) : a; }
static void Limb(V a,V b,double ra,double rb,int what,int limb) { Bone *k=&bone[bones++]; k->a=a; k->b=b; k->ra=ra; k->rb=rb; k->what=what; k->limb=limb; }
/* The trunk leans forward around the hips and is turned against them a little. */
static V hips; static double lean,twist,sway;
static V Trunk(double x,double y,double z)    /* a point of the upright trunk, measured from the hips */
{
    double t=twist*clamp(y/2.6,0,1),cx=x*cos(t)+z*sin(t),cz=-x*sin(t)+z*cos(t),yy=y*cos(lean)-cz*sin(lean),zz=y*sin(lean)+cz*cos(lean);
    return add(hips,v3(cx+sway*y,yy,zz));
}
static V Untrunk(V p) { V q=sub(p,hips); double y,z,t,x; y=q.y*cos(lean)+q.z*sin(lean); z=-q.y*sin(lean)+q.z*cos(lean); x=q.x-sway*y; t=twist*clamp(y/2.6,0,1); return v3(x*cos(t)-z*sin(t),y,x*sin(t)+z*cos(t)); }
static V headAt; static V footAt[2]; static double headTurn;
/* angle: of a limb forward from hanging down; both parts of a leg or an arm. */
static V Swing(V from,double length,double angle,double out) { return add(from,v3(out*length,-cos(angle)*length*sqrt(1-out*out),sin(angle)*length)); }
static double wave(double t) { return sin(2*M_PI*t); }
static void Pose(int phase)
{
    double t=phase/8.,low=99; int side,run=type==PLAYER || type==RUNNER,stand=phase>=STANDING; double slim=type==WOMAN ? .86 : 1; V knee[2],ankle[2],toe[2],hip[2];
    lie=phase==LYING; bones=0; lean=stand ? .02 : run ? .17 : .04; twist=stand ? 0 : (run ? .20 : .12)*wave(t); sway=stand ? 0 : .012*cos(2*M_PI*t); headTurn=0;
    hips=v3(0,0,0);
    for(side=0;side<2;side++) {
        double s=side ? 1 : -1,u=t+(side ? .5 : 0),thigh,bend,foot;
        if(lie) { thigh=side ? .42 : .06; bend=side ? .80 : .10; foot=-.35; }
        else if(stand) { thigh=side ? .03 : -.02; bend=.04; foot=0; }
        else if(run) {
            /* 0: this leg passes below the body on its way forward; .25: knee up; .5: it carries; .75: pushes off */
            thigh=.22+.62*wave(u); bend=.42+.85*clamp(cos(2*M_PI*(u-.94)),0,1)+.30*clamp(wave(u),0,1); foot=.15-.55*clamp(-wave(u),0,1);
        } else { thigh=.07+.40*wave(u); bend=.10+.78*pow(clamp(cos(2*M_PI*(u-.97)),0,1),1.4); foot=.12*wave(u)-.38*pow(clamp(-wave(u+.02),0,1),2); }
        hip[side]=v3(s*.46*slim,0,0); knee[side]=Swing(hip[side],2.02,thigh,s*(lie ? .24 : .02)); ankle[side]=Swing(knee[side],1.98,thigh-bend,s*(lie ? .10 : -.01));
        { double a=thigh-bend+foot; toe[side]=add(ankle[side],v3(s*.13,-sin(-a)*.95-.22*cos(a),cos(a)*.95)); }
        { double b=ankle[side].y-.36,c=toe[side].y-.14; if(b<low) low=b; if(c<low) low=c; }
    }
    hips.y=-low+(run && !stand ? .30*pow(fabs(cos(2*M_PI*t+.5)),3) : 0);
    for(side=0;side<2;side++) {
        double s=side ? 1 : -1,u=t+(side ? 0 : .5),shoulder,elbow,out; V a,b,c,h; hip[side].y+=hips.y; knee[side].y+=hips.y; ankle[side].y+=hips.y; toe[side].y+=hips.y;
        /* legs */
        if(type==WOMAN) {
            Limb(hip[side],knee[side],.50,.32,SKIN,side); Limb(knee[side],add(knee[side],mul(sub(ankle[side],knee[side]),.42)),.30,.31,SKIN,side); Limb(add(knee[side],mul(sub(ankle[side],knee[side]),.42)),ankle[side],.31,.17,SKIN,side);
        } else if(type==RUNNER) {
            V cuff=add(hip[side],mul(sub(knee[side],hip[side]),.72));
            Limb(hip[side],cuff,.60,.60,PANTS,side); Limb(cuff,knee[side],.45,.36,SKIN,side); Limb(knee[side],add(knee[side],mul(sub(ankle[side],knee[side]),.38)),.35,.38,SKIN,side);
            Limb(add(knee[side],mul(sub(ankle[side],knee[side]),.38)),add(knee[side],mul(sub(ankle[side],knee[side]),.74)),.37,.25,SKIN,side); Limb(add(knee[side],mul(sub(ankle[side],knee[side]),.74)),ankle[side],.27,.25,SHOE,side);
        } else {
            double w=type==PLAYER ? .06 : 0;
            Limb(hip[side],knee[side],.60+w*.5,.43+w,PANTS,side); Limb(knee[side],ankle[side],.42+w,.33+w*1.5,PANTS,side);
        }
        { V heel=add(ankle[side],v3(0,-.10,-.12)); int what=type==PLAYER ? DARKER : SHOE; double r=type==WOMAN ? .17 : .24;
          footAt[side]=ankle[side]; Limb(heel,add(ankle[side],mul(sub(toe[side],ankle[side]),.55)),r,r,what,side); Limb(add(ankle[side],mul(sub(toe[side],ankle[side]),.5)),toe[side],r,r*.72,what,side); }
        /* arms, against the legs */
        if(lie) { shoulder=side ? .10 : -.05; elbow=.15; } else if(stand) { shoulder=.03; elbow=.22; } else if(run) { shoulder=-.12+.72*wave(u); elbow=1.35+.25*wave(u); } else { shoulder=.02+.42*wave(u); elbow=.24+.20*clamp(wave(u),0,1); }
        out=lie ? side ? .82 : .55 : type==PLAYER ? .20 : .15; a=Trunk(s*(type==WOMAN ? .80 : type==PLAYER ? .96 : .92),type==WOMAN ? 2.40 : 2.40,-.02); b=Swing(a,1.42,shoulder-lean*.3,s*out); c=Swing(b,1.28,shoulder+elbow-lean*.3,s*(lie ? side ? .30 : .62 : run && !stand ? -.22 : -.02)); h=add(c,mul(norm(sub(c,b)),.34));
        if(type==PLAYER) { V cuff=add(b,mul(sub(c,b),.30)); Limb(a,b,.38,.34,SHIRT,2+side); Limb(b,cuff,.34,.35,SHIRT,2+side); Limb(cuff,c,.25,.19,SKIN,2+side); }
        else if(type==WOMAN) { Limb(a,b,.27,.22,SKIN,2+side); Limb(b,c,.21,.15,SKIN,2+side); }
        else { V cuff=add(a,mul(sub(b,a),.66)); Limb(a,cuff,.35,.37,SHIRT,2+side); Limb(cuff,b,.29,.26,SKIN,2+side); Limb(b,c,.27,.18,SKIN,2+side); }
        Limb(c,h,type==WOMAN ? .17 : .21,type==WOMAN ? .14 : .19,SKIN,2+side);
    }
    { V n0=Trunk(0,2.75,-.03),n1=Trunk(0,3.30,.10); Limb(n0,n1,type==WOMAN ? .23 : .31,type==WOMAN ? .22 : .29,SKIN,4); headAt=add(n1,v3(0,.48,.10)); }
}
/* The trunk: half width and half depth at heights above the hips; what it wears. */
static const double manWide[9][2]={{-.75,.84},{-.2,.96},{.4,.90},{1.0,.86},{1.6,.97},{2.05,1.05},{2.4,.95},{2.7,.60},{2.95,.28}},manDeep[8][2]={{-.75,.56},{-.2,.66},{.5,.58},{1.2,.58},{1.9,.68},{2.4,.56},{2.75,.38},{2.95,.28}};
static const double coatWide[9][2]={{-1.0,1.10},{-.2,1.06},{.6,.95},{1.2,.97},{1.8,1.08},{2.1,1.14},{2.42,1.03},{2.72,.66},{2.95,.34}},coatDeep[8][2]={{-1.0,.78},{-.2,.76},{.5,.66},{1.2,.66},{1.9,.75},{2.4,.62},{2.75,.42},{2.95,.32}};
static const double herWide[9][2]={{-1.9,1.22},{-.9,1.10},{-.2,.98},{.45,.78},{.95,.66},{1.55,.76},{2.0,.86},{2.45,.74},{2.8,.24}},herDeep[9][2]={{-1.9,1.05},{-.9,.80},{-.2,.68},{.45,.52},{.95,.46},{1.5,.56},{1.85,.62},{2.4,.42},{2.8,.24}};
static double Body(V p,double *high)
{
    V q=Untrunk(p); double w,d,k,bottom,top; *high=q.y;
    if(type==WOMAN) {                         /* the skirt swings with the legs, in folds */
        double f=clamp((-q.y)/1.9,0,1),mid=.5*(bone[0].b.z+bone[1].b.z); w=table(herWide,9,q.y); d=table(herDeep,9,q.y); bottom=-1.9; top=2.62;
        q.z-=f*mid*.3; k=1+f*.09*cos(7*atan2(q.x,q.z)); w*=k; d*=k*(1+f*.25);
    } else if(type==PLAYER) { w=table(coatWide,9,q.y); d=table(coatDeep,8,q.y); bottom=-.95; top=2.85; }
    else { w=table(manWide,9,q.y); d=table(manDeep,8,q.y); bottom=-.62; top=2.85; if(q.y<.1) { w+=.09; d+=.09; } }
    k=sqrt(q.x*q.x/(w*w)+q.z*q.z/(d*d)); return smax((k-1)*(w<d ? w : d),smax(bottom-q.y,q.y-top,.1),.12);
}
static double Head(V p,int *hair)
{
    V q=sub(p,headAt); double skull,jaw,d,h; *hair=0;
    skull=(len(v3(q.x/.45,(q.y-.10)/.52,(q.z+.06)/.56))-1)*.45; jaw=(len(v3(q.x/.33,(q.y+.27)/.36,(q.z-.10)/.40))-1)*.33; d=smin(skull,jaw,.18);
    { double nose=len(v3(q.x/.8,(q.y+.06)/1.3,q.z-.50))-.085; d=smin(d,nose,.08); }
    { double ear=len(v3((fabs(q.x)-.45)/.6,(q.y+.03),q.z+.02))-.11; if(ear<d) d=ear; }
    h=(len(v3(q.x/.51,(q.y-.14)/.55,(q.z+.12)/.60))-1)*.51;
    if(type==WOMAN) {                         /* down to the shoulder blades */
        double y=clamp(q.y,-1.35,.1),w=.52-.10*clamp((-y-.5)/.9,0,1),fall=(len(v3(q.x/w,(q.y-y)/.5,(q.z+.24+.10*(y+.0))/.36))-1)*.36; h=smin(h,fall,.15);
        h=smax(h,smin(q.z-.16,.42-q.y,.1)*-1<0 && q.z>.16 && q.y<.36 ? q.z-.16 : -9,.05);
    } else {
        double line=type==PLAYER ? -.42 : -.30;       /* the hair line behind, above the ears, over the forehead */
        double cut=q.z>.18 ? .34-q.y : q.z>-.10 ? .02+(q.z+.10)*1.1-q.y : line-q.y; h=smax(h,cut,.06);
    }
    if(type==RUNNER) {                        /* a cap */
        double cap=(len(v3(q.x/.53,(q.y-.20)/.50,(q.z+.05)/.62))-1)*.5; cap=smax(cap,.22-q.y,.04);
        { double brim=smax(smax(fabs(q.y-.25)-.05,len(v3(q.x/.46,0,(q.z-.40)/.62))*.5-.5,.05),.2-q.z,.05); if(brim<cap) cap=brim; }
        if(cap<d) { d=cap; *hair=2; }
    }
    if(h<d) { d=h; *hair=1; }
    return d;
}
static double Segment(const Bone *k,V p) { V ba=sub(k->b,k->a),pa=sub(p,k->a); double t=clamp(dot(pa,ba)/dot(ba,ba),0,1); return len(sub(pa,mul(ba,t)))-(k->ra+(k->rb-k->ra)*t); }
static double Field(V p,int *what)
{
    double d=99,best=99,e,y; int i,h,w=NONE,limb=-1; double part[5]={99,99,99,99,99};
    for(i=0;i<bones;i++) { e=Segment(&bone[i],p); part[bone[i].limb]=smin(part[bone[i].limb],e,.10); if(e<best) { best=e; w=bone[i].what; limb=bone[i].limb; } }
    for(i=0;i<5;i++) if(part[i]<d) d=part[i];
    e=Body(p,&y); if(e<best) { best=e; w=SHIRT; if(type>WOMAN && 0) w=PANTS; }
    { double legs=part[0]<part[1] ? part[0] : part[1],arms=part[2]<part[3] ? part[2] : part[3]; d=smin(e,arms,.16); d=smin(d,part[4],.10); if(legs<d) d=legs; }
    (void)limb; e=Head(p,&h); if(e<best) { best=e; w=h==1 ? HAIR : h==2 ? SHIRT : SKIN; }
    if(e<d) d=e;
    if(what) *what=w;
    return d;
}
typedef struct { int what; double v; } Hit;
static Hit hit(int w,double v) { Hit h; h.what=w; h.v=v; return h; }
static double Fold(double a,double b) { return sin(a*3.1+sin(b*2.3)*1.4)*sin(b*4.7+a*1.3); }
static Hit Surface(V p,V dir,double yaw)
{
    int w; double e=.015,d=Field(p,&w),q,light,close=0,rim,y; V n=norm(v3(Field(v3(p.x+e,p.y,p.z),0)-d,Field(v3(p.x,p.y+e,p.z),0)-d,Field(v3(p.x,p.y,p.z+e),0)-d)),s=norm(v3(-.18,.74,-.62)),sun,b; int i;
    { double c=cos(yaw),k=sin(yaw); sun=Turned(v3(s.x*c-s.z*k,s.y,s.x*k+s.z*c)); }
    b=Untrunk(p); y=b.y;
    if(lie && w==SHIRT && type!=WOMAN && y<-.05) w=PANTS;      /* no shirt seen from below */
    if(w==SHIRT || w==PANTS) {                /* folds: at the elbows, below the arms, behind the knees */
        double k=w==SHIRT ? .13 : .11; n=norm(add(n,v3(k*Fold(p.y*1.5,p.x*2+p.z),k*.7*Fold(p.x*2,p.y*1.9),k*Fold(p.y*1.7+1,p.z*2-p.x))));
    }
    for(i=1;i<=4;i++) { double h=.16*i,f=Field(add(p,mul(n,h)),0); close+=(h-f)*(i==1 ? 1.5 : i==2 ? .9 : .5); }
    close=clamp(1-close*.85,.18,1);
    q=dot(n,sun); if(q<0) q=0;
    /* Its own shadow: arms on the trunk, a leg on the other one, the head on the shoulders. */
    { double t=.12,k=1; for(i=0;i<14 && k>.02;i++) { double f=Field(add(p,mul(sun,t)),0); if(f*6/t<k) k=f*6/t; t+=clamp(f,.06,.4); if(t>4) break; } q*=.30+.70*clamp(k,0,1); }
    light=(.18+.20*(.5+.5*dot(n,Turned(v3(0,1,0)))))*close+.62*q*(.55+.45*close); rim=1+dot(n,dir); if(rim>0) light+=.10*pow(clamp(rim,0,1),3)*close;
    light=clamp(light,0,1.1);
    { V h=sub(p,headAt); if(w==SKIN && len(h)<.9) {        /* the face: brows and eyes, the mouth; glasses for the sun */
        if(h.z>.22) {
            if((type==GUY || type==RUNNER) && h.y>-.02 && h.y<.17 && fabs(h.x)<.42) return hit(DARKER,fabs(h.x)<.06 ? .3 : .05+.5*(h.y>.12 && h.x<0));
            if(h.y>.02 && h.y<.12 && fabs(fabs(h.x)-.17)<.09) return hit(DARKER,.1);
            if(h.y>.15 && h.y<.20 && fabs(fabs(h.x)-.18)<.12) light*=.5;
            if(fabs(h.y+.32)<.035 && fabs(h.x)<.14) return hit(type==WOMAN ? SHIRT : SKIN,.3);
        } } }
    if(type==PLAYER && w==SHIRT) {            /* the jacket: seams, vents, lapels over a white shirt */
        double x=b.x; int arm=len(sub(p,Trunk(0,1.4,0)))>0 && fabs(x)>1.22;
        if(!arm && b.z<0) { if(fabs(x)<.045 && y>-.95 && y<2.4) light*=y<-.05 ? .35 : .70; if(fabs(fabs(x)-.62)<.04 && y<-.1) light*=.6; if(y>2.42 && y<2.50) light*=.6; }
        if(!arm && b.z>0) { double v=.12+(y+.1)*.17; if(y>-.1 && fabs(x)<v*.9) return hit(SHOE,.55+.5*light); if(y>-.1 && fabs(x)<v+.16) light*=1.12; if(y<=-.1 && fabs(x)<.05) light*=.4; if(fabs(y-.15)<.05 && fabs(fabs(x)-.62)<.28) light*=.6; }
    }
    if(type==GUY && w==SHIRT) {               /* palms and flowers printed on it */
        double u=b.x*2.1+floor(y*1.45)*.9,v=y*1.45,k=hypot(u-floor(u)-.5,v-floor(v)-.5); if(k<.30 && y<2.6) light+=k<.12 ? .30 : .20; else if(fabs(b.x)<.04 && b.z>0) light*=.6;
        if(y>2.55) light*=1.1;
    }
    if(type==RUNNER && w==SHIRT) { if(b.z<0 && y>1.2 && y<2.0 && fabs(b.x)<.5) light*=(fabs(b.x)>.12 && fabs(b.x)<.42) || y>1.8 ? .55 : 1; if(fabs(y-1.0)<.10 && len(sub(p,headAt))>1.2 && fabs(b.x)<1.2) light*=1.35; }
    if(type==RUNNER && w==PANTS && fabs(b.x)>.99) return hit(SHOE,.5+.5*light);
    if(type==WOMAN && w==SHIRT) { if(fabs(y-.92)<.13) light*=.45; if(b.z<0 && y>2.0 && fabs(b.x)<.45-(2.62-y)*.4) return hit(SKIN,light); }
    if(type==GUY && w==PANTS && b.z<0 && y>-1.0 && y<-.55 && fabs(fabs(b.x)-.48)<.27) light*=fabs(y+.58)<.04 || fabs(fabs(b.x)-.48)>.23 ? .6 : 1.08;       /* pockets */
    if(w==HAIR) { double k=dot(norm(add(sun,mul(dir,-1))),n); light=light*.55+.55*pow(clamp(k,0,1),14)+.10*sin(atan2(p.x-headAt.x,p.z-headAt.z)*14+p.y*3); }
    if(w==SHOE) light=.35+.65*light;
    return hit(w,light);
}
static Hit Ray(V from,V to,double yaw)
{
    V eye=lie ? add(Turned(from),v3(0,4.3,-.70)) : from,dir=Turned(to);
    double t,t0=0,far=1e9; int i; V p; const double o[3]={eye.x,eye.y,eye.z},d[3]={dir.x,dir.y,dir.z},mn[3]={-3.6,-.1,-3.2},mx[3]={3.6,9.2,3.2};
    for(i=0;i<3;i++) { double k=d[i]==0 ? 1e-9 : d[i],u=(mn[i]-o[i])/k,v=(mx[i]-o[i])/k; if(u>v) { double s=u; u=v; v=s; } if(u>t0) t0=u; if(v<far) far=v; }
    if(t0<far) for(t=t0,i=0;t<far && i<160;i++) {
        double f; p=add(eye,mul(dir,t)); f=Field(p,0); if(f<.004) return Surface(p,dir,yaw);
        t+=f*.75>.006 ? f*.75 : .006;
    }
    if(to.y<0) {                              /* where it stands: dark around the feet; where it lies: around all of it */
        double x,z,k=0; t=-from.y/to.y; x=from.x+to.x*t; z=from.z+to.z*t;
        if(lie) return hit(SHADOW,1-step(.75,1.7,hypot(x+.25,z-clamp(z,-3.6,3.6))));
        for(i=0;i<2;i++) { double a=hypot((x-footAt[i].x)/.62,(z-footAt[i].z-.35)/1.0),s=1-step(.3,1.35,a); s*=clamp(1.25-footAt[i].y*.8,0,1); if(s>k) k=s; }
        return hit(SHADOW,k);
    }
    return hit(NONE,0);
}
static int Level(const double *at,int n,double v) { int i=0; while(i<n-1 && v>(at[i]+at[i+1])/2) i++; return i; }
/* 0 clear, 1 black, 2 to 4 skin, 5 to 8 the upper clothes, 9 to 11 the lower ones, 12 and 13 hair, 14 white, 15 shade */
static int Colour(int what,double v)
{
    static const double skin[3]={.22,.52,.90},shirt[5]={.05,.27,.50,.73,1.06},pants[4]={.08,.33,.62,.98},hair[3]={.12,.44,.98}; int i;
    switch(what) {
    case SKIN: return 2+Level(skin,3,v);
    case SHIRT: i=Level(shirt,5,v); return i ? 4+i : type==PLAYER || type==WOMAN ? 5 : 1;
    case PANTS: i=Level(pants,4,v); return i ? 8+i : 1;
    case HAIR: i=Level(hair,3,v); return i==0 ? 1 : 11+i;
    case SHOE: return v>.50 ? 14 : 15;
    case DARKER: return v>.33 ? 15 : 1;
    default: return v>.45 ? 15 : 0;
    }
}
#define W 128
#define H 128
/* people TYPE  then lines "distance yaw phase" on the standard input; out as in cars.c. */
int main(int argc,char **argv)
{
    double far,turn; int phase; static unsigned char pic[H][W];
    if(argc<2) return 1;
    type=atoi(argv[1]);
    while(scanf("%lf %lf %d",&far,&turn,&phase)==3) {
        double yaw=turn*M_PI/512,cy=cos(yaw),sy=sin(yaw); int x,y,i,j,k,x0=W,x1=-1,y0=H,y1=-1,base=(int)floor(EYE*FOCAL/far+.5)-96; V eye=v3(far*sy,EYE,-far*cy);
        const int N=far<40 ? 6 : 8,reach=phase==LYING ? 5 : 3,wide=(int)(reach*FOCAL/(far-reach))+2,high=(int)(9.4*FOCAL/(far-3))+3,below=(int)(EYE*FOCAL/(far-reach)-EYE*FOCAL/far)+3; Pose(phase);
        for(y=0;y<H;y++) for(x=0;x<W;x++) {
            if(x<W/2-wide || x>W/2+wide || y<96-high || y>96+below) { pic[y][x]=0; continue; }
            double sum[KINDS]={0},cnt[KINDS]={0},all=0,light=0; int best=0;
            for(j=0;j<N;j++) for(i=0;i<N;i++) {
                double u=((x+(i+.5)/N)-W/2)/FOCAL,v=-(base+y+(j+.5)/N)/FOCAL; V d=norm(v3(u*cy-sy,v,u*sy+cy)); Hit h=Ray(eye,d,yaw); cnt[h.what]++; sum[h.what]+=h.v;
            }
            for(k=1;k<SHADOW;k++) { all+=cnt[k]; light+=sum[k]; if(cnt[k]>cnt[best] || !best) best=k; }
            if(all<N*N*.42) pic[y][x]=(unsigned char)Colour(SHADOW,cnt[SHADOW] ? sum[SHADOW]/(N*N) : 0);
            else pic[y][x]=(unsigned char)Colour(best,sum[best]/cnt[best]*.8+light/all*.2);
            if(pic[y][x]) { if(x<x0) x0=x; if(x>x1) x1=x; if(y<y0) y0=y; if(y>y1) y1=y; }
        }
        if(x1<0) { x0=x1=W/2; y0=y1=96; }
        printf("%g %g %d %d %d %d %d ",far,turn,phase,x0-W/2,y0+base,x1-x0+1,y1-y0+1);
        for(y=y0;y<=y1;y++) for(x=x0;x<=x1;x++) putchar('a'+pic[y][x]);
        putchar('\n'); fflush(stdout);
    }
    return 0;
}
