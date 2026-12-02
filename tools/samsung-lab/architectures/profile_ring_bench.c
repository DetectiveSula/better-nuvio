/* Saturated offscreen throughput and CPU submission time, not TV FPS. */
#define NV_LAB_BENCH
#define main pixel_test_main
#include "profile_ring_pixels.c"
#undef main
#include <sys/resource.h>
static double clockms(void){return SDL_GetPerformanceCounter()*1000.0/SDL_GetPerformanceFrequency();}
int main(int argc,char **argv){
 assert(argc==3);int ring=atoi(argv[2]);assert(ring>=0&&ring<=2);setvbuf(stdout,NULL,_IOLBF,0);
 setenv("NUVIO_DADOS",argv[1],1);dados_iniciar(NULL);ajustes_dir(argv[1]);
 setenv("NUVIO_SHOT_VIDRO_FOSCO","1",1);setenv("NUVIO_SHOT_VIDRO_QUAL","2",1);ajustes_teste_vidro_env();
 assert(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_TIMER)==0);
 SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,2);SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,1);
 SDL_Window *win=SDL_CreateWindow("offline target benchmark",0,0,64,64,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);assert(win);
 SDL_GLContext ctx=SDL_GL_CreateContext(win);assert(ctx);SDL_GL_SetSwapInterval(0);
 GfxMini output={0};assert(gfx_mini_alvo(&output,W,H));glBindFramebuffer(GL_FRAMEBUFFER,output.fbo);
 glViewport(0,0,W,H);gfx_tamanho_alvo(W,H);assert(gfx_iniciar());
 memset(&calls,0,sizeof calls);double start=clockms();
 for(int i=0;i<(ring==1?3:1);i++)assert(gfx_mini_alvo(&targets[i],1280,720));
 glFinish();double allocation=clockms()-start;unsigned allocations=calls.allocations;
 for(int f=0;f<72;f++)draw(ring,f%FRAMES,1);glFinish();
 enum { N=240 };double frame[N],fill=0;unsigned rects=0,captures=0,passes=0;
 memset(&calls,0,sizeof calls);start=clockms();
 for(int f=0;f<N;f++){
  double before=clockms();draw(ring,f%FRAMES,1);frame[f]=clockms()-before;
  fill+=gfx_fill_gpu;rects+=gfx_n_rect;captures+=gfx_vidro_capturas;passes+=gfx_vidro_passadas;
 }
 double submitted=clockms()-start;glFinish();double complete=clockms()-start;
 assert(glGetError()==GL_NO_ERROR);struct rusage rss;assert(!getrusage(RUSAGE_SELF,&rss));
 printf("{\"variant\":%d,\"renderer\":\"%s\",\"frames\":%d,\"allocation_ms\":%.6f,\"target_allocations\":%u,\"target_bytes\":%d,\"process_peak_rss_bytes\":%ld,\"submit_total_ms\":%.6f,\"complete_total_ms\":%.6f,\"draws\":%u,\"clears\":%u,\"queries\":%u,\"fbo_binds\":%u,\"texture_allocations_during_frames\":%u,\"texture_images_during_frames\":%u,\"rects\":%u,\"captures\":%u,\"blur_passes\":%u,\"submitted_fill_sum\":%.6f,\"cpu_frame_ms\":[",
 ring,glGetString(GL_RENDERER),N,allocation,allocations,(ring==1?3:1)*1280*720*4,rss.ru_maxrss,submitted,complete,calls.draws,calls.clears,calls.queries,calls.binds,calls.allocations,calls.teximages,rects,captures,passes,fill);
 for(int f=0;f<N;f++)printf("%s%.6f",f?",":"",frame[f]);puts("]}");
 for(int i=0;i<(ring==1?3:1);i++)gfx_mini_liberar(&targets[i]);
 gfx_encerrar();gfx_mini_liberar(&output);SDL_GL_DeleteContext(ctx);SDL_DestroyWindow(win);SDL_Quit();return 0;
}
