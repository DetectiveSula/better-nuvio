#ifndef NV_LAB_EGL_WINDOW_H
#define NV_LAB_EGL_WINDOW_H
/* Isolated feasibility prototype. Not linked into libnuvio or any TPK.
 * A window provider must supply an INITIALIZED display and an EXCLUSIVE EGL
 * native window. NUI Window.NativeHandle alone does not establish either.
 * All operations belong to one render thread. The provider owns the window,
 * display, input, lifecycle and video plane; this module owns only EGL objects.
 */
#include <EGL/egl.h>
#include <pthread.h>
typedef struct {
  EGLBoolean (*ChooseConfig)(EGLDisplay,const EGLint *,EGLConfig *,EGLint,EGLint *);
  EGLBoolean (*GetConfigAttrib)(EGLDisplay,EGLConfig,EGLint,EGLint *);
  EGLBoolean (*BindAPI)(EGLenum);
  EGLSurface (*CreateWindowSurface)(EGLDisplay,EGLConfig,EGLNativeWindowType,const EGLint *);
  EGLContext (*CreateContext)(EGLDisplay,EGLConfig,EGLContext,const EGLint *);
  EGLBoolean (*MakeCurrent)(EGLDisplay,EGLSurface,EGLSurface,EGLContext);
  EGLContext (*GetCurrentContext)(void);
  EGLBoolean (*SwapInterval)(EGLDisplay,EGLint);
  EGLBoolean (*SwapBuffers)(EGLDisplay,EGLSurface);
  EGLBoolean (*QuerySurface)(EGLDisplay,EGLSurface,EGLint,EGLint *);
  EGLBoolean (*DestroyContext)(EGLDisplay,EGLContext);
  EGLBoolean (*DestroySurface)(EGLDisplay,EGLSurface);
} NvLabEglApi;
enum { NV_LAB_EGL_EMPTY, NV_LAB_EGL_ACTIVE, NV_LAB_EGL_PAUSED, NV_LAB_EGL_FAILED };
typedef struct {
  NvLabEglApi api;
  EGLDisplay display;
  EGLSurface surface;
  EGLContext context;
  pthread_t owner;
  int state, width, height;
} NvLabEglWindow;
/* Zero-init once; failure is sticky until a new process/explicit re-init.
 * Never retry or hot-switch a live renderer's textures into another context. */
int nv_lab_egl_open(NvLabEglWindow *,const NvLabEglApi *,EGLDisplay,
                    EGLNativeWindowType,int exclusive);
int nv_lab_egl_present(NvLabEglWindow *);
int nv_lab_egl_pause(NvLabEglWindow *);
int nv_lab_egl_resume(NvLabEglWindow *);
int nv_lab_egl_size(NvLabEglWindow *);
int nv_lab_egl_close(NvLabEglWindow *);
/* Caller keeps the returned dlopen handle alive until after close. No EGL
 * DT_NEEDED and no assumptions about Samsung's private native-window ABI. */
void *nv_lab_egl_load(NvLabEglApi *);
#endif
