// Actual Sources renderer, keyboard navigation and before/after pixel fixtures.
// Offline transport; screenshots contain synthetic episode sources only.
#ifndef NV_SOURCES_IMPLEMENTATION
#define NV_SOURCES_IMPLEMENTATION "../src/streams.c"
#endif
#include NV_SOURCES_IMPLEMENTATION
#include "streamidentity.h"
#include "catalogo.h"
#include "nvtmp.h"
#include "player.h"
#include "ajustes.h"
#include "faixas.h"
#include "gfx.h"
#include "text.h"
#include "tex_cache.h"
#include "episodios.h"
#include "streams.h"
#include "plrilha.h"
#include "video.h"
#include "badges.h"
#include "idioma.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static GLuint fbo, fboTex;
enum { LW = 1920, LH = 1080 };
static const char *saida;
static unsigned char quadro[LW * LH * 3];
static int noPlayer;
static Uint32 relogio = 100000;

static void salvar(const char *id) {
  SDL_Surface *s = SDL_CreateRGBSurface(0, LW, LH, 24, 0xff, 0xff00, 0xff0000, 0);
  char nome[700];
  glFinish(); glBindFramebuffer(GL_FRAMEBUFFER, fbo); glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(0, 0, LW, LH, GL_RGB, GL_UNSIGNED_BYTE, quadro);
  for (int y = 0; y < LH; y++)
    memcpy((unsigned char *)s->pixels + y * s->pitch, quadro + (size_t)(LH - 1 - y) * LW * 3, (size_t)LW * 3);
  snprintf(nome, sizeof nome, "%s-%s.png", saida, id);
  assert(IMG_SavePNG(s, nome) == 0);
  SDL_FreeSurface(s);
  printf("captura: %s\n", nome);
}

static void quadros(int n) {
  for (int i = 0; i < n; i++) {
    relogio += 16;
    SDL_PumpEvents(); txt_novo_quadro(); tex_novo_quadro(); tex_bombear(8);
    if (noPlayer) player_atualizar(1.f / 60, relogio);
    stream_folha_atualizar(1.f / 60, relogio);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo); glViewport(0, 0, LW, LH);
    glClearColor(0.025f, 0.025f, 0.03f, 1); glClear(GL_COLOR_BUFFER_BIT);
    gfx_novo_quadro();
    if (noPlayer) player_desenhar(relogio);
    else {
      gfx_cor((GfxRect){ 0, 0, LW, LH }, 0, .26f, .17f, .12f, 1);
      gfx_cor((GfxRect){ 0, 0, LW, 360 }, 0, .55f, .36f, .22f, 1);
    }
    stream_folha_desenhar(relogio);
    stream_resolver_confirmacao_desenhar();
    if (noPlayer) plrilha_desenhar(relogio);
  }
}
static void tecla(SDL_Keycode k) {
  SDL_Event e; memset(&e, 0, sizeof e);
  e.type = SDL_KEYDOWN; e.key.keysym.sym = k;
  stream_folha_evento(&e);
  quadros(2);
}



static const char *rows="{\"streams\":["
 "{\"url\":\"https://video.invalid/remux.mkv\",\"name\":\"4K DV REMUX\",\"behaviorHints\":{\"filename\":\"Teen.Titans.Go.S03E02.2160p.BluRay.REMUX.DV.HEVC-FGT.mkv\",\"videoSize\":8000000000}},"
 "{\"url\":\"https://video.invalid/remux.mkv\",\"name\":\"4K DV REMUX\",\"behaviorHints\":{\"filename\":\"Teen.Titans.Go.S03E02.2160p.BluRay.REMUX.DV.HEVC-FGT.mkv\",\"videoSize\":8000000000}},"
 "{\"url\":\"https://video.invalid/web.mkv\",\"name\":\"1080p WEB-DL\",\"behaviorHints\":{\"filename\":\"Teen.Titans.Go.S03E02.1080p.WEB-DL.x264-FLUX.mkv\",\"videoSize\":900000000}},"
 "{\"url\":\"https://video.invalid/encode.mkv\",\"name\":\"1080p BluRay\",\"behaviorHints\":{\"filename\":\"Teen.Titans.Go.S03E02.1080p.BluRay.x264-QxR.mkv\",\"videoSize\":450000000}},"
 "{\"url\":\"https://video.invalid/hunger.mkv\",\"name\":\"4K DV REMUX\",\"streamData\":{\"parsedFile\":{\"type\":\"movie\",\"title\":\"The Hunger Games\"},\"ids\":{\"imdbId\":\"tt1392170\"}}}]}";
