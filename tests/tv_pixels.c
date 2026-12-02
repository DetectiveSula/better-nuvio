// Screenshot evidence: contact sheet plus exact fixed-tag/desktop-copy checks.
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void equal(SDL_Surface *a,SDL_Surface *b,int x,int y,int w,int h) {
  long different=0; int minx=1920,miny=1080,maxx=0,maxy=0;
  for(int row=y;row<y+h;row++) for(int col=x;col<x+w;col++)
    if(memcmp((char*)a->pixels+row*a->pitch+col*4,(char*)b->pixels+row*b->pitch+col*4,4)) { different++; if(col<minx)minx=col; if(col>maxx)maxx=col; if(row<miny)miny=row; if(row>maxy)maxy=row; }
  printf("exact region %d,%d %dx%d: %ld changed pixels\n",x,y,w,h,different);
  if(different) printf("difference bounds: %d,%d..%d,%d\n",minx,miny,maxx,maxy);
  assert(!different);
}
int main(int argc,char **argv) {
  assert(argc>=4);
  SDL_Surface *aa=IMG_Load(argv[1]),*bb=IMG_Load(argv[2]); assert(aa&&bb);
  SDL_Surface *a=SDL_ConvertSurfaceFormat(aa,SDL_PIXELFORMAT_RGBA32,0);
  SDL_Surface *b=SDL_ConvertSurfaceFormat(bb,SDL_PIXELFORMAT_RGBA32,0);
  assert(a&&b&&a->w==1920&&b->w==1920&&a->h==1080&&b->h==1080);
  if(argc>4&&!strcmp(argv[4],"fixed-tag")) equal(a,b,60,180,400,65);
  if(argc>4&&!strcmp(argv[4],"desktop-copy")) equal(a,b,90,835,610,120);
  SDL_Surface *sheet=SDL_CreateRGBSurfaceWithFormat(0,1920,540,32,SDL_PIXELFORMAT_RGBA32);
  SDL_SetSurfaceBlendMode(a,SDL_BLENDMODE_NONE); SDL_SetSurfaceBlendMode(b,SDL_BLENDMODE_NONE);
  SDL_Rect left={0,0,960,540},right={960,0,960,540};
  SDL_BlitScaled(a,NULL,sheet,&left); SDL_BlitScaled(b,NULL,sheet,&right);
  assert(IMG_SavePNG(sheet,argv[3])==0);
  return 0;
}
