/* POSTER FAST-SCROLL HARNESS (Samsung .tpk policy, Mac host).
 *
 * Drives the REAL tex_cache.c (network + decode threads, disk cache, GL
 * uploads on the main context) with a simulated slow network and a home of
 * ROWS x COLS posters that is scrolled the way the owner does on the TV:
 * cold start, fast key-repeat down, back up, and a second pass.
 *
 * Only the network is fake: rede_baixar_bin sleeps a per-URL latency
 * (300..1500 ms, median ~650 ms, the C9/S90C trace numbers) and returns a real
 * 500x750 JPEG. Everything else is the production path.
 *
 * Per frame it replicates what home.c does for posters: tex_bombear(3),
 * tex_novo_quadro(), homeResidencia (focus row +-N), homePrecarregarVertical
 * (one lookahead request on the entering side), then the draw requests for
 * every card inside the cull band with the same tex_pedido_fora levels.
 *
 * Output: hit rate (visible card-frames that had a texture), load latency
 * (first visible -> first texture), "reloads" (a poster that had a texture,
 * lost it, and was visible without one), downloads/decodes per URL and
 * main-thread cache time per frame. Mac timings are a proxy, not TV numbers. */
#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>
#include <unistd.h>
#include "../src/perfiltv.h"
static long vistoSemArte, vistoEsqueleto, semTex, semTexSemCopia;
static PtvPlataforma testPlatform = PTV_TPK;
#define ptv_plataforma() testPlatform
#define rede_baixar_bin redeTeste
/* The fake network honours the cancel flag the .tpk scheduler raises
 * (redeAgendar), like rede.c's progress callback does on the TV. */
char *redeTesteCancel(const char *url, int timeout, long *n, volatile int *cancel);
#define NV_TEX_TEST_REDE_CANCEL redeTesteCancel
/* tex_cache.c declares the hook as `extern void NV_TEX_TEST_AFTER_POP(void);`
 * and calls `NV_TEX_TEST_AFTER_POP();` in threadDecode. Pasting the argument
 * turns the first into a plain declaration and the second into a call that
 * passes the URL just popped (urlOrig is in scope there). */
void psDecodeAtraso(const char *url);
void psDecodeDecl(void);
#define PS_POP_void psDecodeDecl(void)
#define PS_POP_ psDecodeAtraso(urlOrig)
#define NV_TEX_TEST_AFTER_POP(...) PS_POP_ ## __VA_ARGS__
#include "../src/tex_cache.c"
#undef rede_baixar_bin
#undef ptv_plataforma

#define ROWS 20
#define COLS 20
#define TELA_W 1920.0f
#define TELA_H 1080.0f
#define CARD_W 212.0f
#define CARD_H 318.0f
#define CARD_PASSO 232.0f
#define ROW_PASSO 410.0f
#define FOCO_Y 560.0f

static unsigned char *jpg; static long njpg;
static volatile int downloads;
static int dlPorUrl[ROWS][COLS];
static pthread_mutex_t dlMtx = PTHREAD_MUTEX_INITIALIZER;

/* PS_SLOW_ROWS="1,4": those rows' posters come from a slow host
 * (slow.example) that takes PS_SLOW_MS (default 8000) per request, and with
 * PS_SLOW_FAIL=1 then fails (a timeout). Every other row is the normal host. */
