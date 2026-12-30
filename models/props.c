/* What stands around in CityDrive as 3D models, painted on the computer into small pictures: a sunshade with two loungers, the
 * crown of a palm, that of a leafy tree. people.py runs this. Lengths in units of the game (21 cm). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define EYE 17.0
#define FOCAL 125.0
typedef struct { double x,y,z; } V;
static V v3(double x,double y,double z) { V v; v.x=x; v.y=y; v.z=z; return v; }
static V add(V a,V b) { return v3(a.x+b.x,a.y+b.y,a.z+b.z); }
static V mul(V a,double k) { return v3(a.x*k,a.y*k,a.z*k); }
static double dot(V a,V b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
static V norm(V a) { return mul(a,1/sqrt(dot(a,a)+1e-12)); }
static V cross(V a,V b) { return v3(a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x); }
static double clamp(double v,double a,double b) { return v<a ? a : v>b ? b : v; }
static double max2(double a,double b) { return a>b ? a : b; }
static double noise(int n) { n=(n<<13)^n; return 1-((n*(n*n*15731+789221)+1376312589)&0x7fffffff)/1073741824.0; }     /* -1 to 1 */
/* ---- the sunshade ---- */
enum { NONE, CLOTH, WHITE, METAL, SHADOW, KINDS };
#define RIM 5.7
#define TOP 11.0
static double Roof(double r) { return TOP-.15*r-.036*r*r; }
static double Field(V p,int *what)
{
    double r=hypot(p.x,p.z),a=atan2(p.z,p.x),rim=RIM-.35*fabs(sin(a*4)),d,best; int w=CLOTH; const double x=fabs(p.x)-3.3;
    d=max2(fabs(p.y-Roof(r))-.10,r-rim); best=max2(max2(r-rim,rim-.14-r),fabs(p.y-Roof(rim)+.35)-.45); if(best<d) d=best;           /* the cloth and its hem */
    best=max2(r-.14,p.y-TOP-.35); if(best<d) { d=best; w=METAL; }
    /* loungers, the head at the pole's far side */
    { double seat=max2(max2(fabs(x)-1.45,fabs(p.y-1.55)-.16),fabs(p.z+1.1)-2.9),t=(p.z-1.8),slope=1.55+t*.75,back=max2(max2(fabs(x)-1.45,fabs(p.y-slope)-.20),fabs(p.z-3.1)-1.3),leg=max2(max2(fabs(fabs(x)-1.25)-.14,fabs(fabs(p.z+.6)-2.6)-.14),p.y-1.5),towel=max2(max2(fabs(x)-1.05,fabs(p.y-1.72)-.08),fabs(p.z+.7)-2.4);
      if(seat<d) { d=seat; w=WHITE; } if(back<d) { d=back; w=WHITE; } if(leg<d) { d=leg; w=METAL; } if(towel<d) { d=towel; w=p.x>0 ? CLOTH : WHITE; if(p.x<0) d=towel; } }
    if(what) *what=w;
    return d;
}
static V sunFor(double yaw) { V s=norm(v3(-.25,.80,-.50)); double c=cos(yaw),k=sin(yaw); return v3(s.x*c-s.z*k,s.y,s.x*k+s.z*c); }
static double Lit(V p,V sun) { double t=.25; int i; for(i=0;i<40;i++) { double f=Field(add(p,mul(sun,t)),0); if(f<.02) return 0; t+=f*.6>.06 ? f*.6 : .06; if(t>14) break; } return 1; }
typedef struct { int what; double v; } Hit;
static Hit hit(int w,double v) { Hit h; h.what=w; h.v=v; return h; }
static Hit Ray(V eye,V dir,double yaw)
{
    double t,t0=0,far=1e9; int i,w; V p,sun=sunFor(yaw); const double o[3]={eye.x,eye.y,eye.z},d[3]={dir.x,dir.y,dir.z},mn[3]={-6,-.05,-6},mx[3]={6,12,6};
    for(i=0;i<3;i++) { double k=d[i]==0 ? 1e-9 : d[i],u=(mn[i]-o[i])/k,v=(mx[i]-o[i])/k; if(u>v) { double s=u; u=v; v=s; } if(u>t0) t0=u; if(v<far) far=v; }
    if(t0<far) for(t=t0,i=0;t<far && i<400;i++) {
        double f; p=add(eye,mul(dir,t)); f=Field(p,&w);
        if(f<.012) {
            double e=.02,q,light; V n=norm(v3(Field(v3(p.x+e,p.y,p.z),0)-f,Field(v3(p.x,p.y+e,p.z),0)-f,Field(v3(p.x,p.y,p.z+e),0)-f)); q=dot(n,sun); if(q<0) q=0;
            if(q>0 && p.y<8) q*=Lit(add(p,mul(n,.05)),sun);
            light=.30+.14*n.y+.60*q;
            if(w==CLOTH && p.y>6) {
                double a=atan2(p.z,p.x)/(M_PI/4)+16.5,s=a-floor(a); if(((int)floor(a))&1) w=WHITE;
                light*=.86+.14*cos((s-.5)*M_PI)*1.2; if(s<.05 || s>.95) light*=.75;          /* the ribs */
                if(dot(n,dir)>0 || n.y<-.2) light=.28;
            }
            return hit(w,light);
        }
        t+=f*.55>.02 ? f*.55 : .02;
    }
    if(dir.y<0) { t=-eye.y/dir.y; p=add(eye,mul(dir,t)); if(fabs(p.x)<12 && fabs(p.z)<14) return hit(SHADOW,1-Lit(v3(p.x,.02,p.z),sun)); }
    return hit(NONE,0);
}
static int Level(const double *at,int n,double v) { int i=0; while(i<n-1 && v>(at[i]+at[i+1])/2) i++; return i; }
/* 0 clear, 1 black, 2 to 5 the cloth, 6 to 9 white, 10 and 11 metal, 15 the shade on the sand */
static int Colour(int what,double v)
{
    static const double cloth[4]={.22,.48,.76,1.02},metal[2]={.3,.8};
    switch(what) { case CLOTH: return 2+Level(cloth,4,v); case WHITE: return 6+Level(cloth,4,v); case METAL: return 10+Level(metal,2,v); default: return v>.5 ? 15 : 0; }
}
#define W 128
#define H 160
static void Shades(void)
{
    double far,turn; int phase; static unsigned char pic[H][W]; const int N=7;
    while(scanf("%lf %lf %d",&far,&turn,&phase)==3) {
        double yaw=turn*M_PI/512,cy=cos(yaw),sy=sin(yaw); int x,y,i,j,k,x0=W,x1=-1,y0=H,y1=-1,base=(int)floor(EYE*FOCAL/far+.5)-100; V eye=v3(far*sy,EYE,-far*cy);
        for(y=0;y<H;y++) for(x=0;x<W;x++) {
            double sum[KINDS]={0},cnt[KINDS]={0},all=0; int best=0;
            if(fabs(x-W/2.)>12*FOCAL/(far-6)+2 || y<100-13*FOCAL/(far-6)-3 || y>100+EYE*FOCAL/(far-8)-EYE*FOCAL/far+3) { pic[y][x]=0; continue; }
            for(j=0;j<N;j++) for(i=0;i<N;i++) { double u=((x+(i+.5)/N)-W/2)/FOCAL,v=-(base+y+(j+.5)/N)/FOCAL; V d=norm(v3(u*cy-sy,v,u*sy+cy)); Hit h=Ray(eye,d,yaw); cnt[h.what]++; sum[h.what]+=h.v; }
            for(k=1;k<SHADOW;k++) { all+=cnt[k]; if(!best || cnt[k]>cnt[best]) best=k; }
            pic[y][x]=(unsigned char)(all<N*N*.40 ? Colour(SHADOW,cnt[SHADOW] ? sum[SHADOW]/(N*N) : 0) : Colour(best,sum[best]/cnt[best]));
            if(pic[y][x]) { if(x<x0) x0=x; if(x>x1) x1=x; if(y<y0) y0=y; if(y>y1) y1=y; }
        }
        printf("%g %g %d %d %d %d %d ",far,turn,phase,x0-W/2,y0+base,x1-x0+1,y1-y0+1);
        for(y=y0;y<=y1;y++) for(x=x0;x<=x1;x++) putchar('a'+pic[y][x]);
        putchar('\n'); fflush(stdout);
    }
}
/* ---- crowns ---- made from thousands of leaves, seen a little from below (palm) or straight on */
#define BIG 972                               /* 18 pixels for one of the largest picture */
static float deep[BIG][BIG],tone[BIG][BIG]; static unsigned char kindOf[BIG][BIG];
static double tilt; static V light;
static void Dab(V p,double r,double v,int kind)       /* a round spot; the picture is 2 units wide, x to the right, y up */
{
    double y=p.y*cos(tilt)-p.z*sin(tilt),z=p.y*sin(tilt)+p.z*cos(tilt); int cx=(int)((p.x+1)*BIG/2),cy=(int)((1-y)*BIG/2),k=(int)(r*BIG/2+.5),i,j;
    for(j=-k;j<=k;j++) for(i=-k;i<=k;i++) if(i*i+j*j<=k*k+k && cx+i>=0 && cx+i<BIG && cy+j>=0 && cy+j<BIG && z<deep[cy+j][cx+i]) { deep[cy+j][cx+i]=(float)z; tone[cy+j][cx+i]=(float)v; kindOf[cy+j][cx+i]=(unsigned char)kind; }
}
static void Palm(void)
{
    /* Leaves: how far to the side and away they reach, how steeply they rise, how much they bend down. */
    static const double leaf[13][4]={{.97,.10,.72,.94},{-.96,.12,.70,.90},{.80,-.10,1.22,.98},{-.84,-.05,1.18,.92},{.46,.15,1.46,.86},{-.36,.10,1.44,.78},{.24,.20,1.36,.62},
        {.86,-.20,.24,1.02},{-.84,-.22,.20,.98},{.50,-.35,.06,.94},{-.54,-.32,.08,.98},{.10,-.40,.20,.92},{-.16,-.30,1.30,1.10}};
    int f,n=0; tilt=0; light=norm(v3(-.45,.72,-.52));
    for(f=0;f<13;f++) {
        double t; V dir=v3(leaf[f][0],0,leaf[f][1]),side=norm(v3(-leaf[f][1],0,leaf[f][0])),last=v3(0,0,0);
        for(t=.04;t<=1;t+=.0035,n++) {
            V p=add(mul(dir,t-.06*t*t*t),v3(0,.02+leaf[f][2]*t-leaf[f][3]*t*t,0)),along=norm(add(p,mul(last,-1))); double wide=.165*pow(sin(M_PI*clamp(t*.86+.06,0,1)),.7); int s; last=p;
            Dab(p,.012*(1.5-t),p.x<.2 ? 1.0 : .66,1);
            if(n%4==0) for(s=-1;s<=1;s+=2) {          /* leaflets: out and forward, hanging down */
                V out=norm(add(add(mul(side,s*.45),mul(along,.62)),v3(0,(s>0 ? -.75 : -.35)-.2*t+.12*noise(n*7+s),0))),normal=norm(cross(out,along)); double u,len=wide*(1+.18*noise(n*3+s)),l; if(normal.y<0) normal=mul(normal,-1);
                l=dot(normal,light); l=.20+.66*(l>0 ? l : 0)+.12*noise(n+s*31)+(p.x<.1 ? .14 : 0)+.06*p.y+(s<0 ? .10 : -.06)-(leaf[f][2]<.4 ? .12 : 0);
                for(u=0;u<=1;u+=.03) { V q=add(add(p,mul(out,len*u)),v3(0,-.35*u*u*len,0)); Dab(q,.0095*(1-u*.6),l*(1-.15*u),1); }
            }
        }
    }
    for(f=0;f<9;f++) { double a=f*.7; V c=v3(.075*cos(a),.02-.03*(f&1),.075*sin(a)); Dab(add(c,v3(0,0,-.05)),.040,.35,2); Dab(add(c,v3(-.012,.014,-.06)),.016,.85,2); }       /* coconuts */
}
static void Leafy(void)
{
    static const double blob[11][4]={{0,.10,0,.52},{-.46,-.05,.05,.38},{.46,-.08,0,.38},{-.22,.42,.05,.40},{.26,.40,0,.40},{0,-.16,-.30,.40},{-.38,.22,-.30,.33},{.36,.18,-.30,.34},{0,.62,0,.30},{-.55,-.28,-.05,.24},{.56,-.30,-.05,.24}};
    int i,n; tilt=.12; light=norm(v3(-.45,.75,-.50)); srand(3);
    for(i=0;i<11;i++) for(n=0;n<2600;n++) {
        double u=rand()/(double)RAND_MAX*2-1,a=rand()/(double)RAND_MAX*2*M_PI,s=sqrt(1-u*u),r=blob[i][3]*(.84+.20*rand()/(double)RAND_MAX),l,in=1; V d=v3(s*cos(a),u,s*sin(a)),p; int k;
        p=add(v3(blob[i][0]*.98,blob[i][1]*.98-.03,blob[i][2]),mul(d,r));
        for(k=0;k<11;k++) if(k!=i) { double q=sqrt((p.x-blob[k][0])*(p.x-blob[k][0])+(p.y-blob[k][1])*(p.y-blob[k][1])+(p.z-blob[k][2])*(p.z-blob[k][2]))/blob[k][3]; if(q<in) in=q; }
        l=dot(d,light); l=.22+.62*(l>0 ? l : 0)+.16*(p.y+.4)+.16*noise(n+i*2600); l*=.45+.55*clamp((in-.55)/.45,0,1); Dab(p,.022+.012*noise(n*5+i),l,1);
    }
}
/* crown KIND: 18 pictures, 3 to 54 pixels wide. 1 black, 2 to 5 the leaves from dark to bright, 6 and 7 nuts */
static void Crown(int kind)
{
    static const double at[5]={.10,.30,.52,.76,1.02}; int s,x,y,i,j;
    for(y=0;y<BIG;y++) for(x=0;x<BIG;x++) deep[y][x]=99;
    if(kind) Palm(); else Leafy();
    for(s=3;s<=54;s+=3) {
        int cell=BIG/s; printf("%d %d %d %d %d %d %d ",s,kind,0,0,0,s,s);
        for(y=0;y<s;y++) for(x=0;x<s;x++) {
            double sum=0,nut=0,nuts=0,edge=0; int cnt=0,c;
            for(j=0;j<cell;j++) for(i=0;i<cell;i++) { int yy=y*cell+j,xx=x*cell+i; if(deep[yy][xx]<50) { if(kindOf[yy][xx]==2) { nuts++; nut+=tone[yy][xx]; } else { cnt++; sum+=tone[yy][xx]; } } }
            edge=(cnt+nuts)/(double)(cell*cell);
            if(edge<(kind ? .34 : .5)) c=0; else if(nuts>cnt) c=nut/nuts>.6 ? 7 : 6; else c=1+Level(at,5,sum/cnt);
            putchar('a'+c);
        }
        putchar('\n');
    }
}
int main(int argc,char **argv) { if(argc>2 && !strcmp(argv[1],"crown")) Crown(atoi(argv[2])); else Shades(); return 0; }
