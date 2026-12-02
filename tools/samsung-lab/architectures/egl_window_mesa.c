/* Real X11 EGL window-surface smoke test, not a Tizen window provider and not
 * a benchmark. Software Mesa cannot establish Samsung queue cost or speed. */
#include "egl_window.h"
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <GLES2/gl2.h>
#include <assert.h>
#include <dlfcn.h>
#include <stdio.h>
int main(void){
 Display *x=XOpenDisplay(NULL);assert(x);
 NvLabEglApi api;void *lib=nv_lab_egl_load(&api);assert(lib);
 EGLDisplay (*display)(EGLNativeDisplayType)=dlsym(lib,"eglGetDisplay");
 EGLBoolean (*initialize)(EGLDisplay,EGLint *,EGLint *)=dlsym(lib,"eglInitialize");
 EGLBoolean (*terminate)(EGLDisplay)=dlsym(lib,"eglTerminate");
 assert(display&&initialize&&terminate);
 EGLDisplay d=display((EGLNativeDisplayType)x);assert(d&&initialize(d,NULL,NULL));
 const EGLint attrs[]={EGL_SURFACE_TYPE,EGL_WINDOW_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES2_BIT,
 EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_NONE};
 EGLConfig cfg;EGLint n=0,vid=0;assert(api.ChooseConfig(d,attrs,&cfg,1,&n)&&n);
 assert(api.GetConfigAttrib(d,cfg,EGL_NATIVE_VISUAL_ID,&vid));
 XVisualInfo match={0};match.visualid=vid;int count=0;XVisualInfo *vi=XGetVisualInfo(x,VisualIDMask,&match,&count);assert(vi&&count);
 Colormap cm=XCreateColormap(x,RootWindow(x,vi->screen),vi->visual,AllocNone);
 XSetWindowAttributes wa={0};wa.colormap=cm;
 Window win=XCreateWindow(x,RootWindow(x,vi->screen),0,0,320,180,0,vi->depth,InputOutput,vi->visual,CWColormap,&wa);
 assert(win);XMapWindow(x,win);XSync(x,False);
 NvLabEglWindow w={0};assert(nv_lab_egl_open(&w,&api,d,(EGLNativeWindowType)win,1));
 assert(w.width==320&&w.height==180);
 glViewport(0,0,w.width,w.height);glClearColor(.25f,.5f,.75f,.5f);glClear(GL_COLOR_BUFFER_BIT);
 unsigned char px[4]={0};glReadPixels(1,1,1,1,GL_RGBA,GL_UNSIGNED_BYTE,px);
 assert(px[0]>=63&&px[0]<=64&&px[1]>=127&&px[1]<=128&&px[2]>=191&&px[2]<=192&&px[3]>=127&&px[3]<=128);
 assert(glGetError()==GL_NO_ERROR);assert(nv_lab_egl_present(&w));
 assert(nv_lab_egl_pause(&w));assert(nv_lab_egl_resume(&w));
 XResizeWindow(x,win,640,360);XSync(x,False);
 glClear(GL_COLOR_BUFFER_BIT);assert(nv_lab_egl_present(&w));assert(nv_lab_egl_size(&w));
 assert(w.width==640&&w.height==360);
 printf("PASS: real EGL window, RGBA alpha=%u, presentation, pause/resume, resize; GL=%s\n",px[3],glGetString(GL_RENDERER));
 assert(nv_lab_egl_close(&w));assert(terminate(d));dlclose(lib);
 XDestroyWindow(x,win);XFreeColormap(x,cm);XFree(vi);XCloseDisplay(x);
}
