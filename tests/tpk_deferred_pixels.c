// Investigation only: compare Samsung's current composition with Android's
// existing deferred-background implementation. No production switch is changed.
#include "../src/gfx.c"
#include "dados.h"
#include <assert.h>

enum { W = 1920, H = 1080, BYTES = W * H * 4 };
static void scene(int deferred, int kind) {
  const float top[] = {.11f, .13f, .19f};
  dinAdiadoOk = deferred;
  gfx_novo_quadro(); gfx_sem_recorte();
  glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
  gfx_fundo_din_desenhar(top, .65f);
  for (int i = 0; i < 12; i++) {
    GfxRect r = {30 + (i % 6) * 312.0f, 100 + (i / 6) * 460.0f, 280, 420};
    float radius = kind ? .07f : 0;
    gfx_cor(r, radius, .13f + i * .031f, .18f, .29f, 1);
    gfx_mascara_opaca(r, radius * r.h);
    if (kind >= 2) gfx_anel(r, radius, 2, .8f, .9f, 1, .6f);
  }
  if (kind == 2) gfx_cor((GfxRect){0,0,W,H}, 0, .01f, .02f, .04f, .27f);
  if (kind == 3) gfx_vidro((GfxRect){160,180,1600,720}, .07f, GFX_VIDRO_PAINEL, .1f, .8f, 1);
  if (kind == 4) gfx_furo((GfxRect){200,200,600,400});
  gfx_ambiente_descarregar(); glFinish();
}
int main(int argc, char **argv) {
  assert(argc == 2); setvbuf(stdout, NULL, _IOLBF, 0);
  setenv("NUVIO_DADOS", argv[1], 1); dados_iniciar(NULL); ajustes_dir(argv[1]);
  setenv("NUVIO_SHOT_VIDRO_FOSCO", "1", 1); setenv("NUVIO_SHOT_VIDRO_QUAL", "2", 1);
  ajustes_teste_vidro_env();
  assert(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) == 0);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
  SDL_Window *w = SDL_CreateWindow("composition probe", 0, 0, 64, 64, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
  assert(w && SDL_GL_CreateContext(w));
  GLuint fbo, texture; glGenTextures(1, &texture); glBindTexture(GL_TEXTURE_2D, texture);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, W, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
  glGenFramebuffers(1, &fbo); glBindFramebuffer(GL_FRAMEBUFFER, fbo);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
  assert(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
  glViewport(0,0,W,H); gfx_tamanho_alvo(W,H); assert(gfx_iniciar());
  unsigned char *before = malloc(BYTES), *after = malloc(BYTES), *control = malloc(BYTES); assert(before && after && control);
  const char *names[] = {"square-cards", "rounded-cards", "veil", "glass", "video-hole"};
  for (int kind = 0; kind < 5; kind++) {
    double fill[2]; int draws[2];
    for (int variant = 0; variant < 2; variant++) {
      gfx_vidro_sujar();
      for (int warm = 0; warm < 8; warm++) scene(variant, kind);
      fill[variant] = gfx_fill_gpu; draws[variant] = gfx_n_rect;
      glReadPixels(0,0,W,H,GL_RGBA,GL_UNSIGNED_BYTE,variant ? after : before);
      assert(glGetError() == GL_NO_ERROR);
    }
    int pixels = 0, alpha = 0, maximum = 0;
    for (int p = 0; p < BYTES; p += 4) {
      int different = 0;
      for (int c = 0; c < 4; c++) {
        int delta = abs((int)before[p+c] - after[p+c]);
        if (delta) different = 1;
        if (delta > maximum) maximum = delta;
      }
      pixels += different; alpha += before[p+3] != after[p+3];
    }
    gfx_vidro_sujar();
    for (int warm = 0; warm < 8; warm++) scene(0, kind);
    glReadPixels(0,0,W,H,GL_RGBA,GL_UNSIGNED_BYTE,control);
    int controlExact = !memcmp(before, control, BYTES);
    printf("[composition-probe] %s changed=%d/%d alpha-changed=%d max-delta=%d submitted-fill=%.4f->%.4f draws=%d->%d exact=%s control-exact=%s\n",
           names[kind], pixels, W*H, alpha, maximum, fill[0], fill[1], draws[0], draws[1], pixels ? "no" : "yes", controlExact ? "yes" : "no");
    assert(controlExact);
  }
  free(before); free(after); free(control); gfx_encerrar(); SDL_Quit();
}
