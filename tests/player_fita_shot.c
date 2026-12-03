// THE SCRUB FILMSTRIP in the real player (GL; not in the suite). Fixed
// Seekr state, app art standing in for the thumbnails (one per 10 s slot),
// no network. Saves PNGs and asserts what the strip does:
//   rest, mid-slide, settled, pictures not cut yet, the start of the title,
//   no thumbnails (fallback: no strip), and the strip gone after the seek.
//
//   bash tests/player_fita_shot.sh <dir>
#include "../src/player.c"
#define main iniciarFixtureGlass
#include "player_glass_shot.c"
#undef main

#define NQ 9
static GLuint arte[NQ];
static int ladosProntos = 1;
static GLuint carregar(const char *caminho) {
  SDL_Surface *sf = IMG_Load(caminho), *t;
  GLuint tex = 0;
  if (!sf) return 0;
  t = SDL_ConvertSurfaceFormat(sf, SDL_PIXELFORMAT_ABGR8888, 0);
  SDL_FreeSurface(sf);
  glGenTextures(1, &tex); glBindTexture(GL_TEXTURE_2D, tex);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glPixelStorei(GL_UNPACK_ROW_LENGTH, t->pitch / 4);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, t->w, t->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, t->pixels);
  glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
  SDL_FreeSurface(t);
  return tex;
}
// Seekr's rule: one picture per 10 s slot, taken at the slot's start.
static double ultimoCentro = -1.0;
static GLuint quadroEm(double pos, double *cue) {
  double c = floor(pos / 10.0) * 10.0;
  if (cue) *cue = c;
  if (!ladosProntos && fabs(pos - rolo.alvo) > 0.5) return 0;   // only the centre has been cut
  return arte[(int)(c / 10.0) % NQ];
}
static void desenhaVideo(void) { arteCheia("x", 0.0f); }
static void buscar(float alvo, float inicio) {
  player_shot_estado(relogio, alvo, 9420.0f, 0, 0, 1, 1);
  player_shot_buscando(1); scrubInicio = inicio;
}

int main(int argc, char **argv) {
  int i;
  assert(argc == 2);
  char *init[] = { argv[0], argv[1], "fita-init" };
  assert(iniciarFixtureGlass(3, init) == 0);
  for (i = 0; i < NQ; i++) {
    char c[300]; snprintf(c, sizeof c, "deploy/app/art/%d.jpg", 23 + i);
    arte[i] = carregar(c); assert(arte[i]);
  }
  seekr_definir_chave("captura");
  ajustes_shot_valor("seekrChave", 1);
  ajustes_shot_valor("seekrLocal", 0);
  ajustes_shot_valor("seekrFitaLocal", 0);
  assert(ajustes_seekr_fita() && ajustes_seekr_habilitado());
  seekr_shot(SEEKR_PRONTO, NULL, NULL, 0);
  seekr_shot_lado(quadroEm);
  abrir(&filme); simular(3840, 2160, "", 0, 0);
  fundo = desenhaVideo;

  // 1. At rest on 1:12:40: the centre is the selection, the landing is its picture.
  buscar(4360.0f, 3980.0f);
  quadros(60);
  assert(rolo.on && rolo.v == 4360.0f && seekfita_e_alvo(&rolo, 0));
  assert(fabs(seekrAlvo - 4360.0) < 0.01);
  salvar("fita-1-rest");

  // 2. Three presses' worth at once: the reel slides (capped speed), then settles.
  posSeg = 4390.0f;
  quadros(5);
  assert(rolo.v > 4360.0f && rolo.v < 4390.0f);
  ultimoCentro = rolo.v;
  salvar("fita-2-slide");
  quadros(60);
  assert(rolo.v == 4390.0f && fabs(seekrAlvo - 4390.0) < 0.01);
  salvar("fita-3-settled");

  // 3. Side pictures not cut yet: plain tiles, the centre still shows.
  ladosProntos = 0;
  buscar(4360.0f, 3980.0f); quadros(30);
  salvar("fita-4-loading");
  ladosProntos = 1;

  // 4. Near the start: no cards before 0:00.
  seekfita_zerar(&rolo);
  buscar(15.0f, 60.0f); quadros(30);
  assert(!seekfita_visivel(&rolo, -2));
  salvar("fita-5-start");

  // 5. No thumbnails for this title: no strip, today's seek stays.
  seekr_shot(SEEKR_SEM_PREVIA, NULL, NULL, 0);
  buscar(4360.0f, 3980.0f); quadros(30);
  assert(seekrAlvo < 0.0);
  salvar("fita-6-none");
  seekr_shot(SEEKR_PRONTO, NULL, NULL, 0);

  // 6. Seek over: the strip goes with the controls.
  buscar(4360.0f, 3980.0f); quadros(10);
  player_shot_buscando(0); posVisSolto = 0;
  quadros(2);
  assert(!rolo.on);
  puts("player filmstrip GL: PASS rest, slide, settle, loading, start, none, gone");
  return 0;
}
