#include "renderwork.h"
#include <assert.h>
int main(void) {
  RenderWork s={0};char line[2048];double modes[GFX_NMODOS]={0};modes[GFX_VIDRO]=.5;
  assert(!render_work_add(&s,"home",100,2,1,10,0,0,modes,line,sizeof line));
  assert(render_work_add(&s,"home",5100,4,2,20,1,3,modes,line,sizeof line));
  assert(strstr(line,"frames=2")&&strstr(line,"clipped_fill_pf=3.000")&&strstr(line,"captures_pf=0.500")&&strstr(line,"blur_passes_pf=1.500"));puts(line);
  assert(!render_work_add(&s,"home",5200,1,0,5,0,0,modes,line,sizeof line));
  assert(render_work_add(&s,"settings",5300,7,0,30,0,0,modes,line,sizeof line));
  assert(strstr(line,"screen=home frames=1")&&s.n==1&&s.fill==7&&!strcmp(s.screen,"settings"));
  memset(&s,0,sizeof s);
  assert(!render_work_add(&s,"home",~0u-1000,1,0,5,0,0,modes,line,sizeof line));
  assert(render_work_add(&s,"home",4000,1,0,5,0,0,modes,line,sizeof line));
  puts("PASS: per-scene aggregation, fast frames, capture averages and tick wraparound");
}
