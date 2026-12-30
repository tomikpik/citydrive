/* Letters for the logo of CityDrive: letters FONT SIZE TEXT -> width, height, then the grey values. Needs macOS:
 * cc letters.c -framework CoreText -framework CoreGraphics -framework CoreFoundation. menu.py runs this. */
#include <CoreText/CoreText.h>
#include <stdio.h>
#include <stdlib.h>
int main(int argc,char **argv)
{
    double size; int w,h; CFStringRef name,text; CTFontRef font; CGColorSpaceRef grey; CGContextRef c; unsigned char *bits; CTLineRef line; CGRect box;
    const void *k[2],*v[2]; CGColorRef white; CGFloat one[2]={1,1};
    if(argc<4) return 1;
    size=atof(argv[2]); name=CFStringCreateWithCString(NULL,argv[1],kCFStringEncodingUTF8); text=CFStringCreateWithCString(NULL,argv[3],kCFStringEncodingUTF8);
    font=CTFontCreateWithName(name,size,NULL); grey=CGColorSpaceCreateDeviceGray(); white=CGColorCreate(grey,one);
    k[0]=kCTFontAttributeName; v[0]=font; k[1]=kCTForegroundColorAttributeName; v[1]=white;
    line=CTLineCreateWithAttributedString(CFAttributedStringCreate(NULL,text,CFDictionaryCreate(NULL,k,v,2,&kCFTypeDictionaryKeyCallBacks,&kCFTypeDictionaryValueCallBacks)));
    box=CTLineGetBoundsWithOptions(line,kCTLineBoundsUseGlyphPathBounds); w=(int)box.size.width+4; h=(int)box.size.height+4;
    bits=calloc((size_t)w,(size_t)h); c=CGBitmapContextCreate(bits,(size_t)w,(size_t)h,8,(size_t)w,grey,kCGImageAlphaNone);
    CGContextSetTextPosition(c,2-box.origin.x,2-box.origin.y); CTLineDraw(line,c); CGContextFlush(c);
    printf("%d %d\n",w,h); fwrite(bits,1,(size_t)w*(size_t)h,stdout); return 0;
}
