/* HOME ARTWORK RETENTION (Samsung .tpk cache policy, deterministic).
 *
 * Two defects made posters the person had already seen come back grey:
 *
 * 1. Row residency (focus +-N rows protected from eviction) and the row
 *    lookahead were gated on `!pressaoAtiva()`. On the S90C the middle memory
 *    band (75%) is the steady state, so both were off for the whole session.
 * 2. Residency only lasted one frame past the last home draw. A details page
 *    covers home (app.c skips home_desenhar), so every home poster became a
 *    plain LRU victim of the backdrop/episodes/cast the page requested.
 *
 * This drives the real despejar()/residency code on hand-built slots (no GL,
 * no threads) and checks the eviction ORDER and the pressure bands. The timing
 * side is covered by tests/poster_scroll.sh (PS_DETAIL=1, PS_LIVRE=260). */
#include <stdio.h>
#include <stdlib.h>
#include "../src/tex_cache.c"

static int falhas;
#define CONFERE(c, ...) do { if (!(c)) { falhas++; printf("FALHA %s:%d: ", __FILE__, __LINE__); \
  printf(__VA_ARGS__); printf("\n"); } } while (0)

static void url(char *d, const char *tipo, int r, int c) {
  snprintf(d, 160, "https://image.tmdb.org/t/p/w342/%s_r%d_c%d.jpg", tipo, r, c);
}
static int slotDe(const char *u) { return acharIndice(u, hashCaminho(u)); }
static int novoSlot(const char *u, int quenteAgora) {
  for (int i = 0; i < nMax; i++) if (itens[i].estado == VAZIO) {
    memset(&itens[i], 0, sizeof itens[i]);
    snprintf(itens[i].caminho, sizeof itens[i].caminho, "%s", u);
    itens[i].hash = hashCaminho(u);
    itens[i].estado = PRONTO; itens[i].w = 288; itens[i].h = 432; itens[i].card = 1;
    itens[i].limite = 288; itens[i].tetoUsado = 288; itens[i].lum = -1; itens[i].corR = -1;
    itens[i].uso = ++relogio;
    if (quenteAgora) itens[i].ultimoQuadro = quadroAtual;
    bytesUsados += bytesTextura(&itens[i]);
    return i;
  }
  return -1;
}
/* home.c homeResidencia for rows 0..9, COLS cards each, focus row `foco`. */
#define COLS 4
static void homeQuadro(int foco, int desenha) {
  quadroAtual++;
  if (!desenha) return;
  tex_residencia_inicio(foco);
  for (int r = 0; r < 10; r++) for (int c = 0; c < COLS; c++) {
    char u[160]; url(u, "p", r, c); tex_residencia_marcar(u, r);
    int i = slotDe(u);
    /* the visible band (focus row and the one below) is drawn = hot */
    if (i >= 0 && (r == foco || r == foco + 1)) itens[i].ultimoQuadro = quadroAtual;
  }
}
static int linhaDe(int idx) {
  int r = -1, c = -1;
  const char *p = strstr(itens[idx].caminho, "p_r");
  if (p) sscanf(p, "p_r%d_c%d", &r, &c);
  return r;
}

