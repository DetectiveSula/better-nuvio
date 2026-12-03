// The on-device thumbnail engine (src/miniatura_motor.c, ported from Nuvio
// Legacy 2.0.9) against real H.264 and HEVC files in MOV and Matroska, through
// its range-read callback, as the TV and Android drive it.
// Fixtures: tests/miniatura_fixture.swift (each second its own colour and a
// white bar whose x is the second). Run by tests/miniatura_motor.sh.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <libavformat/avformat.h>
#include "../src/miniatura_motor.h"

static int falhas;
#define CHECA(c, ...) do { if (!(c)) { falhas++; printf("FALHA %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

typedef struct { FILE *f; int pedidos; } Fonte;
static long ler(void *u, int64_t ini, int64_t fim, unsigned char *dst) {
  Fonte *s = u; s->pedidos++;
  if (fseeko(s->f, ini, SEEK_SET)) return -1;
  return (long)fread(dst, 1, (size_t)(fim - ini + 1), s->f);
}

// The test FFmpeg has no file protocol: plain stdio callbacks both ways.
static int lerIo(void *u, uint8_t *b, int n) { size_t r = fread(b, 1, n, u); return r ? (int)r : AVERROR_EOF; }
static int escIo(void *u, const uint8_t *b, int n) { return fwrite(b, 1, n, u) == (size_t)n ? n : -1; }
static int64_t posIo(void *u, int64_t o, int w) {
  FILE *f = u;
  if (w == AVSEEK_SIZE) { off_t a = ftello(f); fseeko(f, 0, SEEK_END); off_t t = ftello(f); fseeko(f, a, SEEK_SET); return t; }
  return fseeko(f, o, w & ~AVSEEK_FORCE) ? -1 : ftello(f);
}

// Remux to Matroska with libavformat (no ffmpeg CLI on the Mac).
static int remux(const char *de, const char *para) {
  AVFormatContext *i = avformat_alloc_context(), *o = NULL;
  FILE *fi = fopen(de, "rb"), *fo = fopen(para, "wb");
  if (!fi || !fo) return -1;
  i->pb = avio_alloc_context(av_malloc(65536), 65536, 0, fi, lerIo, NULL, posIo);
  if (avformat_open_input(&i, NULL, NULL, NULL) < 0 || avformat_find_stream_info(i, NULL) < 0) return -1;
  avformat_alloc_output_context2(&o, NULL, "matroska", para);
  if (!o) return -1;
  for (unsigned k = 0; k < i->nb_streams; k++) {
    AVStream *s = avformat_new_stream(o, NULL);
    avcodec_parameters_copy(s->codecpar, i->streams[k]->codecpar);
    s->codecpar->codec_tag = 0; s->time_base = i->streams[k]->time_base;
  }
  o->pb = avio_alloc_context(av_malloc(65536), 65536, 1, fo, NULL, escIo, posIo);
  if (avformat_write_header(o, NULL) < 0) return -1;
  AVPacket *p = av_packet_alloc();
  while (av_read_frame(i, p) >= 0) {
    av_packet_rescale_ts(p, i->streams[p->stream_index]->time_base, o->streams[p->stream_index]->time_base);
    av_interleaved_write_frame(o, p);
  }
  av_write_trailer(o); avio_flush(o->pb); avio_context_free(&o->pb);
  AVIOContext *pi = i->pb;
  av_packet_free(&p); avformat_free_context(o); avformat_close_input(&i);
  av_freep(&pi->buffer); avio_context_free(&pi);
  fclose(fi); fclose(fo);
  return 0;
}

// JPEG frame size from its SOF marker.
static int jpegTam(const unsigned char *j, int n, int *w, int *h) {
  if (n < 4 || j[0] != 0xFF || j[1] != 0xD8) return -1;
  for (int k = 2; k + 9 < n;) {
    if (j[k] != 0xFF) return -1;
    int m = j[k + 1], len = (j[k + 2] << 8) | j[k + 3];
    if (m >= 0xC0 && m <= 0xC2) { *h = (j[k + 5] << 8) | j[k + 6]; *w = (j[k + 7] << 8) | j[k + 8]; return 0; }
    k += 2 + len;
  }
  return -1;
}