int main(int argc,char **argv){
 assert(argc==2);saida=argv[1];
  SDL_SetHint("SDL_MAC_BACKGROUND_APP", "1");
  assert(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) == 0);
  IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
  SDL_Window *w = SDL_CreateWindow("Nuvio: texto do addon", 0, 0, 64, 64, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
  assert(w);
  SDL_GLContext gl = SDL_GL_CreateContext(w); assert(gl); SDL_GL_SetSwapInterval(0);
  glGenTextures(1, &fboTex); glBindTexture(GL_TEXTURE_2D, fboTex);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, LW, LH, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
  glGenFramebuffers(1, &fbo); glBindFramebuffer(GL_FRAMEBUFFER, fbo);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, fboTex, 0);
  assert(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
  glViewport(0, 0, LW, LH); gfx_tamanho_alvo(LW, LH); assert(gfx_iniciar());
  assert(txt_iniciar("deploy/app", 1)); tex_iniciar(64);
  gfx_icones_dir("deploy/app/art");
  badges_carregar("deploy/app/art");
  { char caminho[700]; FILE *f;
    snprintf(caminho, sizeof caminho, "%s/ajustes.txt", getenv("NUVIO_DADOS"));
    f = fopen(caminho, "w"); assert(f);
    fprintf(f, "idioma 1\nselected_theme 2\nvidroLocal 1\nfonteInterface %d\nfonteTextoLocal 0\n",
            TXT_FAMILIA_MONTSERRAT);
    fclose(f);
    ajustes_dir(getenv("NUVIO_DADOS")); }
  ajustes_iniciar();

 CatItem item={0};snprintf(item.imdb,sizeof item.imdb,"tt2771780");snprintf(item.tipo,sizeof item.tipo,"series");snprintf(item.titulo,sizeof item.titulo,"Teen Titans Go!");cat_definir_tudo(&item,1,NULL,0);
 CatEp ep={.temporada=3,.episodio=2};snprintf(ep.nome,sizeof ep.nome,"Leg Day");cat_definir_episodios(0,&ep,1);
 Stream *v=NULL;int count=stream_pedido_extrair(rows,"Fixture","tt2771780:3:2","tt2771780:3:2","series",&v);assert(count==4);
 for(int k=0;k<count;k++){v[k].emCache=1;strcpy(v[k].audioIdiomas,"en");strcpy(v[k].provedor,"TB Instant");}
 Stream swap=v[0];v[0]=v[2];v[2]=swap; // Recommendation starts below a WEB-DL in addon order.
 stream_definir_alvo("tt2771780:3:2");stream_definir_lista(v,count);free(v);
 stream_folha_nome("Teen Titans Go!");stream_folha_item(0);stream_folha_contexto("S3 E2 · Leg Day");stream_folha_abrir();quadros(50);
 salvar("01-list");
 long primitives=0,captures=0;for(int k=0;k<120;k++){quadros(1);primitives+=gfx_n_rect;captures+=gfx_vidro_capturas;}
 printf("WORKLOAD primitives_per_frame=%.3f glass_captures_per_frame=%.3f frames=120\n",primitives/120.0,captures/120.0);
#ifndef NV_SOURCES_BASELINE
 char cardService[128],cardSubtitle[640],cardSize[32];
 cartaoServico(stream_item(0),cardService,sizeof cardService);assert(!strcmp(cardService,"TB Instant"));
 cartaoSubtitulo(stream_item(0),cardSubtitle,sizeof cardSubtitle);assert(strstr(cardSubtitle,"Teen Titans Go")&&strstr(cardSubtitle,"English"));
 Stream sized={.tamanhoMB=680};cartaoTamanho(&sized,cardSize,sizeof cardSize);assert(!strcmp(cardSize,"680 MB"));
 sized.tamanhoMB=1331;cartaoTamanho(&sized,cardSize,sizeof cardSize);assert(strstr(cardSize,"1.3")&&strstr(cardSize,"GB"));
 assert(strstr(tituloFolha(),"S3 E2")&&strstr(tituloFolha(),"Leg Day"));
 assert(ajustes_fonte_ordem_addon());assert(folhaAuto!=0);
 assert(nOrdem==3);assert(ordem[0]==folhaAuto);assert(dupCount[ordem[0]]==2);
 unsigned revision=folhaDadosVersao;float heights[3];for(int k=0;k<3;k++)heights[k]=linhaH[k];
 quadros(120);assert(folhaDadosVersao==revision);for(int k=0;k<3;k++)assert(linhaH[k]==heights[k]);
 int selected=filtrado(foco);tecla(SDLK_RIGHT);quadros(30);assert(nOrdem==4&&filtrado(foco)==selected);salvar("02-expanded");
 tecla(SDLK_DOWN);quadros(20);assert(dupRoot[filtrado(foco)]==selected);
 tecla(SDLK_LEFT);quadros(30);assert(nOrdem==3&&filtrado(foco)==selected);salvar("03-collapsed");
 tecla(SDLK_i);quadros(30);assert(stream_detalhe_aberto());assert(strstr(detArq,"Teen.Titans.Go"));salvar("04-details");tecla(SDLK_ESCAPE);quadros(30);
 // Navigate to header without changing the selected source; choose Filters.
 tecla(SDLK_UP);tecla(SDLK_UP);assert(grupo==-1);foco=0;assert(botaoDe(foco)==BT_FILTROS);tecla(SDLK_RETURN);quadros(20);assert(filtrosAberto);salvar("05-filters");
 for(int k=0;k<3;k++)tecla(SDLK_DOWN);tecla(SDLK_RETURN);quadros(20);assert(filtrosCategoria==FONTEFILTRO_RESOLUCAO);salvar("06-filter-resolution");
 tecla(SDLK_ESCAPE);assert(filtrosAberto&&filtrosCategoria==-1);tecla(SDLK_ESCAPE);assert(!filtrosAberto&&stream_folha_aberta());
 // Apply/undo a real persistent exclusion and verify no settings value is lost.
 FonteFiltroConfig original,changed;fontefalha_filtro(&original);
 filtrosAberto=1;filtrosCategoria=FONTEFILTRO_RESOLUCAO;filtrosFoco=2;
 filtrosAcao(2,0);fontefalha_filtro(&changed);
 assert(changed.excluir[FONTEFILTRO_RESOLUCAO]==(original.excluir[FONTEFILTRO_RESOLUCAO]^fontefiltro_bit(FONTEFILTRO_RESOLUCAO,2)));
 assert(botaoLigado(BT_FILTROS));filtrosAcao(2,0);fontefalha_filtro(&changed);assert(!memcmp(&original,&changed,sizeof original));
 filtrosAberto=0;filtrosCategoria=-1;
 // Live TV retains its source actions and bypasses VOD grouping/filters.
 Stream live={.fileIdx=-1,.altura=1080};snprintf(live.url,sizeof live.url,"https://video.invalid/live");snprintf(live.rotulo,sizeof live.rotulo,"Fixture channel");snprintf(live.provedor,sizeof live.provedor,"Live fixture");
 stream_folha_canal(1);stream_filtro_tipo("tv");stream_definir_alvo("fixture:channel");stream_definir_lista(&live,1);stream_folha_nome("");stream_folha_item(-1);stream_folha_contexto("Fixture channel");stream_folha_abrir();quadros(40);
 assert(nOrdem==1);assert(botaoDe(0)==(video_pode_forcar_sdr()?BT_SEM_HDR:BT_RECARREGAR));salvar("07-live");
 puts("PASS Sources: exact episode header; wrong movie removed before recommendation; pinned recommendation; verified duplicate expand/collapse; fixed row heights; cached idle projection; Info details; nested Filters and Back restoration");
#endif
 aberta=0;txt_encerrar();gfx_encerrar();SDL_Quit();return 0;
}