static int linhaLenta(int r) {
  const char *e = getenv("PS_SLOW_ROWS");
  if (!e) return 0;
  for (const char *p = e; *p; ) {
    char *fim; long v = strtol(p, &fim, 10);
    if (fim == p) break;
    if (v == r) return 1;
    p = *fim ? fim + 1 : fim;
  }
  return 0;
}
static int urlRC(const char *url, int *r, int *c) {
  const char *p = strstr(url, "/r");
  return p && sscanf(p, "/r%d_c%d", r, c) == 2;
}
static int dormir(int ms, volatile int *cancel) {
  for (; ms > 0; ms -= 10) {
    if (cancel && *cancel) return 1;
    usleep((useconds_t)(ms < 10 ? ms : 10) * 1000);
  }
  return cancel && *cancel;
}
static volatile int cancelados;
char *redeTesteCancel(const char *url, int timeout, long *n, volatile int *cancel) {
  int r = 0, c = 0;
  unsigned h = 2166136261u;
  (void)timeout;
  for (const char *p = url; *p; p++) h = (h ^ (unsigned char)*p) * 16777619u;
  /* 300..1500 ms, skewed low: median ~650 ms. */
  if (strstr(url, "://slow.example/")) {
    int ms = getenv("PS_SLOW_MS") ? atoi(getenv("PS_SLOW_MS")) : 8000;
    if (dormir(ms, cancel)) { __sync_fetch_and_add(&cancelados, 1); *n = 0; return NULL; }
    if (getenv("PS_SLOW_FAIL")) { *n = 0; return NULL; }
  } else if (!getenv("PS_PREWARM")) {
    double u = (h % 1000) / 1000.0; int ms = 300 + (int)(1200.0 * u * u);
    if (dormir(ms, cancel)) { __sync_fetch_and_add(&cancelados, 1); *n = 0; return NULL; } }
  char *b = malloc((size_t)njpg);
  memcpy(b, jpg, (size_t)njpg); *n = njpg;
  __sync_fetch_and_add(&downloads, 1);
  if (urlRC(url, &r, &c) && r >= 0 && r < ROWS && c >= 0 && c < COLS) {
    pthread_mutex_lock(&dlMtx); dlPorUrl[r][c]++; pthread_mutex_unlock(&dlMtx);
  }
  return b;
}
char *redeTeste(const char *url, int timeout, long *n) { return redeTesteCancel(url, timeout, n, NULL); }

/* TV-like decode cost (Mac decodes a poster ~5x faster than the S90C). */
static volatile int decodes;
/* PS_HERO_MS: decode cost of a full-screen hero backdrop (the S90C log shows
 * ~1000 ms for a 3840x2160 source reduced to 1280x720). */
void psDecodeAtraso(const char *u) {
  static int ms = -1, heroMs = -1;
  if (ms < 0) ms = getenv("PS_PREWARM") ? 0 : getenv("PS_DECODE_MS") ? atoi(getenv("PS_DECODE_MS")) : 35;
  if (heroMs < 0) heroMs = getenv("PS_PREWARM") ? 0 : getenv("PS_HERO_MS") ? atoi(getenv("PS_HERO_MS")) : 0;
  int hero = strstr(u, "/hero/") != NULL;
  if (!hero) __sync_fetch_and_add(&decodes, 1);
  int d = hero ? heroMs : ms;
  if (d > 0) usleep((useconds_t)d * 1000);
}
static double agoraMs(void) {
  struct timeval tv; gettimeofday(&tv, NULL);
  return tv.tv_sec * 1000.0 + tv.tv_usec / 1000.0;
}
static void heroUrl(char *dst, int r) {
  snprintf(dst, 160, "https://img.example/hero/h%d.jpg", r);
}
static void url(char *dst, int r, int c) {
  if (linhaLenta(r)) snprintf(dst, 160, "https://slow.example/p/r%d_c%d.jpg", r, c);
  else snprintf(dst, 160, "https://image.tmdb.org/t/p/w342/r%d_c%d.jpg", r, c);
}

/* per poster bookkeeping */
static double primeiroVisto[ROWS][COLS], primeiraTex[ROWS][COLS];
static int teveTex[ROWS][COLS], perdeu[ROWS][COLS], faltandoVisivel[ROWS][COLS];
static double perdaEm[ROWS][COLS];
static double esperaRecarga[4096]; static int nRecarga;

typedef struct { long visiveis, comTex; } Fase;
static Fase fases[12];
static const char *nomeFase[12] = {"cold-dwell", "down-1", "bottom", "up-1", "top",
                                   "down-2", "up-2", "top-2", "pre-detail", "detail",
                                   "return", "return-1st"};
/* PS_DETAIL=1: after top-2, settle on row 6, open a details page (home is not
 * drawn: app.c skips home_desenhar while detail_cobre_tela) that shows a
 * backdrop, then episodes (640 px stills), cast (185 px) and related posters
 * (212 px) one section at a time, then come back. "return-1st" is the first
 * home frame after closing: anything below 100% is a grey card the person
 * had already seen loaded. */
static int emDetalhe, detSecao;
static double frameMs[20000]; static int nFrame;

static float scrollY = 0.0f, velY = 0.0f;
static int foco = 0;
static TexLookahead adiante;

static float rowY(int r) { return FOCO_Y + r * ROW_PASSO - scrollY; }

