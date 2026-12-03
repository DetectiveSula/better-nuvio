// THE SCRUB FILMSTRIP (option A, owner 03/12/2026): a centred reel of
// thumbnails, one card per 10 s, that slides under a fixed centre while the
// person seeks. The selected card stays in the middle of the screen, larger
// and with a white border; the time and the time left sit under it.
//
// The motion follows the reel in Nuvio Legacy 2.0.9 (Namer03/NuvioLN-prebuilds,
// src/seekrolo.h, GPL-3.0), whose rules came from TV logs:
//  - card times are `alvo + k * grade`, so at rest the centre card IS the
//    selection;
//  - the view `v` chases the selection on a critically damped spring, never
//    faster than SEEKFITA_MAX_CPS cards a second (it never blurs);
//  - when a held key runs far ahead, the view jumps to SEEKFITA_LAG cards
//    behind it: the cards then pass as an even sample, never far behind.
// Pure: no SDL, no GL, no globals (tests/seekfita.c).
#ifndef NV_SEEKFITA_H
#define NV_SEEKFITA_H
#include <math.h>

#define SEEKFITA_N        7        // cards around the view, -3..+3
#define SEEKFITA_GRADE_S  10.0f    // one card per thumbnail slot
#define SEEKFITA_MOLA     18.0f    // rad/s, as the bar's glide
#define SEEKFITA_MAX_CPS  12.0f    // top speed, cards per second
#define SEEKFITA_LAG      3.0f     // cards the view may trail the selection

// Geometry, in the player's layout units (mockup A, design/filmstrip).
#define SEEKFITA_CW   448.0f       // the selected card
#define SEEKFITA_CH   252.0f
#define SEEKFITA_SW   304.0f       // every other card
#define SEEKFITA_VAO  22.0f
#define SEEKFITA_LADO_ALFA 0.5f    // side cards: dimmed
#define SEEKFITA_BORDA 4.0f        // white border of the selected card
#define SEEKFITA_SOBRE_BARRA 74.0f // from the card's bottom edge to the bar: the time label sits in between

typedef struct {
  int on;
  float alvo;                      // the selection (s)
  float v, vV;                     // the view (s, the reel's centre) and its speed (s/s)
  float lo, hi;                    // the title's range
} SeekFita;

static inline void seekfita_zerar(SeekFita *r) { r->on = 0; r->vV = 0.0f; }

// One frame: `alvo` = the selection now, `dt` in s, [lo, hi] the title.
static inline void seekfita_passo(SeekFita *r, float alvo, float dt, float lo, float hi) {
  const float G = SEEKFITA_GRADE_S, lag = SEEKFITA_LAG * G, vmax = SEEKFITA_MAX_CPS * G;
  float resto = dt > 0.1f ? 0.1f : dt < 0.0f ? 0.0f : dt;
  r->lo = lo; r->hi = hi;
  if (!r->on) { r->on = 1; r->v = r->alvo = alvo; r->vV = 0.0f; return; }
  r->alvo = alvo;
  if (r->v < alvo - lag) r->v = alvo - lag;
  if (r->v > alvo + lag) r->v = alvo + lag;
  while (resto > 0.0f) {           // small steps: stable at any frame rate
    float h = resto > 0.008f ? 0.008f : resto, w = SEEKFITA_MOLA;
    r->vV += (-w * w * (r->v - alvo) - 2.0f * w * r->vV) * h;
    if (r->vV > vmax) r->vV = vmax;
    if (r->vV < -vmax) r->vV = -vmax;
    r->v += r->vV * h;
    resto -= h;
  }
  if (fabsf(r->v - alvo) < 0.01f && fabsf(r->vV) < 0.1f) { r->v = alvo; r->vV = 0.0f; }
}

// The card index (counted from the selection) nearest the view.
static inline int seekfita_meio(const SeekFita *r) {
  return (int)floorf((r->v - r->alvo) / SEEKFITA_GRADE_S + 0.5f);
}
// Card i (-3..3 around the view): its time, and its place in cards from the
// centre (0 = centred, fractional while sliding).
static inline float seekfita_tempo(const SeekFita *r, int i) {
  return r->alvo + SEEKFITA_GRADE_S * (float)(i + seekfita_meio(r));
}
static inline float seekfita_lugar(const SeekFita *r, int i) {
  return (seekfita_tempo(r, i) - r->v) / SEEKFITA_GRADE_S;
}
static inline int seekfita_e_alvo(const SeekFita *r, int i) { return i + seekfita_meio(r) == 0; }
// 1 when card i is inside the title (drawn); 0 before the start or past the end.
static inline int seekfita_visivel(const SeekFita *r, int i) {
  float t = seekfita_tempo(r, i);
  return t >= r->lo - 0.05f && t <= r->hi + 0.05f;
}

// Width of a card `ad` cards from the centre: the selected size blends into
// the side size over the first card.
static inline float seekfita_largura(float ad) {
  if (ad >= 1.0f) return SEEKFITA_SW;
  return SEEKFITA_CW + (SEEKFITA_SW - SEEKFITA_CW) * ad;
}
// Centre x of a card `d` cards from the centre `cx` (continuous through the
// slide, so neighbours never overlap).
static inline float seekfita_x(float cx, float d) {
  float ad = fabsf(d), sg = d < 0.0f ? -1.0f : 1.0f;
  float p1 = SEEKFITA_CW * 0.5f + SEEKFITA_VAO + SEEKFITA_SW * 0.5f;
  if (ad <= 1.0f) return cx + sg * ad * p1;
  return cx + sg * (p1 + (ad - 1.0f) * (SEEKFITA_SW + SEEKFITA_VAO));
}
#endif
