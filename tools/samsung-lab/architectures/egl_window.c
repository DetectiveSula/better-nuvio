#include "egl_window.h"
#include <dlfcn.h>
#include <string.h>

static int owner(NvLabEglWindow *w){return pthread_equal(pthread_self(),w->owner);}
static int complete(const NvLabEglApi *a){
 return a && a->ChooseConfig && a->GetConfigAttrib && a->BindAPI &&
 a->CreateWindowSurface && a->CreateContext && a->MakeCurrent &&
 a->GetCurrentContext && a->SwapInterval && a->SwapBuffers && a->QuerySurface &&
 a->DestroyContext && a->DestroySurface;
}
void *nv_lab_egl_load(NvLabEglApi *a){
 memset(a,0,sizeof *a);
 void *lib=dlopen("libEGL.so.1",RTLD_NOW|RTLD_LOCAL);
 if(!lib)lib=dlopen("libEGL.so",RTLD_NOW|RTLD_LOCAL);
 if(!lib)return NULL;
#define LOAD(n) *(void **)(&a->n)=dlsym(lib,"egl" #n)
 LOAD(ChooseConfig);LOAD(GetConfigAttrib);LOAD(BindAPI);LOAD(CreateWindowSurface);
 LOAD(CreateContext);LOAD(MakeCurrent);LOAD(GetCurrentContext);LOAD(SwapInterval);
 LOAD(SwapBuffers);LOAD(QuerySurface);LOAD(DestroyContext);LOAD(DestroySurface);
#undef LOAD
 if(!complete(a)){dlclose(lib);memset(a,0,sizeof *a);return NULL;}
 return lib;
}
int nv_lab_egl_close(NvLabEglWindow *w){
 if(!w || w->state==NV_LAB_EGL_EMPTY)return 1;
 if(!owner(w))return 0;
 if(w->context && w->api.GetCurrentContext()==w->context &&
    !w->api.MakeCurrent(w->display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT))return 0;
 if(w->context){if(!w->api.DestroyContext(w->display,w->context))return 0;w->context=EGL_NO_CONTEXT;}
 if(w->surface){if(!w->api.DestroySurface(w->display,w->surface))return 0;w->surface=EGL_NO_SURFACE;}
 if(w->state!=NV_LAB_EGL_FAILED)w->state=NV_LAB_EGL_EMPTY;
 return 1;
}
static int fail(NvLabEglWindow *w){w->state=NV_LAB_EGL_FAILED;(void)nv_lab_egl_close(w);return 0;}
int nv_lab_egl_size(NvLabEglWindow *w){
 EGLint x=0,y=0;
 if(!w || w->state!=NV_LAB_EGL_ACTIVE || !owner(w))return 0;
 if(!w->api.QuerySurface(w->display,w->surface,EGL_WIDTH,&x) ||
    !w->api.QuerySurface(w->display,w->surface,EGL_HEIGHT,&y) || x<=0 || y<=0)return fail(w);
 w->width=x;w->height=y;return 1;
}
int nv_lab_egl_open(NvLabEglWindow *w,const NvLabEglApi *a,EGLDisplay d,
                    EGLNativeWindowType win,int exclusive){
 if(!w || w->state!=NV_LAB_EGL_EMPTY)return 0;
 /* Refuse borrowed/ambiguous NUI windows BEFORE touching EGL. */
 if(!exclusive || !d || !win || !complete(a))return 0;
 if(a->GetCurrentContext()!=EGL_NO_CONTEXT)return 0;
 w->api=*a;w->owner=pthread_self();w->display=d;w->state=NV_LAB_EGL_FAILED;
 const EGLint attrs[]={EGL_SURFACE_TYPE,EGL_WINDOW_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES2_BIT,
  EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_NONE};
 EGLConfig cfg;EGLint n=0,alpha=0;
 if(!a->ChooseConfig(d,attrs,&cfg,1,&n) || n!=1 ||
    !a->GetConfigAttrib(d,cfg,EGL_ALPHA_SIZE,&alpha) || alpha<8 || !a->BindAPI(EGL_OPENGL_ES_API))return fail(w);
 w->surface=a->CreateWindowSurface(d,cfg,win,NULL);
 if(!w->surface)return fail(w);
 const EGLint ctx[]={EGL_CONTEXT_CLIENT_VERSION,2,EGL_NONE};
 w->context=a->CreateContext(d,cfg,EGL_NO_CONTEXT,ctx);
 if(!w->context || !a->MakeCurrent(d,w->surface,w->surface,w->context))return fail(w);
 /* Preserve API9+ policy; do not add another 16/20ms sleeper. A production
  * provider would need real presentation feedback before selecting a pacer. */
 if(!a->SwapInterval(d,0))return fail(w);
 w->state=NV_LAB_EGL_ACTIVE;return nv_lab_egl_size(w);
}
int nv_lab_egl_present(NvLabEglWindow *w){
 if(!w || w->state!=NV_LAB_EGL_ACTIVE || !owner(w))return 0;
 if(w->api.GetCurrentContext()!=w->context)return fail(w);
 return w->api.SwapBuffers(w->display,w->surface)?1:fail(w);
}
int nv_lab_egl_pause(NvLabEglWindow *w){
 if(!w || w->state!=NV_LAB_EGL_ACTIVE || !owner(w))return 0;
 if(w->api.GetCurrentContext()!=w->context)return fail(w);
 if(!w->api.MakeCurrent(w->display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT))return fail(w);
 w->state=NV_LAB_EGL_PAUSED;return 1;
}
int nv_lab_egl_resume(NvLabEglWindow *w){
 if(!w || w->state!=NV_LAB_EGL_PAUSED || !owner(w))return 0;
 if(w->api.GetCurrentContext()!=EGL_NO_CONTEXT)return 0;
 if(!w->api.MakeCurrent(w->display,w->surface,w->surface,w->context))return fail(w);
 w->state=NV_LAB_EGL_ACTIVE;return nv_lab_egl_size(w);
}
