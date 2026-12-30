/* Puts the scenes of scenes.c together: a Palm m130 with the game on its display, a camera that goes into it and out
 * again, words. film DIR STEP [FIRST LAST]: every STEPth of 50 pictures a second, 1440 x 1080, three bytes a pixel, to the
 * standard output. DIR: the scenes and "palette" (2 moods x 64 states x 3). A bar of the music takes 120 pictures. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define W 1440
#define H 1080
#define DOT 6                     /* a pixel of the Palm, close by */
#define BAR 120
#define SHOT 25604L
typedef unsigned char Byte;
typedef struct { double r,g,b; } Rgb;
static Byte pal[2][64][3],*scene[16],out[H][W][3]; static long length[16];
static Byte screen[160][160][3]; static unsigned keys;
/* ---- when what ---- */
enum { MENU, BRIDGE, BEACH, TOWNS, SWAP, MAP, DUSK, NEON, TURN, LAST, LOGO, SCENES };
static const char *const name[SCENES]={"menu","bridge","beach","downtown","swap","map","dusk","neon","turn","last","logo"};
static const struct { int scene,bars,from; const char *word,*word2; int second; } cut[]={
    {MENU,2,0,0,0,0}, {BRIDGE,2,0,"GOLDEN HOUR",0,0}, {BEACH,1,0,"BEACHSIDE",0,0}, {TOWNS,1,0,"DOWNTOWN",0,0}, {SWAP,2,0,"SEE A BETTER CAR?","TAKE IT.",72},
    {MAP,1,0,"THE WHOLE TOWN IN 3D",0,0}, {DUSK,1,0,"THE SUN GOES DOWN...",0,0}, {NEON,1,0,"...THE NEON COMES ON",0,0}, {TURN,1,0,0,0,0}, {LAST,2,0,0,0,0} };
#define CUTS ((int)(sizeof cut/sizeof *cut))
/* ---- letters ---- 5 x 7, a byte for a column, from the space to Z */
static const Byte font[59][5]={ {0,0,0,0,0},{0,0,0x5F,0,0},{0,7,0,7,0},{0x14,0x7F,0x14,0x7F,0x14},{0x24,0x2A,0x7F,0x2A,0x12},{0x23,0x13,8,0x64,0x62},{0x36,0x49,0x56,0x20,0x50},{0,8,7,3,0},{0,0x1C,0x22,0x41,0},{0,0x41,0x22,0x1C,0},
    {0x2A,0x1C,0x7F,0x1C,0x2A},{8,8,0x3E,8,8},{0,0x40,0x30,0,0},{8,8,8,8,8},{0,0x60,0x60,0,0},{0x20,0x10,8,4,2},{0x3E,0x51,0x49,0x45,0x3E},{0,0x42,0x7F,0x40,0},{0x72,0x49,0x49,0x49,0x46},{0x21,0x41,0x49,0x4D,0x33},{0x18,0x14,0x12,0x7F,0x10},
    {0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x31},{0x41,0x21,0x11,9,7},{0x36,0x49,0x49,0x49,0x36},{0x46,0x49,0x49,0x29,0x1E},{0,0,0x14,0,0},{0,0x40,0x34,0,0},{0,8,0x14,0x22,0x41},{0x14,0x14,0x14,0x14,0x14},{0,0x41,0x22,0x14,8},{2,1,0x59,9,6},
    {0x3E,0x41,0x5D,0x59,0x4E},{0x7C,0x12,0x11,0x12,0x7C},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},{0x7F,0x41,0x41,0x41,0x3E},{0x7F,0x49,0x49,0x49,0x41},{0x7F,9,9,9,1},{0x3E,0x41,0x41,0x51,0x73},{0x7F,8,8,8,0x7F},{0,0x41,0x7F,0x41,0},
    {0x20,0x40,0x41,0x3F,1},{0x7F,8,0x14,0x22,0x41},{0x7F,0x40,0x40,0x40,0x40},{0x7F,2,0x1C,2,0x7F},{0x7F,4,8,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},{0x7F,9,9,9,6},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,9,0x19,0x29,0x46},{0x26,0x49,0x49,0x49,0x32},{3,1,0x7F,1,3},
    {0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},{0x63,0x14,8,0x14,0x63},{3,4,0x78,4,3},{0x61,0x59,0x49,0x4D,0x43} };
