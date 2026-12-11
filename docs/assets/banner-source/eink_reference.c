/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Scalar host adaptation of pb626-linux display/pb626-x11-epd.c and pb626-epd.h.
 * Default RGB565, balanced, sRGB, gamma 1.0; no cursor, portrait.
 * Input little-endian RGB565, output one logical level per byte. */
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
enum { WIDTH=758,HEIGHT=1024,PIXELS=WIDTH*HEIGHT,WHITE=15,LUMA_STEPS=4096 };
static uint16_t linear_r[256],linear_g[256],linear_b[256];
static uint8_t gray_tone[256],luma_tone[LUMA_STEPS];
static double srgb_decode(double v) { return v <= 0.04045 ? v / 12.92 : pow((v + 0.055) / 1.055, 2.4); }
static double gray_encode(double y) { return y <= 0.0031308 ? y * 12.92 : 1.055 * pow(y, 1 / 2.4) - 0.055; }
static void setup_gray(void) {
 for(int i=0;i<256;i++) {
  double v=i/255.0,y=srgb_decode(v),scaled=y*((LUMA_STEPS-1)*16);
  linear_r[i]=scaled*0.2126+0.5;linear_g[i]=scaled*0.7152+0.5;linear_b[i]=scaled*0.0722+0.5;
  gray_tone[i]=255*v+0.5;
 }
 for(int i=0;i<LUMA_STEPS;i++) luma_tone[i]=255*gray_encode(i/(LUMA_STEPS-1.0))+0.5;
}
static inline uint8_t gray_value(unsigned int r,unsigned int g,unsigned int b) {
 if(r==g && g==b)return gray_tone[r];
 return luma_tone[(linear_r[r]+linear_g[g]+linear_b[b]+8)>>4];
}
static inline uint8_t rgb565_gray(unsigned int pixel) {
 return gray_value(((pixel>>11)&31)*255/31,((pixel>>5)&63)*255/63,(pixel&31)*255/31);
}
static inline uint8_t paper_level(unsigned int value,unsigned int contrast,int x,int y) {
 static const uint8_t bayer[4][4]={{0,8,2,10},{12,4,14,6},{3,11,1,9},{15,7,13,5}};
 unsigned int scaled=value*WHITE,threshold=127;
 if(contrast<48)threshold=bayer[y&3][x&3]*16+8;
 return (scaled+threshold)/255;
}
static uint8_t gray[PIXELS],level[PIXELS];
int main(void) {
 setup_gray();
 for(int i=0;i<PIXELS;i++){int a=getchar(),b=getchar();if(a==EOF||b==EOF)return 1;gray[i]=rgb565_gray(a|(b<<8));}
 for(int y=0;y<HEIGHT;y++)for(int x=0;x<WIDTH;x++){
  int i=y*WIDTH+x,v=gray[i];
  unsigned int contrast=abs(v-gray[i-(x>0)])+abs(v-gray[i+(x+1<WIDTH)])+abs(v-gray[i-(y>0)*WIDTH])+abs(v-gray[i+(y+1<HEIGHT)*WIDTH]);
  uint8_t next=v/17;
  if(v!=17u*next)next=paper_level(v,contrast,x,y);
  level[i]=next;
 }
 return fwrite(level,1,PIXELS,stdout)!=PIXELS;
}