static void um(const char *arq, const char *codec, const char *formato, const char *saida) {
  Fonte s = { fopen(arq, "rb"), 0 };
  CHECA(s.f, "abrir %s", arq);
  if (!s.f) return;
  fseeko(s.f, 0, SEEK_END); int64_t tam = ftello(s.f);
  char erro[160] = "";
  MiniMotor *m = mini_motor_abrir(ler, &s, tam, erro, sizeof erro);
  CHECA(m, "%s: mini_motor_abrir: %s", arq, erro);
  if (!m) { fclose(s.f); return; }
  const MiniInfo *in = mini_motor_info(m);
  printf("%s: %s/%s %dx%d %ld ms, %d keyframes indexed\n", arq, in->codec, in->formato,
         in->largura, in->altura, in->duracaoMs, in->chaves);
  CHECA(!strcmp(in->codec, codec), "codec %s != %s", in->codec, codec);
  CHECA(!strcmp(in->formato, formato), "formato %s != %s", in->formato, formato);
  CHECA(in->duracaoMs > 59000 && in->duracaoMs < 61000, "duracao %ld", in->duracaoMs);
  CHECA(in->largura == 640 && in->altura == 360, "tamanho %dx%d", in->largura, in->altura);
  int nAnt = -1; unsigned char *ant = NULL;
  for (long alvo = 0; alvo <= 50000; alvo += 10000) {
    unsigned char *jpg = NULL; int nj = 0; MiniQuadro q; memset(&q, 0, sizeof q);
    mini_motor_proximo(m, alvo + 10000, 2000);
    int r = mini_motor_quadro(m, alvo, 2000, 1, NULL, &jpg, &nj, &q, erro, sizeof erro);
    CHECA(r == 0 && jpg && nj > 0, "%s %ld ms: %s", arq, alvo, erro);
    if (r) continue;
    int w = 0, h = 0;
    CHECA(jpegTam(jpg, nj, &w, &h) == 0 && w == MINI_W && h == MINI_H, "%ld ms: jpeg %dx%d", alvo, w, h);
    // Keyframes every ~2 s (AVFoundation spaces HEVC ones up to 2.6 s): the
    // tile comes from the keyframe at or just before the target.
    CHECA(q.ptsMs >= alvo - 2700 && q.ptsMs <= alvo + 2000, "%ld ms: pts %ld", alvo, q.ptsMs);
    CHECA(!ant || nj != nAnt || memcmp(ant, jpg, nj), "%ld ms: same tile as the one before", alvo);
    printf("  %5ld ms -> pts %5ld  %5d B  decode %3u ms  total %3u ms\n", alvo, q.ptsMs, nj, q.decodMs, q.totalMs);
    if (saida) {
      char nome[512]; snprintf(nome, sizeof nome, "%s-%02ld.jpg", saida, alvo / 1000);
      FILE *o = fopen(nome, "wb"); if (o) { fwrite(jpg, 1, nj, o); fclose(o); }
    }
    free(ant); ant = jpg; nAnt = nj;
  }
  free(ant);
  CHECA(mini_motor_lidos(m) < tam * 2, "read %lld of a %lld-byte file", mini_motor_lidos(m), (long long)tam);
  mini_motor_fechar(m);
  fclose(s.f);
}

int main(int argc, char **argv) {
  if (argc < 4) { fprintf(stderr, "uso: %s h264.mov hevc.mov pasta\n", argv[0]); return 2; }
  av_log_set_level(AV_LOG_ERROR);
  const char *dir = argv[3];
  char mkv1[512], mkv2[512], s[512];
  snprintf(mkv1, sizeof mkv1, "%s/h264.mkv", dir);
  snprintf(mkv2, sizeof mkv2, "%s/hevc.mkv", dir);
  CHECA(remux(argv[1], mkv1) == 0, "remux h264");
  CHECA(remux(argv[2], mkv2) == 0, "remux hevc");
  snprintf(s, sizeof s, "%s/h264-mov", dir); um(argv[1], "h264", "mp4", s);
  snprintf(s, sizeof s, "%s/hevc-mov", dir); um(argv[2], "hevc", "mp4", s);
  snprintf(s, sizeof s, "%s/h264-mkv", dir); um(mkv1, "h264", "matroska", s);
  snprintf(s, sizeof s, "%s/hevc-mkv", dir); um(mkv2, "hevc", "matroska", s);
  printf(falhas ? "miniatura_motor: %d falha(s)\n" : "miniatura_motor: ok\n", falhas);
  return falhas != 0;
}
