#include "egl_window.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
static int step,breakAt,surfaces,contexts,swaps,alpha=8;
static EGLContext current;
static int ok(void){return ++step!=breakAt;}
static EGLBoolean choose(EGLDisplay d,const EGLint *a,EGLConfig *c,EGLint cap,EGLint *n){
 (void)d;assert(cap==1);int window=0,rgba=0;
 for(;*a!=EGL_NONE;a+=2){if(a[0]==EGL_SURFACE_TYPE)window=a[1]==EGL_WINDOW_BIT;if(a[0]==EGL_ALPHA_SIZE)rgba=a[1]==8;}
 assert(window&&rgba);*c=(EGLConfig)(uintptr_t)1;*n=1;return ok();
}
static EGLBoolean attrib(EGLDisplay d,EGLConfig c,EGLint attr,EGLint *v){(void)d;(void)c;assert(attr==EGL_ALPHA_SIZE);*v=alpha;return ok();}
static EGLBoolean bind(EGLenum a){assert(a==EGL_OPENGL_ES_API);return ok();}
static EGLSurface surface(EGLDisplay d,EGLConfig c,EGLNativeWindowType w,const EGLint *a){(void)d;(void)c;(void)w;(void)a;if(!ok())return EGL_NO_SURFACE;surfaces++;return (EGLSurface)(uintptr_t)2;}
static EGLContext context(EGLDisplay d,EGLConfig c,EGLContext share,const EGLint *a){(void)d;(void)c;assert(!share&&a[1]==2);if(!ok())return EGL_NO_CONTEXT;contexts++;return (EGLContext)(uintptr_t)3;}
static EGLBoolean make(EGLDisplay d,EGLSurface s,EGLSurface r,EGLContext c){(void)d;assert(s==r);if(!ok())return EGL_FALSE;current=c;return EGL_TRUE;}
static EGLContext get(void){return current;}
static EGLBoolean interval(EGLDisplay d,EGLint i){(void)d;assert(i==0);return ok();}
static EGLBoolean swap(EGLDisplay d,EGLSurface s){(void)d;assert(s);if(!ok())return EGL_FALSE;swaps++;return EGL_TRUE;}
static EGLBoolean query(EGLDisplay d,EGLSurface s,EGLint a,EGLint *v){(void)d;assert(s);*v=a==EGL_WIDTH?1920:1080;return ok();}
static EGLBoolean destroyContext(EGLDisplay d,EGLContext c){(void)d;assert(c&&current!=c);contexts--;return EGL_TRUE;}
static EGLBoolean destroySurface(EGLDisplay d,EGLSurface s){(void)d;assert(s);surfaces--;return EGL_TRUE;}
static NvLabEglApi api={choose,attrib,bind,surface,context,make,get,interval,swap,query,destroyContext,destroySurface};
static int openWindow(NvLabEglWindow *w,int exclusive){return nv_lab_egl_open(w,&api,(EGLDisplay)(uintptr_t)1,(EGLNativeWindowType)1,exclusive);}
static void reset(int fail){assert(!surfaces&&!contexts&&!current);step=0;breakAt=fail;}
static void *wrongThread(void *p){NvLabEglWindow *w=p;assert(!nv_lab_egl_present(w));assert(!nv_lab_egl_close(w));assert(!nv_lab_egl_pause(w));return NULL;}
int main(void){
 NvLabEglWindow w={0};assert(!openWindow(&w,0));assert(!step);
 current=(EGLContext)(uintptr_t)99;assert(!openWindow(&w,1));assert(current==(EGLContext)(uintptr_t)99&&!step);current=0;
 for(int failure=1;failure<=9;failure++){
  reset(failure);memset(&w,0,sizeof w);assert(!openWindow(&w,1));assert(w.state==NV_LAB_EGL_FAILED);
  assert(nv_lab_egl_close(&w));assert(!openWindow(&w,1));assert(!surfaces&&!contexts&&!current);
 }
 reset(0);alpha=0;memset(&w,0,sizeof w);assert(!openWindow(&w,1));alpha=8;
 reset(0);memset(&w,0,sizeof w);assert(openWindow(&w,1));assert(w.width==1920&&w.height==1080);
 pthread_t thread;assert(!pthread_create(&thread,NULL,wrongThread,&w));assert(!pthread_join(thread,NULL));
 assert(nv_lab_egl_present(&w)&&swaps==1);assert(nv_lab_egl_pause(&w));assert(!current);assert(!nv_lab_egl_present(&w));
 assert(nv_lab_egl_resume(&w));assert(nv_lab_egl_present(&w));
 breakAt=step+1;assert(!nv_lab_egl_present(&w));assert(w.state==NV_LAB_EGL_FAILED);
 assert(!surfaces&&!contexts&&!current);assert(nv_lab_egl_close(&w));
 reset(0);memset(&w,0,sizeof w);assert(openWindow(&w,1));assert(nv_lab_egl_close(&w));assert(nv_lab_egl_close(&w));
 assert(!surfaces&&!contexts&&!current);
 puts("PASS: ownership refusal, alpha requirement, nine EGL failure stages, cleanup, thread confinement, pause/resume, swap failure, sticky fallback");
}