typedef void (*Plot)(int x, int y, const Byte *c);
static void OnScreen(int x, int y, const Byte *c) { if(x>=0 && y>=0 && x<160 && y<160) memcpy(screen[y][x],c,3); }
static void OnFilm(int x, int y, const Byte *c) { int i,j; if(x>=0 && y>=0 && x<W/DOT && y<H/DOT) for(j=0;j<DOT;j++) for(i=0;i<DOT;i++) memcpy(out[y*DOT+j][x*DOT+i],c,3); }
#define STEP_OF(c) ((c)==' ' || (c)=='.' ? 4 : 7)
static int Wide(const char *s, int n) { int w=0; for(;n>0;n--,s++) w+=STEP_OF(*s); return w; }
static int Ink(const char *s, int n, int x, int y)      /* bold: every letter 6 wide, 7 from one to the next, a space 4 */
{
    int k=0,c=x; if(x<0 || y<0 || y>6) return 0;
    for(;k<n && c>=STEP_OF(s[k]);k++) c-=STEP_OF(s[k]);
    if(k>=n) return 0;
    if(s[k]=='.') c+=2;
    { const Byte *f=font[(s[k]<' ' || s[k]>'Z' ? '?' : s[k])-' ']; return ((c<5 ? f[c]>>y&1 : 0) | (c>0 && c<6 ? f[c-1]>>y&1 : 0)); }
}
/* n letters of s, "size" times larger; from top to bottom in two colours, with a dark edge and a shadow. */
static void Words(Plot put, const char *s, int n, int x, int y, int size, const Byte *top, const Byte *low, const Byte *shade)
{
    static const Byte dark[3]={24,14,44}; int i,j,w=Wide(s,n)*size,dx,dy;
    for(j=-1;j<=7*size+size;j++) for(i=-1;i<=w+size;i++) {
        int near=0; if(i>=0 && j>=0 && Ink(s,n,i/size,j/size)) { put(x+i,y+j,j/size<3 ? top : low); continue; }
        if(i>=size && j>=size && Ink(s,n,(i-size)/size,(j-size)/size)) { put(x+i,y+j,shade); continue; }
        for(dy=-1;dy<=1 && !near;dy++) for(dx=-1;dx<=1;dx++) { int a=i+dx,b=j+dy; if(a>=0 && b>=0 && Ink(s,n,a/size,b/size)) { near=1; break; } }
        if(near) put(x+i,y+j,dark);
    }
}
static const Byte cream[3]={255,238,204},peach[3]={255,186,138},pink[3]={255,60,120},cyan[3]={98,214,226},white[3]={255,255,255};
/* ---- the Palm ---- millimetres; its display is 52 x 52, its middle at 0, 0 */
#define MM (160*DOT/52.)
#define BODY_W 77.
#define TOP (-38.5)
#define BASE 83.
static double Round(double x, double y, double cx, double cy, double w, double h, double r)     /* distance to a rectangle with round corners */
{
    double a=fabs(x-cx)-w/2+r,b=fabs(y-cy)-h/2+r,p=a>0 ? a : 0,q=b>0 ? b : 0; return sqrt(p*p+q*q)+(a>b ? (a<0 ? a : 0) : (b<0 ? b : 0))-r;
}
static Rgb Of(double r, double g, double b) { Rgb c; c.r=r; c.g=g; c.b=b; return c; }
static Rgb Mix(Rgb a, Rgb b, double t) { return Of(a.r+(b.r-a.r)*t,a.g+(b.g-a.g)*t,a.b+(b.b-a.b)*t); }
static const double button[4]={-27.5,-15.5,15.5,27.5};
#define BUTTONS 66.
static int Picture(int k, double x, double y)           /* on the buttons: calendar, telephone, list, note */
{
    static const char *const p[4][7]={ {"#######","#.....#","#######","#.#.#.#","#######","#.#.#.#","#######"},{".#####.","#######","##...##","..###..",".#####.",".##.##.",".#####."},{"#.#####",".......","#.#####",".......","#.#####",".......","#.#####"},{"#####..","#...##.","#.#..##","#..#..#","#...#.#","#.....#","#######"} };
    int i=(int)floor(x/.72+3.5),j=(int)floor(y/.72+3.5); return i>=0 && j>=0 && i<7 && j<7 && p[k][j][i]=='#';
}
static Rgb Device(double x, double y, unsigned down, double *solid)
{
    double d=Round(x,y,0,(TOP+BASE)/2,BODY_W,BASE-TOP,10),e,t=(y-TOP)/(BASE-TOP); Rgb c; int k;
    *solid=d<0; if(d>=0) return Of(0,0,0);
    c=Mix(Of(74,76,96),Of(40,38,56),floor(t*10)/10);
    if(d>-1.1) c=x<-20 ? Of(214,72,150) : x>20 ? Of(70,170,200) : Mix(Of(214,72,150),Of(70,170,200),floor((x+20)/40*8)/8);         /* the light of the town on its edge */
    else if(d>-2.0) c=Of(98,100,122);
    e=Round(x,y,0,13.2,61,86,4); if(e<.7 && e>=0) c=Of(26,24,38); if(e<0) {
        c=Of(17,15,27);
        if(fabs(x)<26 && y>30 && y<53.5) {                  /* where one writes */
            c=Of(112,118,124); if(fabs(x)<16.5 && y>31 && y<52.5) { c=Of(138,146,150); if(fabs(x-5)<.2) c=Of(84,88,98); }
            for(k=0;k<4;k++) { double u=x-(k&1 ? 21.2 : -21.2),v=y-(k&2 ? 47.3 : 36.2),r=sqrt(u*u+v*v); if(r<3.6) c=r>3 ? Of(84,88,98) : Of(150,158,162); if((k==0 && v<1.6 && v>-1.8 && fabs(u)<(v<0 ? v+1.9 : 1.2)) || (k==1 && fabs(u)<1.5 && fabs(v)<1.8 && ((int)floor(v*2+20)&1)) || (k==2 && fabs(u)<1.4 && fabs(v)<1.8 && (v<-.8 || (((int)floor(u*2+20)&1) && ((int)floor(v*2+20)&1)))) || (k==3 && ((r>1.0 && r<1.7 && u<1 && v<1) || (fabs(u-v)<.5 && u>.7 && u<2)))) c=Of(62,64,78); }
        }
    }
    for(k=0;k<4;k++) {
        double u=x-button[k],v=y-BUTTONS,r=sqrt(u*u+v*v); int lit=(down>>k)&1; Rgb glow=k<2 ? Of(255,70,130) : Of(90,214,230);
        if(r<5.4) { c=r>4.8 ? Of(26,24,38) : lit ? glow : r>4.1 ? (v<0 ? Of(196,198,212) : Of(116,116,138)) : Of(158,160,178); if(r<4.1 && Picture(k,u,v)) c=lit ? Of(255,255,255) : Of(64,62,84); }
        else if(lit && r<9 && d<-2) c=Mix(glow,c,floor((r-5.4)/3.6*4)/4*.75+.25);
    }
    e=Round(x,y,0,BUTTONS,9.5,15,4.7); if(e<0) { int lit=(down>>4)&1; c=e>-.7 ? Of(26,24,38) : lit && y<BUTTONS ? Of(255,226,130) : e>-1.5 ? (y<BUTTONS ? Of(196,198,212) : Of(116,116,138)) : Of(158,160,178);
        if(fabs(y-BUTTONS)<.35) c=Of(88,88,108); { double v=fabs(y-BUTTONS)-2.6; if(v>0 && v<2 && fabs(x)<2-v) c=Of(64,62,84); } }
    { double u=x-24,v=y+33.2; if(fabs(v)<1.1 && fabs(u)<4.5) c=Of(150,152,170); }        /* power */
    return c;
}
#define TX ((int)(BODY_W*MM)+8)
#define TY ((int)((BASE-TOP)*MM)+8)
static Byte *body[2];             /* the Palm close by, 4 bytes a pixel */
static void Cast(void)
{
    int x,y,i,j; body[0]=malloc((size_t)TX*TY*4);
    for(y=0;y<TY;y++) for(x=0;x<TX;x++) {
        double a=0,s; Rgb c=Of(0,0,0); Byte *p=body[0]+((size_t)y*TX+x)*4;
        for(j=0;j<3;j++) for(i=0;i<3;i++) { Rgb q=Device((x-4+(i+.5)/3)/MM-BODY_W/2,(y-4+(j+.5)/3)/MM+TOP,0,&s); if(s) { c.r+=q.r; c.g+=q.g; c.b+=q.b; a++; } }
        if(a) { p[0]=(Byte)(c.r/a); p[1]=(Byte)(c.g/a); p[2]=(Byte)(c.b/a); } else p[0]=p[1]=p[2]=0;
        p[3]=(Byte)(a*255/9);
    }
}
/* ---- behind it ---- an evening of 1986, in the pixels of the Palm */
static const int bayer[4][4]={{0,8,2,10},{12,4,14,6},{3,11,1,9},{15,7,13,5}};
static void Evening(double t)
{
    static const Byte sky[9][3]={{18,12,40},{26,15,54},{38,19,70},{56,24,86},{82,31,100},{118,42,112},{160,56,118},{206,78,120},{246,118,120}}; int x,y; const int hz=112;
    for(y=0;y<H/DOT;y++) for(x=0;x<W/DOT;x++) {
        Byte c[3]; if(y<hz) {
            double v=pow(y/(double)hz,1.5)*8; int k=(int)v; if(k<8 && v-k>(bayer[y&3][x&3]+.5)/16) k++; memcpy(c,sky[k],3);
            if(y<70 && (x*7919+y*104729+(x*y)*31)%1013==5) { c[0]=c[1]=220; c[2]=255; }
            { double dx=x+.5-177,dy=y+.5-104,r=sqrt(dx*dx+dy*dy); if(r<44 && !(y>84 && ((y-84)%7)<1+(y-84)/7)) { double q=(y-60)/52.*5; int i=(int)q; static const Byte sun[6][3]={{255,238,170},{255,214,140},{255,176,120},{255,132,116},{252,92,120},{232,60,128}}; if(i<5 && q-i>(bayer[y&3][x&3]+.5)/16) i++; memcpy(c,sun[i<0 ? 0 : i],3); } }
        } else {
            double d=1000./(y-hz+1.5),z=fmod(d+t*9,24),u=(x+.5-120)*d/70; int line=(y<hz+2) || z<d*d/900.+.6 || fabs(u-floor(u/9+.5)*9)<d/140; Byte far=(Byte)(y-hz<8 ? 1 : 0);
            c[0]=line ? (far ? 246 : 206) : 24; c[1]=line ? (far ? 110 : 52) : 13; c[2]=line ? (far ? 150 : 148) : 46;
        }
        OnFilm(x,y,c);
    }
}
/* ---- one picture ---- */
static double Ease(double t) { t=t<0 ? 0 : t>1 ? 1 : t; return t*t*(3-2*t); }
static void Screen(int which, long k)
{
    int x,y; const Byte *p; long two=which==DUSK ? 2 : 1; if(k*two+two>length[which]) k=length[which]/two-1;
    p=scene[which]+k*two*SHOT; keys=p[1];
    for(y=0;y<160;y++) for(x=0;x<160;x++) {
        const Byte *q=p; if(which==DUSK) { double at=(k-26)/62.; if((bayer[y&3][x&3]+.5)/16*.45+y/160.*.55<at) q=p+SHOT; }        /* night falls from above */
        memcpy(screen[y][x],pal[q[0]][q[4+y*160+x]&63],3);
    }
}
static void Place(double zoom)    /* 0: the whole Palm on the left, 1: its display fills the picture */
{
    const double f=.46*pow(1/.46,zoom),cx=338+(W/2-338)*zoom,cy=H/2-23*MM*.46*(1-zoom); int x,y,i,j,n=zoom<1 ? 3 : 1,k; unsigned down=(keys&1)|(keys&2)|(keys&4)|(keys&8)|(keys&16);
    for(y=0;y<H;y++) for(x=0;x<W;x++) {
        double r=0,g=0,b=0,a=0; Byte *o=out[y][x];
        for(j=0;j<n;j++) for(i=0;i<n;i++) {
            double u=(x+(i+.5)/n-cx)/f,v=(y+(j+.5)/n-cy)/f; int sx=(int)floor(u/DOT+80),sy=(int)floor(v/DOT+80); const Byte *p;
            if(sx>=0 && sy>=0 && sx<160 && sy<160) { p=screen[sy][sx]; r+=p[0]; g+=p[1]; b+=p[2]; a++; continue; }
            { int tx=(int)floor(u+BODY_W/2*MM)+4,ty=(int)floor(v-TOP*MM)+4; if(tx<0 || ty<0 || tx>=TX || ty>=TY) continue;
              if(down && v>(BUTTONS-10)*MM && v<(BUTTONS+10)*MM) { double s; Rgb q=Device(u/MM,v/MM,down,&s); if(s) { r+=q.r; g+=q.g; b+=q.b; a++; } continue; }
              p=body[0]+((size_t)ty*TX+tx)*4; if(p[3]) { double s=p[3]/255.; r+=p[0]*s; g+=p[1]*s; b+=p[2]*s; a+=s; } }
        }
        if(a>0) { double s=1-a/(n*n); o[0]=(Byte)(r/(n*n)+o[0]*s+.5); o[1]=(Byte)(g/(n*n)+o[1]*s+.5); o[2]=(Byte)(b/(n*n)+o[2]*s+.5); }
    }
    (void)k;
}
static int Typed(const char *s, long t) { long n=(long)strlen(s); return (int)(t<0 ? 0 : t<n ? t : n); }
static void Middle(const char *s, int y, int size, long t, const Byte *a, const Byte *b, const Byte *c) { int n=Typed(s,t); if(n) Words(OnFilm,s,n,177-Wide(s,(int)strlen(s))*size/2,y,size,a,b,c); }
static void Film(long t)
{
    int i; long k=t,all=0; double zoom; for(i=0;i<CUTS-1 && k>=cut[i].bars*BAR;i++) k-=cut[i].bars*BAR;
    { int j; for(j=0;j<CUTS;j++) all+=cut[j].bars*BAR; }
    Screen(cut[i].scene,k+cut[i].from);
    if(cut[i].word) {
        const char *s=cut[i].word2 && k>=cut[i].second ? cut[i].word2 : cut[i].word; long at=cut[i].word2 && k>=cut[i].second ? k-cut[i].second : k; int n=Typed(s,at-4);
        long last=(cut[i].word2 && k<cut[i].second ? cut[i].second : cut[i].bars*BAR>BAR*3/2 && !cut[i].word2 ? 150 : cut[i].bars*BAR)-4; if(n && k<last) {
            static const Byte dark[3]={24,14,44}; int x,y,w=Wide(s,n)+10; for(y=143;y<157;y++) for(x=0;x<w;x++) OnScreen(x,y,x<3 ? pink : dark);
            Words(OnScreen,s,n,7,146,1,cream,peach,dark);
        }
    }
    zoom=Ease((t-BAR+34)/34.); { double o=Ease((t-(all-2*BAR)-40)/36.); zoom*=1-o; }
    if(zoom<1) Evening(t/50.);
    if(t<BAR-34) {
        Middle("A 3D CITY",14,2,t-6,cream,peach,pink); Middle("ON A 2002",34,2,t-16,cream,peach,pink); Middle("PALM",54,2,t-26,cyan,white,pink);
        Middle("68K CPU, NO FPU",130,1,t-34,cream,cream,pink); Middle("160 X 160 PIXELS",144,1,t-42,cream,cream,pink);
    }
    if(t>=all-2*BAR+76) {
        long u=t-(all-2*BAR+76); int x,y; const Byte *p=scene[LOGO]+4; int drop=(int)(40*pow(.8,u/2.))*-1;
        for(y=0;y<160;y++) for(x=0;x<160;x++) if(p[y*160+x]!=0xEE) OnFilm(x+177-80+3,y+12+drop,pal[0][p[y*160+x]&63]);
        Middle("TWO ISLANDS",122,1,u-14,cream,cream,pink); Middle("SEVEN CARS",135,1,u-24,cream,cream,pink); Middle("160 X 160 PIXELS",148,1,u-34,cream,cream,pink); Middle("C + 68K ASSEMBLY",163,1,u-46,cyan,white,pink);
    }
    Place(zoom);
}
int main(int argc, char **argv)
{
    int i; long t,step,first=0,last=0; char path[300]; FILE *f; if(argc<3) return 1;
    for(i=0;i<SCENES+1;i++) {
        long n; sprintf(path,"%s/%s",argv[1],i<SCENES ? name[i] : "palette"); f=fopen(path,"rb"); if(!f) { fprintf(stderr,"no %s\n",path); return 1; }
        fseek(f,0,SEEK_END); n=ftell(f); rewind(f); if(i==SCENES) { if(fread(pal,1,sizeof pal,f)!=sizeof pal) return 1; } else { scene[i]=malloc((size_t)n); if(fread(scene[i],1,(size_t)n,f)!=(size_t)n) return 1; length[i]=n/SHOT; }
        fclose(f);
    }
    Cast(); step=atol(argv[2]); for(i=0;i<CUTS;i++) last+=cut[i].bars*BAR;
    if(argc>4) { first=atol(argv[3]); last=atol(argv[4]); }
    for(t=first;t<last;t+=step) { Film(t); fwrite(out,1,sizeof out,stdout); }
    return 0;
}
