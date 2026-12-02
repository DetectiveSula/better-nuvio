#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef uint64_t Uint64;
static Uint64 clockTicks;
static Uint64 SDL_GetPerformanceCounter(void) { return clockTicks; }
static Uint64 SDL_GetPerformanceFrequency(void) { return 1000; }
static int perftv_enabled = 1, dpy = 1, sup = 2, ctx = 3, phase;
#define EGL_NO_SURFACE 0
#define EGL_NO_CONTEXT 0
static void eglMakeCurrent(int display, int draw, int read, int context) {
  assert(display == dpy && draw == read);
  if (!context) { assert(phase == 0); phase = 1; clockTicks += 2; }
  else { assert(context == ctx && draw == sup && phase == 2); phase = 0; clockTicks++; }
}
static void appEsperaVez(int delivered) { assert(delivered && phase == 1); phase = 2; clockTicks += 16; }
#include "tpk-pacing.inc"
int main(void) {
  clockTicks = 100;
  for (int k = 0; k < 100; k++) tpk_gl_trocar();
  assert(trocaTempo.n == 100 && trocaTempo.sum[0] == 200 && trocaTempo.sum[1] == 1600 && trocaTempo.sum[2] == 100);
  assert(trocaTempo.max[0] == 2 && trocaTempo.max[1] == 16 && trocaTempo.max[2] == 1 && phase == 0);
  for (int k = 0; k < 200; k++) tpk_gl_trocar(); // Emits a 5 s window.
  perftv_enabled = 0; tpk_gl_trocar(); assert(!trocaTempo.n && phase == 0);
  puts("PASS: handoff order preserved; context release, framework wait and acquire measured separately");
}
