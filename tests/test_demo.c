/* The browser version of CityDrive (web/demo.c) as a program for the computer: buttons and pen at random, every picture complete;
 * and the car drives the same with 60 pictures a second as with the 24 of the Palm. */
#include <stdlib.h>
#include "../web/demo.c"
static unsigned long seed=5;
static unsigned Random(unsigned n) { seed=(seed*1103515245UL+12345UL)&0x7FFFFFFFUL; return (unsigned)((seed>>8)%n); }
static void Load(unsigned what, const char *name)
{
    static CityU8 b[70000]; char path[80]; FILE *f; size_t n; CityU8 *p; sprintf(path,"res/%s.bin",name); f=fopen(path,"rb"); assert(f); n=fread(b,1,sizeof(b),f); fclose(f); p=Take((unsigned)n); memcpy(p,b,n); Give(what,p);
}
static void Away(unsigned keys, unsigned step, unsigned ticks, long *far, long *turn, int *kmh)       /* from the start, without traffic */
{
    Car c; unsigned t,i; CarStart(&c); CarChoose(&c,CAR_SPORTS); CarStart(&c); c.x=(CityI32)(26*128+73)*256; c.z=(CityI32)(8*128)*256; c.heading=c.view=0;
    for(t=0;t<ticks;t+=i) { i=step ? step : t%5==0 || t%5==2 ? 2 : 1; CarMove(&c,(CityU16)keys,(CityU16)i); for(i=0;i<TRAFFIC;i++) c.traffic[i].column=NOWHERE; i=step ? step : t%5==0 || t%5==2 ? 2 : 1; }
    *far=(long)(c.z>>8)-8*128; *turn=(long)(c.heading>>8); *kmh=CarKmh(&c);
}
int main(void)
{
    static const char *const names[]={"menu","menu32","cars0","cars1","cars2","cars3","cars4","cars5","cars6","cars10","cars11","cars12","cars13","cars14","cars15","cars16","folk0","folk1","folk2","folk3","folk4","folk5","player","shade","lying","crowns","ground"};
    unsigned i,k,keys=0,seen[5]={0,0,0,0,0},sounds=0,walked=0; int lean=0; long a,b,c,d; int v,w;
    for(i=0;i<sizeof(names)/sizeof(*names);i++) Load(i,names[i]);
    Start();
    for(i=0;i<9000;i++) {
        if(i%13==0) keys=Random(4) ? (unsigned)KEY_GAS|(Random(2) ? 0 : 1U<<(2+Random(2))) : 1U<<Random(5);
        if(i%50==0) lean=(int)Random(3)-1;
        if(i%300==7) { int x=(int)Random(160),y=(int)Random(160); if(Random(2)) x=y=150; Pen(0,x,y); Pen(1,(int)Random(160),(int)Random(160)); Pen(1,(int)Random(160),(int)Random(160)); if(Random(2)) Pen(2,x,y); }
        if(i%470==9) Ask(Random(6));
        if(state==MENU && i%40==0) Pen(0,100,148);
        memset(page,0xEE,25600); Frame(1+Random(i%2 ? 2 : 5),keys,lean,i&1); seen[state]++; sounds|=Heard(); walked|=Walking();
        for(k=0;k<25600;k++) assert(page[k]!=0xEE || pal[0xEE&63]==0xEE);
    }
    for(i=0;i<5;i++) assert(seen[i]>50);
    assert(walked && sounds==(CLICK|BUMP|CRASH|THUD));
    Away(KEY_GAS,4,400,&a,&b,&v); Away(KEY_GAS,0,400,&c,&d,&w); printf("4 s ahead: %ld units and %d km/h, at 60 pictures a second %ld and %d\n",a,v,c,w); assert(labs(a-c)<=a/25+2 && abs(v-w)<4);
    Away(KEY_GAS|KEY_RIGHT,4,100,&a,&b,&v); Away(KEY_GAS|KEY_RIGHT,0,100,&c,&d,&w); printf("1 s to the right: %ld of 1024 parts of a turn, at 60 pictures a second %ld\n",b,d); assert(labs(b-d)<=b/10+2);
    Logo(); for(i=k=0;i<25600;i++) k+=page[i]!=0xEE; assert(k>1000 && k<9000);
    printf("CityDrive in a browser: 9000 pictures; menu %u, street %u, map %u, flights %u\n",seen[MENU],seen[STREET],seen[MAP],seen[UP]+seen[DOWN]);
    return 0;
}
