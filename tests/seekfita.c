// The scrub filmstrip's motion and geometry (src/seekfita.h).
#include "../src/seekfita.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static void correr(SeekFita *r, float alvo, float s) {
  int i; for (i = 0; i < (int)(s * 60.0f); i++) seekfita_passo(r, alvo, 1.0f / 60.0f, 0.0f, 9420.0f);
}

int main(void) {
  SeekFita r = { 0 };
  int i;
  // First frame: the view starts on the selection, the centre card is it.
  seekfita_passo(&r, 4360.0f, 1.0f / 60.0f, 0.0f, 9420.0f);
  assert(r.on && r.v == 4360.0f);
  assert(seekfita_e_alvo(&r, 0) && seekfita_tempo(&r, 0) == 4360.0f && seekfita_lugar(&r, 0) == 0.0f);
  assert(seekfita_tempo(&r, 1) == 4370.0f && seekfita_tempo(&r, -3) == 4330.0f);

  // One press of 10 s: the reel slides one card and settles on it.
  { float antes = r.v; seekfita_passo(&r, 4370.0f, 1.0f / 60.0f, 0.0f, 9420.0f);
    assert(r.v > antes && r.v < 4370.0f);                // moving, not jumped
    // The selected card is still one place to the right, sliding in.
    for (i = -3; i <= 3; i++) if (seekfita_e_alvo(&r, i))
      assert(seekfita_tempo(&r, i) == 4370.0f && seekfita_lugar(&r, i) > 0.5f && seekfita_lugar(&r, i) <= 1.0f); }
  correr(&r, 4370.0f, 1.0f);
  assert(r.v == 4370.0f && r.vV == 0.0f && seekfita_e_alvo(&r, 0));

  // Never faster than SEEKFITA_MAX_CPS cards a second.
  { float maxv = 0.0f, ant = r.v;
    for (i = 0; i < 60; i++) {
      seekfita_passo(&r, 4400.0f, 1.0f / 60.0f, 0.0f, 9420.0f);
      if (fabsf(r.v - ant) * 60.0f > maxv) maxv = fabsf(r.v - ant) * 60.0f;
      ant = r.v;
    }
    assert(maxv <= SEEKFITA_MAX_CPS * SEEKFITA_GRADE_S + 0.5f); }

  // A held key minutes ahead: the view never trails more than SEEKFITA_LAG cards.
  seekfita_passo(&r, 6000.0f, 1.0f / 60.0f, 0.0f, 9420.0f);
  assert(6000.0f - r.v <= SEEKFITA_LAG * SEEKFITA_GRADE_S + 0.01f);
  correr(&r, 6000.0f, 2.0f);
  assert(r.v == 6000.0f);

  // Backwards too.
  seekfita_passo(&r, 100.0f, 1.0f / 60.0f, 0.0f, 9420.0f);
  assert(r.v - 100.0f <= SEEKFITA_LAG * SEEKFITA_GRADE_S + 0.01f);

  // Near the start: cards before 0:00 are not drawn; near the end, none past it.
  seekfita_zerar(&r); seekfita_passo(&r, 15.0f, 0.016f, 0.0f, 9420.0f);
  assert(seekfita_visivel(&r, -1) && !seekfita_visivel(&r, -2) && !seekfita_visivel(&r, -3));
  seekfita_zerar(&r); seekfita_passo(&r, 9405.0f, 0.016f, 0.0f, 9420.0f);
  assert(seekfita_visivel(&r, 1) && !seekfita_visivel(&r, 2));

  // Mid-slide, the card that is landing (centre) stays on the selection index.
  seekfita_zerar(&r); seekfita_passo(&r, 1000.0f, 0.016f, 0.0f, 9420.0f);
  seekfita_passo(&r, 1030.0f, 0.016f, 0.0f, 9420.0f);   // three cards in one press
  { int achou = 0; for (i = -3; i <= 3; i++) if (seekfita_e_alvo(&r, i)) { achou = 1; assert(seekfita_tempo(&r, i) == 1030.0f); }
    assert(achou); }

  // Geometry: continuous, symmetric, no overlap between neighbours.
  assert(seekfita_largura(0.0f) == SEEKFITA_CW && seekfita_largura(1.0f) == SEEKFITA_SW && seekfita_largura(2.5f) == SEEKFITA_SW);
  assert(seekfita_x(960.0f, 0.0f) == 960.0f);
  assert(fabsf(seekfita_x(960.0f, 1.0f) - 960.0f - (SEEKFITA_CW * 0.5f + SEEKFITA_VAO + SEEKFITA_SW * 0.5f)) < 0.01f);
  assert(fabsf(seekfita_x(960.0f, -2.0f) + seekfita_x(960.0f, 2.0f) - 1920.0f) < 0.01f);
  for (i = 0; i <= 40; i++) {
    float d = -3.0f + i * 0.1f, e = d + 1.0f;
    float re = seekfita_x(960.0f, d) + seekfita_largura(fabsf(d)) * 0.5f;
    float le = seekfita_x(960.0f, e) - seekfita_largura(fabsf(e)) * 0.5f;
    assert(le - re >= SEEKFITA_VAO - 0.5f);
  }
  puts("seekfita: PASS");
  return 0;
}
