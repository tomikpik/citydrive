/* The parts of the MQ1100 drawing engine that CityDrive uses. The datasheet does not say
 * where a pattern starts: "anchored" = at the corner of every rectangle. */
static unsigned char vram[0x40000]; static CityU16 reg[0x1000]; static unsigned long rects; static unsigned long lines; static unsigned anchored=1,broken; static FILE *noted;
#define page (vram)
static CityU16 Sw(CityU16 v) { return (CityU16)((v>>8)|(v<<8)); }
CityU16 MQ_R(CityU16 o) { return o==CC01 ? Sw(16) : o==CC01+2 ? 0 : reg[o/2]; }
static unsigned long Reg(CityU16 o) { return ((unsigned long)Sw(reg[o/2+1])<<16)|Sw(reg[o/2]); }
static void Dot(unsigned long base, long x, long y, unsigned c) { assert(x>=0 && x<160 && y>=0 && base+y*160+x<sizeof(vram)); vram[base+y*160+x]=(unsigned char)c; }
/* Lines as in the datasheet: quadrants, lengths with four binary places, clipping. */
static void Bresenham(unsigned long cmd)
{
    static const signed char dir[8][3]={{0,1,1},{1,1,1},{1,-1,1},{0,-1,1},{0,-1,-1},{1,-1,-1},{1,1,-1},{0,1,-1}};       /* y major?, x, y */
    unsigned long a=Reg(GE01),b=Reg(GE02),c=Reg(GE03),base=Reg(GE0B),l=Reg(0x214),r=Reg(0x218); const signed char *d=dir[b>>29];
    long x=b&0xFFF,y=c&0xFFF,major=(b>>12)&0x1FFFF,minor=(c>>12)&0x1FFFF,e=(long)(a&0x1FFFF)-0x20000,n=(a>>17)&0xFFF; unsigned fg=reg[GE12/2]&255;
    assert(cmd==0x4C0084F0UL && minor<=major && n && !(a>>29) && x<4096 && y<4096); rects++; lines++;
    if(noted) { putc((int)(x<160 ? x : 159),noted); putc((int)(y<160 ? y : 159),noted); putc(1,noted); putc(1,noted); }
    while(n--) {
        if(x>=(long)(l&0x7FF) && y>=(long)((l>>16)&0x3FF) && x<=(long)(r&0x7FF) && y<=(long)((r>>16)&0x3FF)) Dot(base,x,y,fg);
        e+=minor; if(d[0]) y+=d[2]; else x+=d[1];
        if(e>=0) { e-=major; if(d[0]) x+=d[1]; else y+=d[2]; }
    }
}
void MQ_W(CityU16 o, CityU16 v)
{
    unsigned long cmd,base,xy; unsigned x,y,w,h,i,j,fg,bg,px,py;
    reg[o/2]=v; if(o!=GE02+2) return;
    cmd=Reg(GE00); if(!cmd) return;
    if((cmd&0x700)==0x400) {                    /* 16: no lines, 64: not to the left and up, 128: none that are cut off */
        unsigned q=(unsigned)(Reg(GE02)>>29),l=(unsigned)((Reg(GE02)>>16)&0x1FFF),s=(unsigned)((Reg(GE03)>>16)&0x1FFF); long a=(long)(Reg(GE02)&0xFFF),b=(long)(Reg(GE03)&0xFFF),u=(q+1)&2 ? s : l,v=(q+1)&2 ? l : s;
        if(q>1 && q<6) u=-u;
        if(q>3) v=-v;
        if((broken&16) || ((broken&64) && (q==4 || q==5))) return;
        if((broken&128) && (a>=160 || b>=160 || a+u<0 || a+u>=160 || b+v<0 || b+v>(long)((Reg(0x218)>>16)&0x3FF))) return;
        Bresenham(cmd); return;
    }
    base=Reg(GE0B); xy=Reg(GE02); x=xy&0xFFF; y=(xy>>16)&0xFFF; w=Reg(GE01)&0xFFF; h=(Reg(GE01)>>16)&0xFFF; fg=reg[GE12/2]&255; bg=reg[0x24C/2]&255; rects++;
    if(noted) { putc((int)x,noted); putc((int)y,noted); putc((int)w,noted); putc((int)h,noted); }
    assert(!(base&7));                          /* the chip leaves out the lower three bits */
    assert(w && h && x+w<=160 && (base ? y+h<=160 : y+h<=1638));
    if(cmd==0x480082FAUL && !(broken&512)) { for(j=0;j<h;j++) for(i=0;i<w;i++) Dot(base,x+i,y+j,vram[base+(y+j)*160+x+i]|fg); return; }
    if(cmd==GE_FILL) { for(j=0;j<h;j++) memset(vram+base+(y+j)*160+x,(int)fg,w); return; }
    if(cmd==0x080182CCUL && !(broken&8)) {
        unsigned sx=(unsigned)(Reg(GE03)&0xFFF),sy=(unsigned)((Reg(GE03)>>16)&0xFFF),c; assert(sx+w<=160);
        for(j=0;j<h;j++) for(i=0;i<w;i++) { c=vram[base+(sy+j)*160+sx+i]; if(c!=(Reg(0x210)&255)) Dot(base,x+i,y+j,c); }
        return;
    }
    if(cmd==0x080082CCUL && !(broken&32)) {     /* runs on from one line into the next */
        unsigned long from=base+((Reg(GE03)>>16)&0xFFF)*160+(Reg(GE03)&0xFFF); assert(from+(h-1)*160+w<=sizeof(vram));
        for(j=0;j<h;j++) for(i=0;i<w;i++) Dot(base,x+i,y+j,vram[from+j*160+i]);
        return;
    }
    if(cmd==0x08008266UL && !(broken&256)) {
        unsigned long from=base+((Reg(GE03)>>16)&0xFFF)*160+(Reg(GE03)&0xFFF); assert(from+(h-1)*160+w<=sizeof(vram));
        for(j=0;j<h;j++) for(i=0;i<w;i++) Dot(base,x+i,y+j,vram[base+(y+j)*160+x+i]^vram[from+j*160+i]);
        return;
    }
    if((cmd==0x080082F0UL || (cmd==0x080482F0UL && !(broken&4)) || (cmd==0x080482FAUL && !(broken&1024))) && !(broken&1)) {
        for(j=0;j<h;j++) for(i=0;i<w;i++) {
            px=(anchored ? i : x+i)+((xy>>13)&7); py=(anchored ? j : y+j)+(unsigned)((xy>>29)&7);
            if((Reg((CityU16)((py&4) ? 0x244 : 0x240))>>((py&3)*8)>>(7-(px&7)))&1) Dot(base,x+i,y+j,cmd==0x080482FAUL ? fg|vram[base+(y+j)*160+x+i] : fg); else if(cmd==0x080082F0UL) Dot(base,x+i,y+j,bg);
        }
        return;
    }
    assert(broken);
}
