/* Test-only driver-call counters; never compiled into a shipped library. */
#include "gl_compat.h"
static struct { unsigned draws,clears,queries,binds,teximages,allocations; } calls;
static void countDraw(GLenum m,GLint f,GLsizei n){calls.draws++;glDrawArrays(m,f,n);}
static void countClear(GLbitfield m){calls.clears++;glClear(m);}
static void countGet(GLenum n,GLint *p){calls.queries++;glGetIntegerv(n,p);}
static void countGetFloat(GLenum n,GLfloat *p){calls.queries++;glGetFloatv(n,p);}
static void countBind(GLenum t,GLuint b){calls.binds++;glBindFramebuffer(t,b);}
static void countGen(GLsizei n,GLuint *p){calls.allocations+=n;glGenTextures(n,p);}
static void countImage(GLenum t,GLint l,GLint i,GLsizei w,GLsizei h,GLint b,GLenum f,GLenum y,const void *p){calls.teximages++;glTexImage2D(t,l,i,w,h,b,f,y,p);}
#define glDrawArrays countDraw
#define glClear countClear
#define glGetIntegerv countGet
#define glGetFloatv countGetFloat
#define glBindFramebuffer countBind
#define glGenTextures countGen
#define glTexImage2D countImage