static void homeResidencia(void) {
  tex_residencia_inicio(foco);
  for (int r = 0; r < ROWS; r++)
    for (int c = 0; c < COLS; c++) {
      float x = 80.0f + c * CARD_PASSO;
      if (x < -CARD_W * 1.5f || x > TELA_W + CARD_W) continue;
      char u[160]; url(u, r, c); tex_residencia_marcar(u, r);
    }
}

static void homePrecarregarVertical(void) {
  int parado = tex_lookahead_parado(&adiante, scrollY);
  int moving = fabsf(velY) > 120.0f;
  if (!parado && !moving) return;
  tex_grade_movendo(moving); tex_pedido_fora(0);
  int primeira = -1, ultima = -1;
  for (int r = 0; r < ROWS; r++) {
    float fy = rowY(r);
    if (fy < TELA_H + 200 && fy + 50 + CARD_H > -200) { if (primeira < 0) primeira = r; ultima = r; }
  }
  int dir = adiante.direcao < 0 ? -1 : 1, pediu = 0;
  for (int passo = 1; primeira >= 0 && passo <= tex_residencia_fileiras() && !pediu; passo++) {
    int r = (dir > 0 ? ultima : primeira) + passo * dir;
    if (r < 0 || r >= ROWS) break;
    for (int c = 0; c < COLS && !pediu; c++) {
      float x = 80.0f + c * CARD_PASSO;
      if (x < -CARD_W * 1.5f || x > TELA_W + CARD_W) continue;
      char u[160]; url(u, r, c);
      pediu = tex_lookahead_pedir(u, CARD_W);
    }
  }
  tex_grade_movendo(0); tex_grade_velocidade(0); tex_pedido_fora(0);
}

static void desenharDetalhe(int fase) {
  static const struct { const char *nome; int n; float larg; } sec[3] = {
    {"ep", 12, 640.0f}, {"cast", 16, 185.0f}, {"rel", 20, 212.0f}};
  char u[160];
  snprintf(u, sizeof u, "https://img.example/hero/detail.jpg");
  (void)tex_obter_hero(u);
  /* PS_DET_X: heavier details pages (a full season of stills, long cast). */
  int n = sec[detSecao].n * (getenv("PS_DET_X") ? atoi(getenv("PS_DET_X")) : 1);
  for (int k = 0; k < n; k++) {
    snprintf(u, sizeof u, "https://img.example/detail/%s%d.jpg", sec[detSecao].nome, k);
    GLuint tx = tex_obter_larg(u, sec[detSecao].larg);
    fases[fase].visiveis++; if (tx) fases[fase].comTex++;
  }
}

static void desenhar(int fase, double t) {
  for (int r = 0; r < ROWS; r++) {
    float y = rowY(r);
    if (!(y < TELA_H + 200 && y + 50 + CARD_H > -200)) continue;
    int naTela = y + 50 + CARD_H > 0 && y < TELA_H;
    tex_grade_movendo(0); tex_grade_velocidade(0);
    for (int c = 0; c < COLS; c++) {
      float cx = 80.0f + c * CARD_PASSO + CARD_W * 0.5f;
      if (cx < -CARD_W * 1.5f || cx > TELA_W + CARD_W) continue;
      int fora = (cx + CARD_W * 0.5f < 0.0f || cx - CARD_W * 0.5f > TELA_W) &&
                 !(r == foco && c == 0);
      tex_pedido_fora(fora ? 2 : 0);
      char u[160]; url(u, r, c);
      /* PS_CARD_W: ask at a wider width, as Continue Watching, Family and
       * the big cards do on a 4K TV (past NV_TEX_MIP_LARG). */
      static float pedeW = -1.0f;
      if (pedeW < 0.0f) pedeW = getenv("PS_CARD_W") ? (float)atof(getenv("PS_CARD_W")) : CARD_W;
      GLuint tx = tex_obter_larg(u, pedeW);
      if (fora || !naTela) continue;
      fases[fase].visiveis++;
      if (tx) fases[fase].comTex++;
      if (!primeiroVisto[r][c]) primeiroVisto[r][c] = t;
      if (tx) {
        if (!teveTex[r][c]) { teveTex[r][c] = 1; primeiraTex[r][c] = t; }
        if (faltandoVisivel[r][c]) {
          if (nRecarga < 4096) esperaRecarga[nRecarga++] = t - perdaEm[r][c];
          faltandoVisivel[r][c] = 0;
        }
      } else if (teveTex[r][c] && !faltandoVisivel[r][c]) {
        faltandoVisivel[r][c] = 1; perdeu[r][c]++; perdaEm[r][c] = t;
      }
      // A seen poster drawn as the loading card: no texture and no tiny copy.
      if (!tx && teveTex[r][c]) { vistoSemArte++; if (!tex_lembranca(u, NULL)) vistoEsqueleto++; }
      /* Any visible card without its texture, seen this run or not: with
       * PS_LEMBRA the second launch finds the copies kept by the first. */
      if (!tx) { semTex++; if (!tex_lembranca(u, NULL)) semTexSemCopia++; }
    }
  }
  tex_pedido_fora(0);
}

