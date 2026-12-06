// h264sps.h: SPS reading (profile, level, size, refs) for the Samsung log line
// (06/12/2026).
#include <stdio.h>
#include <string.h>
#include "h264sps.h"

static int falhas;
static void ok(int c, const char *m) { printf("%s %s\n", c ? "ok  " : "FAIL", m); if (!c) falhas++; }

typedef struct { uint8_t b[128]; int bit; } Esc;
static void pu(Esc *e, unsigned v, int k) {
  while (k--) { if ((v >> k) & 1) e->b[e->bit >> 3] |= (uint8_t)(0x80 >> (e->bit & 7)); e->bit++; }
}
static void pue(Esc *e, unsigned v) {
  unsigned x = v + 1; int z = 0;
  for (unsigned t = x; t > 1; t >>= 1) z++;
  pu(e, 0, z); pu(e, x, z + 1);
}

// SPS NAL (header 0x67 included) with the given values; returns its size.
static int sps(uint8_t *o, int perfil, int nivel, int mbw, int mbh, int refs, int cropBottom, int poc1) {
  Esc e; memset(&e, 0, sizeof e);
  pu(&e, 0x67, 8); pu(&e, (unsigned)perfil, 8); pu(&e, 0, 8); pu(&e, (unsigned)nivel, 8);
  pue(&e, 0);                                     // sps id
  if (perfil == 100) { pue(&e, 1); pue(&e, 0); pue(&e, 0); pu(&e, 0, 1); pu(&e, 0, 1); }
  pue(&e, 0);                                     // log2_max_frame_num_minus4
  if (poc1) { pue(&e, 1); pu(&e, 0, 1); pue(&e, 2); pue(&e, 3); pue(&e, 2); pue(&e, 1); pue(&e, 4); }
  else { pue(&e, 0); pue(&e, 2); }
  pue(&e, (unsigned)refs); pu(&e, 0, 1);
  pue(&e, (unsigned)(mbw - 1)); pue(&e, (unsigned)(mbh - 1));
  pu(&e, 1, 1); pu(&e, 1, 1);                     // frame_mbs_only, direct_8x8
  if (cropBottom) { pu(&e, 1, 1); pue(&e, 0); pue(&e, 0); pue(&e, 0); pue(&e, (unsigned)cropBottom); }
  else pu(&e, 0, 1);
  pu(&e, 0, 1);                                   // vui
  pu(&e, 1, 1);                                   // rbsp stop bit
  int n = (e.bit + 7) / 8;
  memcpy(o, e.b, (size_t)n);
  return n;
}

static int avcc(uint8_t *o, const uint8_t *s, int sn) {
  int n = 0;
  o[n++] = 1; o[n++] = s[1]; o[n++] = s[2]; o[n++] = s[3]; o[n++] = 0xFF; o[n++] = 0xE1;
  o[n++] = (uint8_t)(sn >> 8); o[n++] = (uint8_t)sn; memcpy(o + n, s, (size_t)sn); n += sn;
  o[n++] = 1; o[n++] = 0; o[n++] = 4; o[n++] = 0x68; o[n++] = 0xEE; o[n++] = 0x3C; o[n++] = 0x80;   // one PPS
  return n;
}

int main(void) {
  uint8_t s[64], a[128];
  H264Sps r;
  int n, an;

  // The refused TV file: High@5.0, 1920x800, many refs.
  n = sps(s, 100, 50, 120, 50, 16, 0, 0);
  ok(h264_sps_ler(s, n, &r) && r.perfil == 100 && r.nivel == 50, "CAM file: High@5.0 read");
  ok(r.largura == 1920 && r.altura == 800 && r.refs == 16, "CAM file: 1920x800, 16 refs");

  // 1080p with the usual crop (1088 coded, 8 lines cropped), level 4.1: plays as is.
  n = sps(s, 100, 41, 120, 68, 4, 4, 0);
  ok(h264_sps_ler(s, n, &r) && r.largura == 1920 && r.altura == 1080 && r.refs == 4, "1080p crop: 1920x1080, 4 refs");

  // 4K H.264 needs 5.1: never relabelled.
  n = sps(s, 100, 51, 240, 135, 4, 0, 0);
  ok(h264_sps_ler(s, n, &r) && r.largura == 3840 && r.altura == 2160 && r.nivel == 51, "4K level 5.1: read");

  // Main profile (no chroma fields), poc type 1.
  n = sps(s, 77, 51, 80, 45, 5, 0, 1);
  ok(h264_sps_ler(s, n, &r) && r.perfil == 77 && r.largura == 1280 && r.altura == 720 && r.refs == 5,
     "Main 720p, poc type 1: read");

  // avcC: its first SPS.
  n = sps(s, 100, 50, 120, 50, 16, 0, 0);
  an = avcc(a, s, n);
  { const uint8_t *p; int pn;
    ok(h264_avcc_sps(a, an, &p, &pn) && pn == n && !memcmp(p, s, (size_t)n), "avcC: its SPS");
    ok(h264_avcc_sps(a, an - 20, &p, &pn) == 0, "avcC cut inside the SPS: refused"); }

  // Garbage never crashes and never claims a size.
  { uint8_t g[8] = {0x67, 100, 0, 50, 0xFF, 0xFF, 0xFF, 0xFF};
    ok(h264_sps_ler(g, 8, &r) && r.nivel == 50 && r.largura == 0, "garbage SPS: level only, no size");
    ok(!h264_sps_ler(g, 3, &r) && !h264_avcc_sps(g, 8, &(const uint8_t *){0}, &(int){0}), "too short / not avcC: refused"); }

  printf(falhas ? "h264sps: %d FAIL(S)\n" : "h264sps: ok\n", falhas);
  return falhas != 0;
}
