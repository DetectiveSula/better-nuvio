// H.264 SEQUENCE PARAMETER SET: just enough to read profile, level, picture
// size and reference frames for the log (dono, 06/12/2026).
//
// Why: the Samsung .tpk's Tizen.Multimedia.Player refused a 1920x800 H.264
// "High@5.0" CAM file with 16 reference frames (0xfe6c0031: direct, through the
// local server, as the converter's MPEG-TS and with the level relabelled 4.1),
// while AVPlay (official NuvioTVSmart) plays it on the same TV. The log line
// "perfil=High@5.0 1920x800 refs=16" is what pinned that down.
//
// Header only (static functions), no FFmpeg: mkv.c and the Mac tests include
// it without new link lines.
#ifndef NV_H264SPS_H
#define NV_H264SPS_H

#include <stdint.h>
#include <string.h>

typedef struct {
  int perfil, nivel;        // profile_idc, level_idc (50 = 5.0)
  int largura, altura;      // pixels after cropping; 0 = not read
  int refs;                 // max_num_ref_frames; -1 = not read
} H264Sps;

typedef struct { const uint8_t *p; int n, bit; } H264Bits;

static inline int h264b_u(H264Bits *b, int k) {
  int v = 0;
  while (k--) {
    if (b->bit >= b->n * 8) return -1;
    v = (v << 1) | ((b->p[b->bit >> 3] >> (7 - (b->bit & 7))) & 1);
    b->bit++;
  }
  return v;
}
static inline long h264b_ue(H264Bits *b) {
  int z = 0, x;
  long v;
  while ((x = h264b_u(b, 1)) == 0) if (++z > 31) return -1;
  if (x < 0) return -1;
  v = (1L << z) - 1;
  if (z) { long r = 0; for (int i = 0; i < z; i++) { int y = h264b_u(b, 1); if (y < 0) return -1; r = (r << 1) | y; } v += r; }
  return v;
}
static inline long h264b_se(H264Bits *b) {
  long k = h264b_ue(b);
  if (k < 0) return -0x7fffffff;
  return (k & 1) ? (k + 1) / 2 : -(k / 2);
}
static inline int h264b_listas(H264Bits *b, int n, int tam) {
  for (int i = 0; i < n; i++) {
    int f = h264b_u(b, 1);
    if (f < 0) return -1;
    if (f) {
      long ult = 8, prox = 8;
      for (int j = 0; j < tam; j++) {
        if (prox) { long d = h264b_se(b); if (d == -0x7fffffff) return -1; prox = (ult + d + 256) % 256; }
        ult = prox ? prox : ult;
      }
    }
  }
  return 0;
}

// sps: the NAL, from its header byte (0x67). 1 = profile and level read; size
// and refs when the rest parsed (else 0 / -1).
static inline int h264_sps_ler(const uint8_t *sps, int n, H264Sps *o) {
  uint8_t rbsp[256];
  int m = 0, z = 0;
  H264Bits b;
  long v, cf = 1, mbw, mbh, fmo, crop[4] = {0, 0, 0, 0};
  memset(o, 0, sizeof *o); o->refs = -1;
  if (!sps || n < 4 || (sps[0] & 0x1F) != 7) return 0;
  o->perfil = sps[1]; o->nivel = sps[3];
  for (int i = 1; i < n && m < (int)sizeof rbsp; i++) {   // drop emulation prevention
    if (z >= 2 && sps[i] == 3) { z = 0; continue; }
    z = sps[i] == 0 ? z + 1 : 0;
    rbsp[m++] = sps[i];
  }
  b.p = rbsp; b.n = m; b.bit = 24;
  if (h264b_ue(&b) < 0) return 1;                         // seq_parameter_set_id
  if (o->perfil == 100 || o->perfil == 110 || o->perfil == 122 || o->perfil == 244 || o->perfil == 44 ||
      o->perfil == 83 || o->perfil == 86 || o->perfil == 118 || o->perfil == 128 || o->perfil == 138 ||
      o->perfil == 139 || o->perfil == 134 || o->perfil == 135) {
    if ((cf = h264b_ue(&b)) < 0) return 1;
    if (cf == 3 && h264b_u(&b, 1) < 0) return 1;
    if (h264b_ue(&b) < 0 || h264b_ue(&b) < 0 || h264b_u(&b, 1) < 0) return 1;
    v = h264b_u(&b, 1);
    if (v < 0) return 1;
    if (v && (h264b_listas(&b, 6, 16) < 0 || h264b_listas(&b, cf == 3 ? 6 : 2, 64) < 0)) return 1;
  }
  if (h264b_ue(&b) < 0) return 1;                         // log2_max_frame_num_minus4
  if ((v = h264b_ue(&b)) < 0) return 1;                   // pic_order_cnt_type
  if (v == 0) { if (h264b_ue(&b) < 0) return 1; }
  else if (v == 1) {
    long c;
    if (h264b_u(&b, 1) < 0 || h264b_se(&b) == -0x7fffffff || h264b_se(&b) == -0x7fffffff) return 1;
    if ((c = h264b_ue(&b)) < 0 || c > 255) return 1;
    while (c--) if (h264b_se(&b) == -0x7fffffff) return 1;
  }
  if ((v = h264b_ue(&b)) < 0) return 1;
  o->refs = (int)v;
  if (h264b_u(&b, 1) < 0) return 1;
  if ((mbw = h264b_ue(&b)) < 0 || (mbh = h264b_ue(&b)) < 0 || (fmo = h264b_u(&b, 1)) < 0) return 1;
  if (!fmo && h264b_u(&b, 1) < 0) return 1;
  if (h264b_u(&b, 1) < 0) return 1;                       // direct_8x8_inference
  if ((v = h264b_u(&b, 1)) < 0) return 1;
  if (v) for (int i = 0; i < 4; i++) if ((crop[i] = h264b_ue(&b)) < 0) return 1;
  {
    long cx = cf == 0 || cf == 3 ? 1 : 2, cy = (cf == 1 ? 2 : 1) * (2 - fmo);
    if (cf == 0) cy = 2 - fmo;
    o->largura = (int)((mbw + 1) * 16 - (crop[0] + crop[1]) * cx);
    o->altura = (int)((2 - fmo) * (mbh + 1) * 16 - (crop[2] + crop[3]) * cy);
  }
  return 1;
}

// avcC (the MKV CodecPrivate / FFmpeg extradata): its first SPS.
static inline int h264_avcc_sps(const uint8_t *a, int n, const uint8_t **sps, int *spsN) {
  int l;
  if (!a || n < 8 || a[0] != 1 || !(a[5] & 0x1F)) return 0;
  l = (a[6] << 8) | a[7];
  if (l < 4 || 8 + l > n) return 0;
  *sps = a + 8; *spsN = l;
  return 1;
}

#endif
