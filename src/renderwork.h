#ifndef NV_RENDERWORK_H
#define NV_RENDERWORK_H
// Debug CPU-side submission counters. Mode areas include off-screen geometry;
// clipped fill is reported separately. Neither counter measures GPU time.
#include "gfx.h"
#include <stdio.h>
#include <string.h>
typedef struct {
  char screen[64]; unsigned start, n;
  double fill, blend, rects, captures, passes, modes[GFX_NMODOS];
} RenderWork;
static inline void render_work_format(const RenderWork *s, char *out, size_t cap) {
  int count = snprintf(out, cap, "[render-work] screen=%s frames=%u clipped_fill_pf=%.3f blended_fill_pf=%.3f rects_pf=%.2f captures_pf=%.3f blur_passes_pf=%.3f mode_area_pf:",
      s->screen, s->n, s->fill/s->n, s->blend/s->n, s->rects/s->n, s->captures/s->n, s->passes/s->n);
  if (count < 0 || (size_t)count >= cap) return;
  size_t used = (size_t)count;
  for (int i=0; i<GFX_NMODOS; i++) if (s->modes[i]/s->n >= .001) {
    count=snprintf(out+used,cap-used," %d=%.3f",i,s->modes[i]/s->n);
    if(count<0||(size_t)count>=cap-used)return;
    used+=(size_t)count;
  }
}
// Emit on scene changes or after five seconds, including fast frames that the
// >34 ms per-frame trace omits. A boundary frame belongs only to its new scene.
static inline int render_work_add(RenderWork *s, const char *screen, unsigned now,
    double fill, double blend, int rects, int captures, int passes,
    const double *modes, char *out, size_t cap) {
  int emitted=0;
  if(s->n&&strcmp(s->screen,screen)) {
    render_work_format(s,out,cap);emitted=1;memset(s,0,sizeof *s);
  }
  if(!s->n){snprintf(s->screen,sizeof s->screen,"%s",screen);s->start=now;}
  s->n++;s->fill+=fill;s->blend+=blend;s->rects+=rects;s->captures+=captures;s->passes+=passes;
  for(int i=0;i<GFX_NMODOS;i++)s->modes[i]+=modes[i];
  if(!emitted&&now-s->start>=5000u) {
    render_work_format(s,out,cap);emitted=1;memset(s,0,sizeof *s);
  }
  return emitted;
}
#endif