static int cmpd(const void *a, const void *b) {
  double x = *(const double *)a, y = *(const double *)b; return x < y ? -1 : x > y;
}
static double pct(double *v, int n, double p) {
  if (!n) return 0; qsort(v, (size_t)n, sizeof *v, cmpd);
  int i = (int)(p * (n - 1) + 0.5); return v[i];
}

/* one simulated frame at 60 fps */
static double t0;
static int heroLigado;
/* Worst main-thread frame, split by phase (PS_FASES=1 prints the top 5). */
typedef struct { double total, bomb, novo, ahead, des; int fase; double t; } QuadroFases;
static QuadroFases piores[5];
static void anotarPior(QuadroFases q) {
  for (int k = 0; k < 5; k++) if (q.total > piores[k].total) {
    memmove(&piores[k + 1], &piores[k], sizeof piores[0] * (size_t)(4 - k));
    piores[k] = q; return;
  }
}
static void quadro(int fase) {
  double ini = agoraMs(), m1, m2, m3, m4;
  tex_bombear(3);
  m1 = agoraMs();
  tex_novo_quadro();
  m2 = agoraMs();
  { float alvo = foco * ROW_PASSO, antes = scrollY;
    scrollY += (alvo - scrollY) * 0.22f;
    if (fabsf(alvo - scrollY) < 0.3f) scrollY = alvo;
    velY = (scrollY - antes) * 60.0f; }
  if (!emDetalhe) { homeResidencia(); homePrecarregarVertical(); }
  m3 = agoraMs();
  if (heroLigado && !emDetalhe) {   /* home.c: focused hero every frame + heroAquecerVizinhos once per focus */
    static int vizDe = -1; char u[160];
    heroUrl(u, foco); (void)tex_obter_hero(u);
    if (vizDe != foco) {
      vizDe = foco;
      if (foco > 0) { heroUrl(u, foco - 1); (void)tex_obter_hero_quente(u); }
      if (foco + 1 < ROWS) { heroUrl(u, foco + 1); (void)tex_obter_hero_quente(u); }
    }
  }
  m4 = agoraMs();
  if (emDetalhe) desenharDetalhe(fase); else desenhar(fase, ini - t0);
  double fim = agoraMs();
  if (nFrame < 20000) frameMs[nFrame++] = fim - ini;
  anotarPior((QuadroFases){fim - ini, m1 - ini, m2 - m1, m4 - m2, fim - m4, fase, ini - t0});
  double resto = 16.6 - (fim - ini);
  if (resto > 0) usleep((useconds_t)(resto * 1000));
}
static void dwell(int fase, int ms) {
  double fim = agoraMs() + ms; while (agoraMs() < fim) quadro(fase);
}
static void rolar(int fase, int de, int ate, int passoMs) {
  int d = ate > de ? 1 : -1;
  for (foco = de; foco != ate; ) {
    foco += d;
    double fim = agoraMs() + passoMs; while (agoraMs() < fim) quadro(fase);
  }
}

