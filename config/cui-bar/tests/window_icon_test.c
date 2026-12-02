#include <assert.h>
#include <stdint.h>
#include <limits.h>
#include <stdlib.h>
#include <stdio.h>
#include "../window_icon.h"
int main(void) {
    int w = 0, h = 0; unsigned char *rgba; size_t n = 2 + 16*16 + 2 + 64*64;
    unsigned long *p = calloc(n, sizeof *p); assert(p);
    p[0]=16; p[1]=16; p[2]=0xff112233;
    p[2+16*16]=64; p[3+16*16]=64; p[4+16*16]=0x80445566;
    rgba=window_icon_rgba(p,n,&w,&h); assert(rgba && w==64 && h==64);
    assert(rgba[0]==0x44 && rgba[1]==0x55 && rgba[2]==0x66 && rgba[3]==0x80); free(rgba);
    rgba=window_icon_rgba(p,2+16*16,&w,&h); assert(rgba && w==16 && h==16 && rgba[0]==0x11 && rgba[3]==255); free(rgba);
    assert(!window_icon_rgba(p,n-1,&w,&h));
    p[0]=0; assert(!window_icon_rgba(p,n,&w,&h)); p[0]=ULONG_MAX; p[1]=ULONG_MAX; assert(!window_icon_rgba(p,n,&w,&h)); free(p);
    n=2+256*128; p=calloc(n,sizeof *p); assert(p); p[0]=256; p[1]=128; p[2]=0xff010203;
    rgba=window_icon_rgba(p,n,&w,&h); assert(rgba && w==128 && h==64 && rgba[0]==1 && rgba[1]==2 && rgba[2]==3); free(rgba); free(p);
    puts("window icon selection, validation, alpha and bounded downscaling passed"); return 0;
}
