#ifndef S90_AUTO_H
#define S90_AUTO_H
#include <stddef.h>
#if defined(NV_TPK) && defined(NV_SEM_ATUALIZACAO) && !defined(NV_TPK40)
int s90_auto_running(void);
int s90_auto_start(const char *body);
void s90_auto_cancel(int user);
void s90_auto_state(char *out,size_t n);
int s90_auto_report(char *out,size_t n,const char *run);
void s90_auto_frame(double frame,double draw,double update,double handoff,unsigned uploads,unsigned quality,unsigned context,int width,int height);
void s90_auto_art(unsigned total,unsigned decode,unsigned queued,unsigned upload);
void s90_auto_key_wait(unsigned ms);
void s90_auto_key_handoff(unsigned ms);
void s90_auto_scene_tick(float dt,unsigned now);
int app_lab_scene(int scene);
void app_lab_preview_tick(float dt,unsigned now);
unsigned app_lab_context(void);
#else
#define s90_auto_running() 0
#define s90_auto_cancel(user) ((void)0)
#define s90_auto_frame(...) ((void)0)
#define s90_auto_art(...) ((void)0)
#define s90_auto_key_wait(ms) ((void)0)
#define s90_auto_key_handoff(ms) ((void)0)
#define s90_auto_scene_tick(dt,now) ((void)0)
#endif
#endif