int main(int argc, char **argv) {
  const char *poster = argc > 1 ? argv[1] : "tests/amostra.jpg";
  const char *dir = argc > 2 ? argv[2] : "/tmp/nuvio-poster-scroll";
  long ram = getenv("PS_RAM") ? atol(getenv("PS_RAM")) : 2400;
  int passo = getenv("PS_PASSO") ? atoi(getenv("PS_PASSO")) : 120;
  FILE *f = fopen(poster, "rb");
  if (!f) { perror(poster); return 2; }
  fseek(f, 0, SEEK_END); njpg = ftell(f); fseek(f, 0, SEEK_SET);
  jpg = malloc((size_t)njpg); fread(jpg, 1, (size_t)njpg, f); fclose(f);
  if (!getenv("PS_WARM")) { char cmd[700]; snprintf(cmd, sizeof cmd, "rm -rf '%s'", dir); system(cmd); }
  /* The tiny copies kept between launches live next to the cache folder. */
  if (!getenv("PS_LEMBRA_MANTER")) { char arq[700]; snprintf(arq, sizeof arq, "%s/../lembrancas.bin", dir); remove(arq); }
  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER)) return 2;
  SDL_Window *w = SDL_CreateWindow("ps", 0, 0, 32, 32, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
  SDL_GLContext gl = SDL_GL_CreateContext(w);
  if (!gl) return 2;
  tex_cache_dir(dir);
  tex_iniciar(192);
  orcMemTotal = ram;
  { PtvPerfil pf; ptv_padrao(PTV_TPK, ram, &pf); tex_definir_fios_rede(getenv("PS_FIOS") ? atoi(getenv("PS_FIOS")) : pf.fiosRede); }
  tex_definir_orcamento_auto_mb(0);
  if (getenv("PS_MB")) tex_definir_orcamento_mb(atoi(getenv("PS_MB")));
  heroLigado = getenv("PS_HERO_MS") && !getenv("PS_PREWARM");
  /* PS_LIVRE: one MemAvailable sample (MB), like main.c's 3 s report. */
  if (getenv("PS_LIVRE")) tex_memoria_livre(atol(getenv("PS_LIVRE")));
  { int mb, slots; tex_orcamento_info(&mb, NULL, NULL, &slots);
    printf("[ps] RAM=%ld budget=%d MB cap=%.0f MB slots=%d net-threads=%d step=%d ms hero-decode=%s ms\n",
           ram, mb, limiteBytes() / 1048576.0, slots, tex_fios_rede(), passo,
           getenv("PS_HERO_MS") ? getenv("PS_HERO_MS") : "off"); }
  t0 = agoraMs();
  if (getenv("PS_PREWARM")) {   /* fill the disk cache only, like days of use */
    for (foco = 0; foco < ROWS; foco++) dwell(0, 700);
    tex_cache_esperar_gravacoes();
    printf("[ps] prewarm downloads=%d\n", downloads);
    return 0;
  }
  dwell(0, 5000);
  rolar(1, 0, ROWS - 1, passo);
  dwell(2, 1500);
  rolar(3, ROWS - 1, 0, passo);
  dwell(4, 2500);
  rolar(5, 0, ROWS - 1, passo);
  rolar(6, ROWS - 1, 0, passo);
  dwell(7, 2500);
  if (getenv("PS_DETAIL")) {
    rolar(8, 0, 6, passo);
    dwell(8, 3000);
    { int lost = 0; for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) lost += perdeu[r][c];
      emDetalhe = 1;
      for (detSecao = 0; detSecao < 3; detSecao++) dwell(9, getenv("PS_DET_MS") ? atoi(getenv("PS_DET_MS")) : 3500);
      emDetalhe = 0;
      quadro(11);
      dwell(10, 1500);
      int depois = 0; for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) depois += perdeu[r][c];
      printf("[ps] detail round trip: home reloads on return=%d\n", depois - lost); }
  }

  /* cold load latency of the first screen */
  double lat[ROWS * COLS]; int nl = 0, nunca = 0;
  for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++)
    if (primeiroVisto[r][c] && primeiroVisto[r][c] < 100.0) {
      if (teveTex[r][c]) lat[nl++] = primeiraTex[r][c] - primeiroVisto[r][c]; else nunca++;
    }
  printf("[ps] first-screen posters=%d load p50=%.0f ms p90=%.0f ms max=%.0f ms never=%d\n",
         nl + nunca, pct(lat, nl, .5), pct(lat, nl, .9), pct(lat, nl, 1.0), nunca);
  /* Per row: when the LAST on-screen card of the row got its texture (the
   * "whole row grey" time), counted from the row's first visible frame. */
  for (int r = 0; r < ROWS; r++) {
    double pior = 0, ini = 0; int vistos = 0, faltam = 0;
    for (int c = 0; c < COLS; c++) {
      if (!primeiroVisto[r][c]) continue;
      if (!ini || primeiroVisto[r][c] < ini) ini = primeiroVisto[r][c];
    }
    for (int c = 0; c < COLS; c++) {
      if (!primeiroVisto[r][c] || primeiroVisto[r][c] > ini + 100.0) continue;  /* on screen at arrival */
      vistos++;
      if (!teveTex[r][c]) { faltam++; continue; }
      if (primeiraTex[r][c] - ini > pior) pior = primeiraTex[r][c] - ini;
    }
    if (vistos && (r < 4 || linhaLenta(r) || getenv("PS_ROWS_ALL")))
      printf("[ps] row %2d%s cards=%d row-complete=%.0f ms never=%d\n", r,
             linhaLenta(r) ? " (slow host)" : "", vistos, pior, faltam);
  }
  nl = 0; nunca = 0;
  for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++)
    if (primeiroVisto[r][c]) {
      if (teveTex[r][c]) lat[nl++] = primeiraTex[r][c] - primeiroVisto[r][c]; else nunca++;
    }
  printf("[ps] all-seen posters=%d load p50=%.0f ms p90=%.0f ms never-loaded=%d\n",
         nl + nunca, pct(lat, nl, .5), pct(lat, nl, .9), nunca);
  for (int k = 0; k < (getenv("PS_DETAIL") ? 12 : 8); k++)
    printf("[ps] phase %-10s visible card-frames=%6ld with texture=%5.1f%%\n", nomeFase[k],
           fases[k].visiveis, fases[k].visiveis ? 100.0 * fases[k].comTex / fases[k].visiveis : 0);
  { int lost = 0, refetch = 0, distinct = 0;
    for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) {
      lost += perdeu[r][c]; if (dlPorUrl[r][c]) distinct++;
      if (dlPorUrl[r][c] > 1) refetch += dlPorUrl[r][c] - 1;
    }
    printf("[ps] seen posters visible without texture: frames=%ld, of them as the loading card=%ld\n",
           vistoSemArte, vistoEsqueleto);
    printf("[ps] any card visible without texture: frames=%ld, of them as the loading card=%ld\n",
           semTex, semTexSemCopia);
    printf("[ps] reloads (had texture, later visible without)=%d wait p50=%.0f ms p90=%.0f ms\n",
           lost, pct(esperaRecarga, nRecarga, .5), pct(esperaRecarga, nRecarga, .9));
    printf("[ps] downloads=%d distinct=%d re-downloads=%d decodes=%d disk-direct=%d evictions=%ld hot-evictions=%ld uploads=%d cancelled-fetches=%d\n",
           downloads, distinct, refetch, decodes, tex_disco_direto, tex_despejos_total,
           tex_despejos_quentes_total, tex_upl_n, cancelados);
  }
  printf("[ps] main-thread cache ms/frame p50=%.2f p95=%.2f max=%.2f frames=%d\n",
         pct(frameMs, nFrame, .5), pct(frameMs, nFrame, .95), pct(frameMs, nFrame, 1.0), nFrame);
  if (getenv("PS_FASES"))
    for (int k = 0; k < 5 && piores[k].total > 0; k++)
      printf("[ps] worst frame #%d %.2f ms at %.1f s (%s): upload-pump=%.2f new-frame=%.2f residency+lookahead=%.2f draw-requests=%.2f\n",
             k + 1, piores[k].total, piores[k].t / 1000.0, nomeFase[piores[k].fase],
             piores[k].bomb, piores[k].novo, piores[k].ahead, piores[k].des);
  { int it, pe, q; long by, bq; tex_estatisticas(&it, &pe, &by, &q, &bq);
    int w = 0, h = 0;
    for (int i = 0; i < nMax; i++) if (itens[i].estado == PRONTO) { w = itens[i].w; h = itens[i].h; break; }
    printf("[ps] end: textures=%d pending=%d bytes=%.1f MB (budget %.0f MB) poster texture %dx%d\n",
           it, pe, by / 1048576.0, orcamento / 1048576.0, w, h); }
  tex_cache_esperar_gravacoes();
  /* PS_LEMBRA: shut down as the app does, which writes lembrancas.bin. */
  if (getenv("PS_LEMBRA")) tex_encerrar();
  return 0;
}