int main(void) {
  orcMemTotal = 1774;   /* S90C MemTotal */
  nMax = 64;
  orcamento = 96L * 1024 * 1024;
  mtx = SDL_CreateMutex();
  memset(itens, 0, sizeof itens);
  int fil = cachePerfil().fileiras;
  CONFERE(fil == 2, "S90C keeps focus +-2 rows resident (got %d)", fil);

  /* Ten home rows plus a few cold leftovers from another screen. */
  for (int r = 0; r < 10; r++) for (int c = 0; c < COLS; c++) {
    char u[160]; url(u, "p", r, c); novoSlot(u, 0);
  }
  for (int k = 0; k < 6; k++) { char u[160]; url(u, "busca", 0, k); novoSlot(u, 0); }

  /* --- middle band: residency must stay on ----------------------------- */
  tex_memoria_livre(260);   /* < 270 on 1774 MB: middle band, 75% on .tpk */
  CONFERE(pressaoAtiva() && !pressaoSevera(), "260 MB is the middle band");
  CONFERE(limiteBytes() == orcamento / 100 * 75, "middle band caps at 75%%");
  homeQuadro(5, 1); homeQuadro(5, 1);
  { char u[160]; url(u, "p", 4, 0);
    CONFERE(residente(&itens[slotDe(u)]), "row 4 (focus 5) is resident in the middle band");
    url(u, "p", 8, 0);
    CONFERE(!residente(&itens[slotDe(u)]), "row 8 (3 rows away) is not resident"); }

  /* With home on screen, eviction takes cold rows far from focus, never the
   * resident band, never what is drawn. */
  { int linhas[MAX_ITENS_ABS];
    for (int i = 0; i < nMax; i++) linhas[i] = itens[i].estado == PRONTO ? linhaDe(i) : -1;
    int i = despejar(0);
    CONFERE(i >= 0, "a cold victim exists while home is drawn");
    int r = i >= 0 ? linhas[i] : -1;
    CONFERE(r < 0 || r < 3 || r > 7, "victim outside focus +-2 rows (row %d)", r); }

  /* --- details page covers home ---------------------------------------- */
  homeQuadro(5, 0); homeQuadro(5, 0); homeQuadro(5, 0);
  { char u[160]; url(u, "p", 4, 1);
    int i = slotDe(u);
    CONFERE(!residente(&itens[i]), "hard residency ends when home stops drawing");
    CONFERE(retido(&itens[i]), "row 4 is RETAINED while details covers home");
    url(u, "p", 9, 1);
    CONFERE(!retido(&itens[slotDe(u)]), "row 9 is beyond the retained neighbourhood"); }

  /* The details page requests artwork: retained rows go only after every
   * other cold texture, farthest row first. */
  { int retidosAntes = 0, frios = 0;
    for (int i = 0; i < nMax; i++) if (itens[i].estado == PRONTO) {
      if (retido(&itens[i])) retidosAntes++; else frios++;
    }
    CONFERE(retidosAntes == 5 * COLS, "rows 3..7 retained (%d)", retidosAntes);
    int ordemOk = 1, ultimaDist = 1000, viuRetido = 0, n = 0;
    for (;;) {
      /* each round the details page draws one new hot image */
      char u[160]; url(u, "det", 0, n++);
      int linhas[MAX_ITENS_ABS];   /* despejar() clears the victim slot */
      for (int i = 0; i < nMax; i++) linhas[i] = itens[i].estado == PRONTO ? linhaDe(i) : -1;
      int vit = despejar(0);
      if (vit < 0) break;
      int r = linhas[vit];
      int eraRetido = r >= 3 && r <= 7;
      if (!eraRetido && viuRetido) ordemOk = 0;   /* a plain cold item after a retained one */
      if (eraRetido) {
        int d = abs(r - 5);
        if (d > ultimaDist) ordemOk = 0;
        ultimaDist = d; viuRetido = 1;
      }
      int s = novoSlot(u, 1);
      CONFERE(s >= 0, "freed slot reused");
      quadroAtual++;
      for (int i = 0; i < nMax; i++)   /* details art stays drawn = hot */
        if (strstr(itens[i].caminho, "/det_")) itens[i].ultimoQuadro = quadroAtual;
    }
    CONFERE(ordemOk, "cold items first, then retained rows farthest-first");
    if (!viuRetido) for (int i = 0; i < nMax; i++) if (itens[i].estado == PRONTO && !strstr(itens[i].caminho, "/det_"))
      printf("  left: %s res=%d ret=%d hot=%d fq=%lu rq=%lu q=%lu d=%d\n", itens[i].caminho, residente(&itens[i]), retido(&itens[i]),
             quente(&itens[i]), itens[i].fileiraQuadro, residenciaQuadro, quadroAtual, itens[i].fileiraDistancia);
    CONFERE(viuRetido, "retained rows still yield memory when the details page needs it");
    for (int i = 0; i < nMax; i++)
      CONFERE(!(itens[i].estado == PRONTO && !strstr(itens[i].caminho, "/det_")),
              "only hot details art left at the end (%s)", itens[i].caminho);
    (void)frios; }

  /* --- hard band: no protection at all --------------------------------- */
  memset(itens, 0, sizeof itens);
  for (int r = 0; r < 10; r++) for (int c = 0; c < COLS; c++) {
    char u[160]; url(u, "p", r, c); novoSlot(u, 0);
  }
  homeQuadro(5, 1); homeQuadro(5, 1);
  tex_memoria_livre(100);   /* < 135: hard band */
  CONFERE(pressaoSevera(), "100 MB is the hard band");
  { char u[160]; url(u, "p", 4, 0);
    CONFERE(!residente(&itens[slotDe(u)]), "hard band drops row residency"); }
  homeQuadro(5, 0); homeQuadro(5, 0); homeQuadro(5, 0);
  { char u[160]; url(u, "p", 4, 0);
    CONFERE(!retido(&itens[slotDe(u)]), "hard band drops retention"); }

  /* --- playback floor: no protection ----------------------------------- */
  tex_memoria_livre(400); tex_memoria_livre(400);
  pressaoLivrePct = 100;
  homeQuadro(5, 1); homeQuadro(5, 1);
  pressaoPlay = 50;
  { char u[160]; url(u, "p", 4, 0);
    CONFERE(!residente(&itens[slotDe(u)]), "playback floor drops residency"); }
  pressaoPlay = 100;

  if (falhas) { printf("tex_retencao: %d falha(s)\n", falhas); return 1; }
  printf("tex_retencao: ok\n");
  return 0;
}
