#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
int main(int argc,char **argv){assert(argc==3);SDL_Surface *a=IMG_Load(argv[1]),*b=IMG_Load(argv[2]);assert(a&&b&&a->w==1920&&a->h==1080&&b->w==a->w&&b->h==a->h);SDL_Surface *x=SDL_ConvertSurfaceFormat(a,SDL_PIXELFORMAT_RGBA32,0),*y=SDL_ConvertSurfaceFormat(b,SDL_PIXELFORMAT_RGBA32,0);assert(x&&y);long outside=0,inside=0;for(int row=0;row<x->h;row++)for(int col=0;col<x->w;col++){uint32_t p=*(uint32_t*)((char*)x->pixels+row*x->pitch+col*4),q=*(uint32_t*)((char*)y->pixels+row*y->pitch+col*4);if(p!=q){if(col<1000)outside++;else inside++;}}assert(!outside&&inside>0);printf("PASS before/after pixels: 1920x1080, unchanged background region=1080000 pixels, changed menu-side pixels=%ld\n",inside);SDL_FreeSurface(x);SDL_FreeSurface(y);SDL_FreeSurface(a);SDL_FreeSurface(b);}
