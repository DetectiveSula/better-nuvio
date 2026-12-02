// YouTube trailers for the native apps: see trailerytb.h.
//
// Based on InAppYouTubeExtractor.kt and YouTubeRateLimitGate.kt from NuvioTV
// (https://github.com/NuvioMedia/NuvioTV, GPL-3.0). Translated to C for
// Nuvio+ on 19 Nov 2026 and reduced to the single-URL path: the adaptive
// (separate video + audio) path, captions and the decoder probe are left out,
// because the trailer players here take one url with picture and sound.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE   // strcasestr on glibc (Tizen)
#endif
#include "trailerytb.h"
#include "rede.h"
#include "js.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

// --- constants, as in InAppYouTubeExtractor.kt --------------------------------
#define YTB_UA_PADRAO "Mozilla/5.0 (Linux; Android 12; Android TV) AppleWebKit/537.36 " \
                      "(KHTML, like Gecko) Chrome/133.0.0.0 Safari/537.36"
#define YTB_CHAVE_RESERVA "AIzaSyAO_FJ2SlqU8Q4STEHLGCilw_Y9_11qcW8"
#define YTB_PAGINA "https://www.youtube.com/watch?v=dQw4w9WgXcQ&hl=en"
#define YTB_CONFIG_TTL_S      (3 * 60 * 60)   // a fresh watch config lives 3 h
#define YTB_RESERVA_TTL_S     (10 * 60)       // the fallback key, 10 min
#define YTB_PAUSA_BASE_S      60              // rate limit: 1 min, doubling...
#define YTB_PAUSA_MAX_S       (15 * 60)       // ...up to 15 min
#define YTB_DOBRAS_MAX        4
#define YTB_NEGATIVO_S        (30 * 60)       // "no trailer" is believed 30 min
#define YTB_PRAZO_MS          20000u

// The three identities, in NuvioTV's priority order. visionOS is the one that
// returns the HLS master playlist; Android carries the progressive MP4.
typedef struct {
  const char *chave, *id, *versao, *ua, *contexto;
} YtbCliente;
static const YtbCliente CLIENTES[] = {
  { "visionos", "101", "1.02",
    "Mozilla/5.0 (Macintosh; Intel Mac OS X 15_7_3) AppleWebKit/605.1.15 "
    "(KHTML, like Gecko) Version/26.0 Safari/605.1.15",
    "\"clientName\":\"VISIONOS\",\"clientVersion\":\"1.02\",\"deviceMake\":\"Apple\","
    "\"deviceModel\":\"RealityDevice17,1\",\"osName\":\"visionOS\","
    "\"osVersion\":\"26.5.23O471\",\"hl\":\"en\",\"gl\":\"US\"" },
  { "android", "3", "20.10.35",
    "com.google.android.youtube/20.10.35 (Linux; U; Android 14; en_US) gzip",
    "\"clientName\":\"ANDROID\",\"clientVersion\":\"20.10.35\",\"osName\":\"Android\","
    "\"osVersion\":\"14\",\"platform\":\"MOBILE\",\"androidSdkVersion\":34,"
    "\"hl\":\"en\",\"gl\":\"US\"" },
  { "ios", "5", "20.10.1",
    "com.google.ios.youtube/20.10.1 (iPhone16,2; U; CPU iOS 17_4 like Mac OS X)",
    "\"clientName\":\"IOS\",\"clientVersion\":\"20.10.1\",\"deviceModel\":\"iPhone16,2\","
    "\"osName\":\"iPhone\",\"osVersion\":\"17.4.0.21E219\",\"platform\":\"MOBILE\","
    "\"hl\":\"en\",\"gl\":\"US\"" },
};
#define N_CLIENTES ((int)(sizeof CLIENTES / sizeof CLIENTES[0]))

// --- pure parts ----------------------------------------------------------------
int trailerytb_id_valido(const char *s) {
  int i;
  if (!s) return 0;
  for (i = 0; s[i]; i++) {
    char c = s[i];
    if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
          c == '_' || c == '-')) return 0;
    if (i >= 11) return 0;
  }
  return i == 11;
}

// "\"NAME\":\"value\"" anywhere in `txt`.
static int campoTexto(const char *txt, const char *nome, char *dst, size_t n) {
  char padrao[64];
  const char *p, *q;
  size_t k;
  if (!txt || !dst || !n) return 0;
  snprintf(padrao, sizeof padrao, "\"%s\":\"", nome);
  p = strstr(txt, padrao);
  if (!p) return 0;
  p += strlen(padrao);
  q = strchr(p, '"');
  if (!q || q == p) return 0;
  k = (size_t)(q - p);
  if (k >= n) return 0;
  memcpy(dst, p, k); dst[k] = 0;
  return 1;
}

int trailerytb_config_da_pagina(const char *html, char *chave, size_t nChave,
                                char *visitante, size_t nVisitante) {
  if (visitante && nVisitante) visitante[0] = 0;
  if (chave && nChave) chave[0] = 0;
  if (visitante) campoTexto(html, "VISITOR_DATA", visitante, nVisitante);
  return campoTexto(html, "INNERTUBE_API_KEY", chave, nChave);
}

// The object that is the value of "chave" in [ini, fim): '{' in *o, its end in
// *oFim. Returns 1 when found.
static int objeto(const char *ini, const char *fim, const char *chave,
                  const char **o, const char **oFim) {
  char padrao[64];
  const char *p;
  size_t n;
  snprintf(padrao, sizeof padrao, "\"%s\"", chave);
  n = strlen(padrao);
  for (p = ini; p && (!fim || p < fim); ) {
    p = strstr(p, padrao);
    if (!p || (fim && p >= fim)) return 0;
    p += n;
    while (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t') p++;
    if (*p != ':') continue;
    p++;
    while (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t') p++;
    if (*p != '{') continue;
    *o = p;
    *oFim = js_fim(p);
    return *oFim != NULL;
  }
  return 0;
}

static int temN(const char *url) {
  return url && (strstr(url, "?n=") || strstr(url, "&n="));
}

// NuvioTV's videoScore: height first, then frame rate, then bit rate.
static double pontuar(int altura, int fps, double bitrate) {
  return altura * 1e9 + fps * 1e6 + bitrate;
}

void trailerytb_ler_resposta(const char *json, TytbResposta *r) {
  const char *o, *of;
  double melhor = -1.0;
  int melhorN = 1, melhorWebm = 1;
  if (!r) return;
  memset(r, 0, sizeof *r);
  if (!json) return;
  if (objeto(json, NULL, "playabilityStatus", &o, &of)) {
    char motivo[256] = "";
    js_texto(o, of, "status", r->status, sizeof r->status);
    js_texto(o, of, "reason", motivo, sizeof motivo);
    if (!strcmp(r->status, "LOGIN_REQUIRED")) {
      // "Sign in to confirm you're not a bot": YouTube is throttling this IP.
      // An age check belongs to the video; anything else may be a stale visitor.
      const char *b = strcasestr(motivo, "bot"), *a = strcasestr(motivo, "age");
      r->botCheck = b && (b == motivo || b[-1] == ' ') && (b[3] == 0 || b[3] == ' ' || b[3] == '.');
      r->ageCheck = a && (a == motivo || a[-1] == ' ') && (a[3] == 0 || a[3] == ' ' || a[3] == '.' || a[3] == '-');
    }
  }
  if (!objeto(json, NULL, "streamingData", &o, &of)) return;
  js_texto(o, of, "hlsManifestUrl", r->hls, sizeof r->hls);
  // "formats" = the muxed (picture + sound) files. Order as NuvioTV's
  // sortCandidates: best score, then no "n" throttling parameter, then MP4
  // before WebM (the client order is the order we ask in).
  { const char *p = js_array(o, of, "formats");
    for (; p && p < of; p = js_prox(js_fim(p))) {
      const char *pe = js_fim(p);
      char url[4096] = "", mime[96] = "", rotulo[24] = "";
      int altura, fps, n, webm;
      double sc;
      if (!pe) break;
      if (*p != '{') continue;
      if (!js_texto(p, pe, "url", url, sizeof url) || !url[0]) continue;   // signatureCipher: skip
      js_texto(p, pe, "mimeType", mime, sizeof mime);
      if (mime[0] && !strstr(mime, "video/")) continue;
      altura = (int)js_num(p, pe, "height", 0);
      if (altura <= 0 && js_texto(p, pe, "qualityLabel", rotulo, sizeof rotulo)) altura = atoi(rotulo);
      fps = (int)js_num(p, pe, "fps", 0);
      sc = pontuar(altura, fps, js_num(p, pe, "bitrate", js_num(p, pe, "averageBitrate", 0)));
      n = temN(url);
      webm = strstr(mime, "webm") != NULL;
      if (sc > melhor || (sc == melhor && (n < melhorN || (n == melhorN && webm < melhorWebm)))) {
        melhor = sc; melhorN = n; melhorWebm = webm;
        snprintf(r->progressivo, sizeof r->progressivo, "%s", url);
        r->progAltura = altura;
      }
    } }
}

int trailerytb_hls_melhor(const char *m3u8, long *banda) {
  const char *p = m3u8;
  int melhorAlt = 0, melhorLarg = 0;
  long melhorBanda = 0;
  if (banda) *banda = 0;
  if (!m3u8) return 0;
  while ((p = strstr(p, "#EXT-X-STREAM-INF:")) != NULL) {
    const char *fimLinha = strchr(p, '\n'), *r, *b, *prox;
    int larg = 0, alt = 0;
    long bw = 0;
    if (!fimLinha) break;
    r = strstr(p, "RESOLUTION=");
    if (r && r < fimLinha) sscanf(r + 11, "%dx%d", &larg, &alt);
    b = strstr(p, "BANDWIDTH=");
    if (b && b < fimLinha) bw = atol(b + 10);
    // The next non-empty line must be the variant's uri, not another tag.
    prox = fimLinha + 1;
    while (*prox == '\r' || *prox == '\n' || *prox == ' ') prox++;
    if (*prox && *prox != '#' &&
        (alt > melhorAlt || (alt == melhorAlt && bw > melhorBanda) ||
         (alt == melhorAlt && bw == melhorBanda && larg > melhorLarg))) {
      melhorAlt = alt; melhorBanda = bw; melhorLarg = larg;
      if (!melhorAlt) melhorAlt = 1;   // a variant without RESOLUTION still counts
    }
    p = fimLinha;
  }
  if (banda) *banda = melhorBanda;
  return melhorAlt;
}

// --- the playlist the TV gets (owner, 20/11/2026) ------------------------------
// "Very low quality", "the audio kicks in delayed", "a different language" on
// the Samsung TV. YouTube's master lists 16 variants from 144p up, H.264 and
// VP9, with the sound as a SEPARATE rendition in two groups (HE-AAC for the
// small variants, AAC-LC for 360p up), dubbed tracks as more renditions, and
// auto captions with AUTOSELECT=YES. AVPlay starts on the first, smallest
// variant and climbs slowly (a 2-minute trailer stays blurry), and the climb
// changes the audio group, so the sound restarts a few seconds in.
// What the TV gets instead: ONE H.264 variant (the tallest up to 1080p, then
// the highest bit rate), the ONE audio rendition of its group (the original
// track over a dub, then the default) and no captions.
static const char *attr(const char *ini, const char *fim, const char *nome, char *dst, size_t n) {
  size_t ln = strlen(nome);
  const char *p = ini;
  dst[0] = 0;
  while ((p = strstr(p, nome)) != NULL && p < fim) {
    if ((p == ini || p[-1] == ',' || p[-1] == ':') && p[ln] == '=') {
      const char *v = p + ln + 1, *e;
      if (*v == '"') { v++; e = memchr(v, '"', (size_t)(fim - v)); }
      else { e = v; while (e < fim && *e != ',') e++; }
      if (!e) e = fim;
      snprintf(dst, n, "%.*s", (int)(e - v), v);
      return dst;
    }
    p += ln;
  }
  return NULL;
}

// The line [ini, fim) without the attribute `nome` (and its comma).
static void semAttr(const char *ini, const char *fim, const char *nome, char *dst, size_t n) {
  size_t ln = strlen(nome), k = 0;
  const char *p = ini;
  while (p < fim && k + 1 < n) {
    if (p > ini && p[-1] == ',' && !strncmp(p, nome, ln) && p[ln] == '=') {
      const char *e = p + ln + 1;
      if (*e == '"') { e = memchr(e + 1, '"', (size_t)(fim - e - 1)); e = e ? e + 1 : fim; }
      else while (e < fim && *e != ',') e++;
      if (k && dst[k - 1] == ',') k--;   // drop the comma before it
      p = e;
      continue;
    }
    dst[k++] = *p++;
  }
  dst[k] = 0;
}

static const char *fimDaLinha(const char *p) {
  const char *e = strchr(p, '\n');
  if (!e) e = p + strlen(p);
  while (e > p && e[-1] == '\r') e--;
  return e;
}

int trailerytb_hls_reduzir(const char *m3u8, char *out, size_t n, int *altura) {
  const char *p, *vIni = NULL, *vFim = NULL, *uIni = NULL, *uFim = NULL, *aIni = NULL, *aFim = NULL;
  int melhorAlt = 0, aPontos = -1;
  long melhorBw = -1;
  char grupo[64] = "", v[128];
  size_t k;
  if (altura) *altura = 0;
  if (!m3u8 || !out || n < 64 || strncmp(m3u8, "#EXTM3U", 7)) return 0;
  for (p = m3u8; (p = strstr(p, "#EXT-X-STREAM-INF:")) != NULL; ) {
    const char *f = fimDaLinha(p), *u = f;
    int larg = 0, alt = 0;
    long bw;
    while (*u == '\r' || *u == '\n' || *u == ' ') u++;
    if (!*u || *u == '#') { p = f; continue; }
    if (!attr(p + 18, f, "CODECS", v, sizeof v) || strncmp(v, "avc1", 4)) { p = f; continue; }
    if (attr(p + 18, f, "RESOLUTION", v, sizeof v)) sscanf(v, "%dx%d", &larg, &alt);
    bw = attr(p + 18, f, "BANDWIDTH", v, sizeof v) ? atol(v) : 0;
    if (alt <= 1080 && (alt > melhorAlt || (alt == melhorAlt && bw > melhorBw))) {
      melhorAlt = alt; melhorBw = bw;
      vIni = p; vFim = f; uIni = u; uFim = fimDaLinha(u);
      if (!attr(p + 18, f, "AUDIO", grupo, sizeof grupo)) grupo[0] = 0;
    }
    p = f;
  }
  if (!vIni) return 0;
  if (grupo[0]) {
    for (p = m3u8; (p = strstr(p, "#EXT-X-MEDIA:")) != NULL; ) {
      const char *f = fimDaLinha(p);
      int pts;
      if (!attr(p + 13, f, "TYPE", v, sizeof v) || strcmp(v, "AUDIO") ||
          !attr(p + 13, f, "GROUP-ID", v, sizeof v) || strcmp(v, grupo)) { p = f; continue; }
      pts = 1;
      if (attr(p + 13, f, "DEFAULT", v, sizeof v) && !strcmp(v, "YES")) pts = 2;
      if (attr(p + 13, f, "NAME", v, sizeof v) && strcasestr(v, "original")) pts = 3;
      if (pts > aPontos) { aPontos = pts; aIni = p; aFim = f; }
      p = f;
    }
    if (!aIni) return 0;   // a variant without its sound would play mute
  }
  k = (size_t)snprintf(out, n, "#EXTM3U\n%s",
                       strstr(m3u8, "#EXT-X-INDEPENDENT-SEGMENTS") ? "#EXT-X-INDEPENDENT-SEGMENTS\n" : "");
  if (aIni) {
    char lin[4096], a2[4096];
    // The one rendition is the default; nothing else for the player to pick.
    semAttr(aIni, aFim, "DEFAULT", lin, sizeof lin);
    semAttr(lin, lin + strlen(lin), "AUTOSELECT", a2, sizeof a2);
    k += (size_t)snprintf(out + k, k < n ? n - k : 0, "%s,DEFAULT=YES,AUTOSELECT=YES\n", a2);
  }
  { char lin[2048], l2[2048];
    semAttr(vIni, vFim, "SUBTITLES", lin, sizeof lin);
    semAttr(lin, lin + strlen(lin), "CLOSED-CAPTIONS", l2, sizeof l2);
    k += (size_t)snprintf(out + k, k < n ? n - k : 0, "%s\n%.*s\n", l2, (int)(uFim - uIni), uIni); }
  if (k >= n) return 0;
  if (altura) *altura = melhorAlt;
  return 1;
}

long trailerytb_expira(const char *url) {
  const char *p;
  if (!url) return 0;
  if ((p = strstr(url, "expire=")) != NULL) return atol(p + 7);   // googlevideo query
  if ((p = strstr(url, "/expire/")) != NULL) return atol(p + 8);  // manifest path
  return 0;
}

// --- state ---------------------------------------------------------------------
// TWO TABLES (02/12/2026, "low-quality trailers although YouTube has 1080p").
//   tab   the playable answer per video: url (+ the reduced playlist) until
//         YouTube's signature expires (~6 h). Saved on disk, so a relaunch
//         within that window plays without asking YouTube again.
//   qtab  what a video IS: the tallest picture its HLS offers this player
//         (H.264, up to 1080p). That does not change with the signature, so it
//         is kept for days and saved on disk; the picker uses it to skip a
//         known low-resolution upload without a lookup.
// Only an HLS answer is a measure of the video. The 360p muxed MP4 is what
// YouTube serves EVERY video as (it stopped muxing above 360p), so it says
// nothing about the upload: it is kept for minutes (YTB_PROG_TTL_S) and never
// written to qtab, and the next ask retries the HLS. It used to be believed
// for the url's whole ~6 h life, so one failed manifest download marked a
// 1080p trailer "low" and the picker moved to a worse one, or to none.
#define YTB_MAX 32
#define YTB_QMAX 256
#define YTB_PROG_TTL_S      (15 * 60)
#define YTB_Q_ALTO_TTL_S    (30L * 24 * 60 * 60)   // a 1080p upload stays 1080p
#define YTB_Q_BAIXO_TTL_S   (3L * 24 * 60 * 60)    // fresh uploads gain HD later
typedef struct {
  char id[12];
  char url[4096];
  char *manif;        // the reduced playlist the local server hands the TV
  long valeAte;       // epoch; result believed until then
  int  emVoo, respondeu;
  int  larg, alt;     // what the TV gets (0 = unknown), for trailerytb_1080p
  int  hls;           // url is an HLS playlist (not the 360p muxed MP4)
  int  local;         // url is the local server's (rebuilt on every launch)
} Entrada;
typedef struct { char id[12]; int larg, alt; long em; } Qualidade;
static Entrada tab[YTB_MAX];
static int nTab, proxSlot;
static Qualidade qtab[YTB_QMAX];
static int nQ, proxQ;
static char cacheDir[512];
static pthread_mutex_t mtx = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t cfgMtx = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t discoMtx = PTHREAD_MUTEX_INITIALIZER;
#define YTB_VIS_MAX 2048   // the visitor id grew to ~450 characters (Nov 2026)
static char cfgChave[96], cfgVisitante[YTB_VIS_MAX];
static long cfgEm, cfgTtl;
static int  greves;          // YouTubeRateLimitGate: strikes
static long bloqueadoAte;    // epoch seconds

static long agora(void) { return (long)time(NULL); }

int trailerytb_eh_1080p(int larg, int alt) { return larg >= 1900 || alt >= 1060; }

static Entrada *achar(const char *id) {
  int i;
  for (i = 0; i < nTab; i++) if (!strcmp(tab[i].id, id)) return &tab[i];
  return NULL;
}
static Entrada *reservar(const char *id) {
  Entrada *e = achar(id);
  if (e) return e;
  if (nTab < YTB_MAX) e = &tab[nTab++];
  else {
    // Never evict a lookup in flight: its thread writes the answer back by id.
    int k;
    for (k = 0; k < YTB_MAX && tab[proxSlot].emVoo; k++) proxSlot = (proxSlot + 1) % YTB_MAX;
    e = &tab[proxSlot]; proxSlot = (proxSlot + 1) % YTB_MAX;
  }
  free(e->manif);
  memset(e, 0, sizeof *e);
  snprintf(e->id, sizeof e->id, "%s", id);
  return e;
}
static Entrada *valida(const char *id) {   // with mtx
  Entrada *e = achar(id);
  return e && e->respondeu && e->url[0] && agora() < e->valeAte ? e : NULL;
}

// Quality knowledge (with mtx).
static Qualidade *qAchar(const char *id) {
  int i;
  long t = agora();
  for (i = 0; i < nQ; i++)
    if (!strcmp(qtab[i].id, id)) {
      long ttl = trailerytb_eh_1080p(qtab[i].larg, qtab[i].alt) ? YTB_Q_ALTO_TTL_S : YTB_Q_BAIXO_TTL_S;
      return t - qtab[i].em < ttl ? &qtab[i] : NULL;
    }
  return NULL;
}
static void qGravar(const char *id, int larg, int alt, long em) {
  Qualidade *q = NULL;
  int i;
  for (i = 0; i < nQ; i++) if (!strcmp(qtab[i].id, id)) { q = &qtab[i]; break; }
  if (!q) {
    if (nQ < YTB_QMAX) q = &qtab[nQ++];
    else { q = &qtab[proxQ]; proxQ = (proxQ + 1) % YTB_QMAX; }
  }
  snprintf(q->id, sizeof q->id, "%s", id);
  q->larg = larg; q->alt = alt; q->em = em;
}

// --- disk cache ------------------------------------------------------------------
// <dir>/ytb-cache.txt, rewritten whole after each answer (a few KB):
//   Q <id> <width> <height> <measured-at>
//   U <id> <valid-until> <width> <height> <local> <url>
// and <dir>/ytb-<id>.m3u8, the reduced playlist (served by the local server,
// or played as file:// where there is none: Android).
static void caminhoManif(const char *id, char *dst, size_t n) {
  snprintf(dst, n, "%s/ytb-%s.m3u8", cacheDir, id);
}
static int gravarManif(const char *id, const char *txt) {
  char c[600];
  FILE *f;
  if (!cacheDir[0] || !txt) return 0;
  caminhoManif(id, c, sizeof c);
  if (!(f = fopen(c, "w"))) return 0;
  fputs(txt, f);
  return fclose(f) == 0;
}
static char *lerManif(const char *id) {
  char c[600];
  FILE *f;
  long tam;
  char *b;
  caminhoManif(id, c, sizeof c);
  if (!(f = fopen(c, "r"))) return NULL;
  fseek(f, 0, SEEK_END); tam = ftell(f); fseek(f, 0, SEEK_SET);
  if (tam <= 0 || tam > 256 * 1024 || !(b = malloc((size_t)tam + 1))) { fclose(f); return NULL; }
  tam = (long)fread(b, 1, (size_t)tam, f);
  b[tam] = 0;
  fclose(f);
  if (strncmp(b, "#EXTM3U", 7)) { free(b); return NULL; }
  return b;
}

static void salvarDisco(void) {
  char c[600], tmp[620];
  FILE *f;
  int i;
  if (!cacheDir[0]) return;
  pthread_mutex_lock(&discoMtx);
  snprintf(c, sizeof c, "%s/ytb-cache.txt", cacheDir);
  snprintf(tmp, sizeof tmp, "%s.tmp", c);
  if ((f = fopen(tmp, "w")) != NULL) {
    long t = agora();
    pthread_mutex_lock(&mtx);
    for (i = 0; i < nQ; i++)
      if (qtab[i].id[0]) fprintf(f, "Q %s %d %d %ld\n", qtab[i].id, qtab[i].larg, qtab[i].alt, qtab[i].em);
    for (i = 0; i < nTab; i++) {
      const Entrada *e = &tab[i];
      // Only HLS answers: the muxed MP4 is a stopgap, not worth a relaunch.
      if (e->respondeu && e->url[0] && e->hls && e->valeAte > t + 60 && !strchr(e->url, ' '))
        fprintf(f, "U %s %ld %d %d %d %s\n", e->id, e->valeAte, e->larg, e->alt, e->local, e->url);
    }
    pthread_mutex_unlock(&mtx);
    if (fclose(f) == 0) rename(tmp, c);
    else remove(tmp);
  }
  pthread_mutex_unlock(&discoMtx);
}

static int (*urlLocal)(const char *id, char *dst, size_t n);

static void carregarDisco(void) {
  char c[600];
  static char linha[4400];
  FILE *f;
  long t = agora();
  snprintf(c, sizeof c, "%s/ytb-cache.txt", cacheDir);
  if (!(f = fopen(c, "r"))) return;
  while (fgets(linha, sizeof linha, f)) {
    char id[16], url[4096];
    int larg, alt, local;
    long em;
    linha[strcspn(linha, "\r\n")] = 0;
    if (sscanf(linha, "Q %15s %d %d %ld", id, &larg, &alt, &em) == 4) {
      if (trailerytb_id_valido(id) && alt > 0 && em <= t) {
        pthread_mutex_lock(&mtx); qGravar(id, larg, alt, em); pthread_mutex_unlock(&mtx);
      }
    } else if (sscanf(linha, "U %15s %ld %d %d %d %4095s", id, &em, &larg, &alt, &local, url) == 6) {
      char *man = NULL;
      Entrada *e;
      if (!trailerytb_id_valido(id) || em <= t + 120) continue;
      if (local) {
        // The local server's port may differ from the last launch: rebuild
        // its url, and it needs the playlist back in memory.
        if (!urlLocal || !(man = lerManif(id)) || !urlLocal(id, url, sizeof url)) { free(man); continue; }
      } else if (!strncmp(url, "file://", 7)) {
        FILE *g = fopen(url + 7, "r");
        if (!g) continue;
        fclose(g);
      }
      pthread_mutex_lock(&mtx);
      e = reservar(id);
      if (!e->emVoo) {
        snprintf(e->url, sizeof e->url, "%s", url);
        e->valeAte = em; e->larg = larg; e->alt = alt;
        e->hls = 1; e->local = local; e->respondeu = 1;
        free(e->manif); e->manif = man; man = NULL;
      }
      pthread_mutex_unlock(&mtx);
      free(man);
    }
  }
  fclose(f);
}

void trailerytb_definir_cache(const char *dir) {
  if (!dir || !dir[0]) { cacheDir[0] = 0; return; }
  snprintf(cacheDir, sizeof cacheDir, "%s", dir);
  carregarDisco();
}

int trailerytb_bloqueado(void) {
  int b;
  pthread_mutex_lock(&mtx);
  b = agora() < bloqueadoAte;
  pthread_mutex_unlock(&mtx);
  return b;
}
// Each strike doubles the pause, up to 15 min; a success resets it.
static long pausar(void) {
  long s;
  int d;
  pthread_mutex_lock(&mtx);
  greves++;
  d = greves - 1 < YTB_DOBRAS_MAX ? greves - 1 : YTB_DOBRAS_MAX;
  s = (long)YTB_PAUSA_BASE_S << d;
  if (s > YTB_PAUSA_MAX_S) s = YTB_PAUSA_MAX_S;
  bloqueadoAte = agora() + s;
  pthread_mutex_unlock(&mtx);
  return s;
}
static void sucesso(void) {
  pthread_mutex_lock(&mtx);
  greves = 0; bloqueadoAte = 0;
  pthread_mutex_unlock(&mtx);
}

// --- network -------------------------------------------------------------------
// GET or POST; body in *corpo (caller frees), returns the HTTP status (0 = no
// answer at all).
static int pedir(const char *metodo, const char *url, const char *const *cab,
                 const char *corpo, char **saida) {
  RedeResposta r = {0};
  RedePedido q = {0};
  int st;
  *saida = NULL;
  q.metodo = metodo; q.url = url; q.cabecalhos = cab;
  q.corpo = corpo; q.n_corpo = corpo ? strlen(corpo) : 0;
  q.prazo_ms = YTB_PRAZO_MS; q.seguir = 1;
  // YouTube's headers (cookies, security policy) pass the 16 KB default.
  q.max_cabecalhos = REDE_CAB_MAXIMO;
  rede_pedir(&q, &r);
  st = r.erro == REDE_OK ? r.status : 0;
  if (st >= 200 && st < 300 && r.corpo) { *saida = r.corpo; r.corpo = NULL; }
  rede_resposta_limpar(&r);
  return st;
}

enum { CFG_OK = 0, CFG_LIMITE = 1 };
// The api key and visitor id, from a cached watch page. `forcar` refetches.
static int garantirConfig(int forcar, char *chave, size_t nChave, char *vis, size_t nVis) {
  static const char *const cab[] = {
    "Accept-Language: en-US,en;q=0.9", "User-Agent: " YTB_UA_PADRAO, NULL };
  int r = CFG_OK;
  pthread_mutex_lock(&cfgMtx);
  if (forcar || !cfgChave[0] || agora() - cfgEm > cfgTtl) {
    char *html = NULL;
    int st = pedir(NULL, YTB_PAGINA, cab, NULL, &html);
    char k[96] = "", v[YTB_VIS_MAX] = "";
    if (st == 429) r = CFG_LIMITE;
    else if (html && trailerytb_config_da_pagina(html, k, sizeof k, v, sizeof v)) {
      snprintf(cfgChave, sizeof cfgChave, "%s", k);
      snprintf(cfgVisitante, sizeof cfgVisitante, "%s", v);
      cfgEm = agora(); cfgTtl = YTB_CONFIG_TTL_S;
    } else if (!cfgChave[0] || forcar) {
      // A consent or bot-check page can replace the watch page while the
      // player API still answers: keep going with the fallback key, briefly.
      snprintf(cfgChave, sizeof cfgChave, "%s", YTB_CHAVE_RESERVA);
      cfgVisitante[0] = 0;
      cfgEm = agora(); cfgTtl = YTB_RESERVA_TTL_S;
    }
    free(html);
  }
  snprintf(chave, nChave, "%s", cfgChave);
  snprintf(vis, nVis, "%s", cfgVisitante);
  pthread_mutex_unlock(&cfgMtx);
  return r;
}

// One player request as client `c`. Returns the HTTP status.
static int perguntar(const YtbCliente *c, const char *id, const char *chave,
                     const char *vis, TytbResposta *r) {
  char url[256], corpo[1024], h1[64], h2[64], h3[320], h4[YTB_VIS_MAX + 32];
  const char *cab[10];
  int n = 0, st;
  char *json = NULL;
  snprintf(url, sizeof url, "https://www.youtube.com/youtubei/v1/player?key=%s", chave);
  snprintf(corpo, sizeof corpo,
           "{\"videoId\":\"%s\",\"contentCheckOk\":true,\"racyCheckOk\":true,"
           "\"context\":{\"client\":{%s}},\"playbackContext\":{\"contentPlaybackContext\":"
           "{\"html5Preference\":\"HTML5_PREF_WANTS\"}}}", id, c->contexto);
  snprintf(h1, sizeof h1, "X-YouTube-Client-Name: %s", c->id);
  snprintf(h2, sizeof h2, "X-YouTube-Client-Version: %s", c->versao);
  snprintf(h3, sizeof h3, "User-Agent: %s", c->ua);
  cab[n++] = "Content-Type: application/json";
  cab[n++] = "Origin: https://www.youtube.com";
  cab[n++] = "Accept-Language: en-US,en;q=0.9";
  cab[n++] = h1; cab[n++] = h2; cab[n++] = h3;
  if (vis && vis[0]) { snprintf(h4, sizeof h4, "X-Goog-Visitor-Id: %s", vis); cab[n++] = h4; }
  cab[n] = NULL;
  st = pedir("POST", url, cab, corpo, &json);
  trailerytb_ler_resposta(json, r);
  free(json);
  return st;
}

// The manifest is only trusted once it downloads and lists a variant.
// `*master` gets the playlist (caller frees) when it serves.
static int hlsServe(const char *url, int *altura, char **master) {
  static const char *const cab[] = { "User-Agent: " YTB_UA_PADRAO, NULL };
  char *m = NULL;
  long banda;
  int st = pedir(NULL, url, cab, NULL, &m);
  *altura = (st >= 200 && st < 300 && m) ? trailerytb_hls_melhor(m, &banda) : 0;
  if (*altura > 0) *master = m;
  else free(m);
  return *altura > 0;
}

// The local server's hook (main.c): the url it serves `id`'s playlist at.
void trailerytb_definir_local(int (*fn)(const char *id, char *dst, size_t n)) { urlLocal = fn; }

// A progressive url is used once one byte of it downloads (NuvioTV probes the
// CDN the same way; the alternate CDN hosts are left out here).
static int progressivoServe(const char *url) {
  static const char *const cab[] = { "Range: bytes=0-0", "User-Agent: " YTB_UA_PADRAO, NULL };
  RedeResposta r = {0};
  RedePedido q = {0};
  int ok;
  q.url = url; q.cabecalhos = cab; q.prazo_ms = 4000; q.seguir = 1; q.max_bytes = 4096;
  rede_pedir(&q, &r);
  ok = r.erro == REDE_OK && (r.status == 200 || r.status == 206);
  rede_resposta_limpar(&r);
  return ok;
}

enum { EX_NADA = 0, EX_ACHOU = 1, EX_LIMITE = 2, EX_LOGIN = 3 };
// RESOLUTION of the first variant (the reduced playlist has one).
static void resolucaoDe(const char *m3u8, int *larg, int *alt) {
  const char *p = m3u8 ? strstr(m3u8, "#EXT-X-STREAM-INF:") : NULL;
  char v[64];
  if (!p) return;
  if (attr(p + 18, fimDaLinha(p), "RESOLUTION", v, sizeof v)) sscanf(v, "%dx%d", larg, alt);
}

typedef struct {
  char url[4096];
  const char *como;
  char *manif;        // the reduced playlist (caller frees)
  int larg, alt, hls, local;
  long expira;        // the signature's expiry (from YouTube's manifest url)
} Extraido;

// One HLS master that downloaded: what the player gets and how big it is.
// THE PLAYER GETS ONE VARIANT. The full master makes AVPlay and Media3 start
// on the smallest variant and climb (a 2-minute trailer stays blurry), so the
// reduced copy (one H.264 variant up to 1080p + its one audio rendition) is
// handed out: by the local server (Samsung .tpk, LG), or as a file:// playlist
// where there is none (Android, the same way Apple's reduced master plays
// there). Only without either does the player get YouTube's own master.
static void usarHls(const char *id, const char *hlsUrl, const char *master, int altMaster,
                    const char *como, Extraido *x) {
  size_t cap = strlen(master) + 64;
  char *red = malloc(cap);
  int altRed = 0;
  x->como = como; x->hls = 1; x->expira = trailerytb_expira(hlsUrl);
  if (red && trailerytb_hls_reduzir(master, red, cap, &altRed)) {
    x->alt = altRed; x->larg = altRed * 16 / 9;
    resolucaoDe(red, &x->larg, &x->alt);
    if (urlLocal && urlLocal(id, x->url, sizeof x->url)) {
      x->local = 1;
      gravarManif(id, red);   // for the next launch (the port is rebuilt)
      x->manif = red;
      printf("[trailer] youtube %s: HLS %dx%d H.264, um audio, servido local (%s)\n",
             id, x->larg, x->alt, como);
      return;
    }
    if (gravarManif(id, red)) {
      char c[600];
      caminhoManif(id, c, sizeof c);
      snprintf(x->url, sizeof x->url, "file://%s", c);
      x->manif = red;
      printf("[trailer] youtube %s: HLS %dx%d H.264, um audio, arquivo local (%s)\n",
             id, x->larg, x->alt, como);
      return;
    }
  }
  free(red);
  // No H.264 variant with its sound (or nowhere to serve the copy): YouTube's
  // own master, measured by its best variant.
  snprintf(x->url, sizeof x->url, "%s", hlsUrl);
  if (!x->alt) { x->alt = altMaster; x->larg = altMaster * 16 / 9; }
  printf("[trailer] youtube %s: HLS ate %dp (%s)\n", id, altMaster, como);
}

// The clients in order, stopping at the first HLS manifest that plays; the
// best progressive (360p since YouTube stopped muxing higher) is the fallback.
static int extrair(const char *id, int forcarConfig, Extraido *x) {
  char chave[96], vis[YTB_VIS_MAX], prog[4096] = "";
  int i, logins = 0, bots = 0, progAlt = 0, respostas = 0;
  memset(x, 0, sizeof *x);
  if (garantirConfig(forcarConfig, chave, sizeof chave, vis, sizeof vis) == CFG_LIMITE) return EX_LIMITE;
  for (i = 0; i < N_CLIENTES; i++) {
    TytbResposta r;
    int st = perguntar(&CLIENTES[i], id, chave, vis, &r);
    if (st == 429) return EX_LIMITE;
    if (st < 200 || st >= 300) continue;
    if (!strcmp(r.status, "LOGIN_REQUIRED")) {
      if (r.botCheck) bots++;
      else if (!r.ageCheck) logins++;
      continue;
    }
    if (r.status[0] && strcmp(r.status, "OK")) continue;
    respostas++;
    if (r.hls[0]) {
      int alt = 0;
      char *master = NULL;
      // One retry: a manifest that does not download once is usually the
      // network, and without it this video would fall to the 360p MP4.
      if (hlsServe(r.hls, &alt, &master) || hlsServe(r.hls, &alt, &master)) {
        usarHls(id, r.hls, master, alt, CLIENTES[i].chave, x);
        free(master);
        return EX_ACHOU;
      }
      printf("[trailer] youtube %s: HLS de %s nao baixou\n", id, CLIENTES[i].chave);
    }
    if (r.progressivo[0] && r.progAltura > progAlt) {
      snprintf(prog, sizeof prog, "%s", r.progressivo);
      progAlt = r.progAltura;
    }
  }
  if (prog[0] && progressivoServe(prog)) {
    snprintf(x->url, sizeof x->url, "%s", prog);
    x->como = "progressivo";
    x->alt = progAlt; x->larg = progAlt * 16 / 9;
    printf("[trailer] youtube %s: MP4 %dp (sem HLS; tenta de novo em %d min)\n",
           id, progAlt, YTB_PROG_TTL_S / 60);
    return EX_ACHOU;
  }
  if (!respostas && bots) return EX_LIMITE;
  if (!respostas && logins == N_CLIENTES) return EX_LOGIN;
  return EX_NADA;
}

static void *buscar(void *arg) {
  char id[12];
  Extraido x;
  int r;
  long vale, t;
  Entrada *e;
  snprintf(id, sizeof id, "%s", (const char *)arg);
  free(arg);
  r = extrair(id, 0, &x);
  // Only a stale visitor id is fixed by a fresh watch page; anything else
  // would fail the same way, and every request counts toward YouTube's limit.
  if (r == EX_LOGIN) { free(x.manif); r = extrair(id, 1, &x); }
  if (r == EX_ACHOU) sucesso();
  else if (r == EX_LIMITE)
    printf("[trailer] youtube %s: YouTube recusando pedidos, pausa de %ld s\n", id, pausar());
  else printf("[trailer] youtube %s: sem trailer tocavel\n", id);
  fflush(stdout);
  t = agora();
  if (r == EX_ACHOU && x.hls) {
    vale = x.expira - 600;
    if (vale < t + 600) vale = t + 3600;   // no expiry in the url
  } else if (r == EX_ACHOU) vale = t + YTB_PROG_TTL_S;
  else vale = t + YTB_NEGATIVO_S;
  pthread_mutex_lock(&mtx);
  e = reservar(id);
  e->emVoo = 0;
  e->respondeu = 1;
  if (r == EX_ACHOU) snprintf(e->url, sizeof e->url, "%s", x.url);
  else e->url[0] = 0;
  e->larg = r == EX_ACHOU ? x.larg : 0;
  e->alt = r == EX_ACHOU ? x.alt : 0;
  e->hls = r == EX_ACHOU && x.hls;
  e->local = r == EX_ACHOU && x.local;
  free(e->manif);
  e->manif = r == EX_ACHOU && x.local ? x.manif : NULL;
  if (!(r == EX_ACHOU && x.local)) free(x.manif);
  // A pause is not an answer about the video: try again after it.
  e->valeAte = r == EX_LIMITE ? 0 : vale;
  if (e->hls) qGravar(id, e->larg, e->alt, t);
  pthread_mutex_unlock(&mtx);
  if (r == EX_ACHOU && x.hls) salvarDisco();
  return NULL;
}

void trailerytb_pedir(const char *id) {
  Entrada *e;
  pthread_t f;
  char *arg;
  if (!trailerytb_id_valido(id)) return;
  pthread_mutex_lock(&mtx);
  if (agora() < bloqueadoAte) { pthread_mutex_unlock(&mtx); return; }
  e = reservar(id);
  if (e->emVoo || (e->respondeu && agora() < e->valeAte)) { pthread_mutex_unlock(&mtx); return; }
  e->emVoo = 1; e->respondeu = 0;
  pthread_mutex_unlock(&mtx);
  arg = strdup(id);
  if (!arg) { pthread_mutex_lock(&mtx); e->emVoo = 0; e->respondeu = 1; pthread_mutex_unlock(&mtx); return; }
  if (pthread_create(&f, NULL, buscar, arg) == 0) pthread_detach(f);
  else { free(arg); pthread_mutex_lock(&mtx); e->emVoo = 0; e->respondeu = 1; pthread_mutex_unlock(&mtx); }
}

const char *trailerytb_url(const char *id) {
  Entrada *e;
  const char *u = NULL;
  if (!trailerytb_id_valido(id)) return NULL;
  pthread_mutex_lock(&mtx);
  e = valida(id);
  if (e) u = e->url;
  pthread_mutex_unlock(&mtx);
  return u;
}

// 1080p OR BETTER (owner, 24/11/2026: "quality minimum 1080p"). YouTube calls
// a 1920x804 scope trailer 1080p, so the width counts as much as the height.
int trailerytb_1080p(const char *id) {
  Entrada *e;
  int ok = 0;
  if (!trailerytb_id_valido(id)) return 0;
  pthread_mutex_lock(&mtx);
  e = valida(id);
  if (e) ok = trailerytb_eh_1080p(e->larg, e->alt);
  pthread_mutex_unlock(&mtx);
  return ok;
}

int trailerytb_qualidade(const char *id, int *larg, int *alt) {
  Qualidade *q;
  int ok = 0;
  if (larg) *larg = 0;
  if (alt) *alt = 0;
  if (!trailerytb_id_valido(id)) return 0;
  pthread_mutex_lock(&mtx);
  q = qAchar(id);
  if (q) { ok = 1; if (larg) *larg = q->larg; if (alt) *alt = q->alt; }
  pthread_mutex_unlock(&mtx);
  return ok;
}

// THE PICK (02/12/2026). `ids` come best first from TMDB's ranking (proper
// trailer, language, official channel, Trailer over Teaser). Walk them in
// order and take the first that plays at 1080p or better; one lookup at a
// time, and the better-ranked one is never skipped for being slower.
// A video KNOWN to top out lower (qtab, measured on an earlier HLS answer) is
// passed over without asking YouTube. None at 1080p: the tallest of them
// (ranking breaks ties; HLS over the 360p MP4) goes to *reserva, which
// trailerfonte plays only after every better source, Apple included, came up
// empty. The reserve is looked up only then, and only that one.
const char *trailerytb_escolher(const char *const *ids, int n, int *pronto, const char **reserva) {
  int i, melhor = -1, melhorPts = 0;
  const char *res = NULL;
  *pronto = 1;
  if (reserva) *reserva = NULL;
  for (i = 0; i < n; i++) {
    int larg = 0, alt = 0, conhecida, pts;
    Entrada *e;
    if (!trailerytb_id_valido(ids[i])) continue;
    pthread_mutex_lock(&mtx);
    e = valida(ids[i]);
    conhecida = !e && qAchar(ids[i]) != NULL;
    if (e) { larg = e->larg; alt = e->alt; pts = alt * 2 + e->hls; }
    else if (conhecida) { Qualidade *q = qAchar(ids[i]); larg = q->larg; alt = q->alt; pts = alt * 2 + 1; }
    else pts = 0;
    pthread_mutex_unlock(&mtx);
    if (!e && !conhecida) {
      // Unknown: ask, and wait for it before looking further down the list.
      trailerytb_pedir(ids[i]);
      if (!trailerytb_respondeu(ids[i])) { *pronto = 0; return NULL; }
      pthread_mutex_lock(&mtx);
      e = valida(ids[i]);
      if (e) { larg = e->larg; alt = e->alt; pts = alt * 2 + e->hls; }
      pthread_mutex_unlock(&mtx);
      if (!e) continue;   // nothing playable
    }
    if (trailerytb_eh_1080p(larg, alt)) {
      if (e) return trailerytb_url(ids[i]);
      // Known 1080p whose url expired: fetch it again, waiting here.
      trailerytb_pedir(ids[i]);
      if (!trailerytb_respondeu(ids[i])) { *pronto = 0; return NULL; }
      if (trailerytb_1080p(ids[i])) return trailerytb_url(ids[i]);
      pthread_mutex_lock(&mtx);
      e = valida(ids[i]);
      pts = e ? e->alt * 2 + e->hls : 0;
      pthread_mutex_unlock(&mtx);
      if (!e) continue;
    }
    if (pts > melhorPts) { melhorPts = pts; melhor = i; }
  }
  if (melhor < 0 || !reserva) return NULL;
  res = trailerytb_url(ids[melhor]);
  if (!res) {
    trailerytb_pedir(ids[melhor]);
    if (!trailerytb_respondeu(ids[melhor])) { *pronto = 0; return NULL; }
    if (trailerytb_1080p(ids[melhor])) return trailerytb_url(ids[melhor]);   // gained HD since
    res = trailerytb_url(ids[melhor]);
  }
  *reserva = res;
  return NULL;
}

// The first of `ids` (best first) that plays at 1080p or better; NULL with
// *pronto 1 = none of them qualifies (trailerytb_escolher gives the reserve).
const char *trailerytb_primeiro_1080p(const char *const *ids, int n, int *pronto) {
  return trailerytb_escolher(ids, n, pronto, NULL);
}

int trailerytb_respondeu(const char *id) {
  Entrada *e;
  int r;
  if (!trailerytb_id_valido(id)) return 1;
  pthread_mutex_lock(&mtx);
  // While YouTube refuses requests there is nothing to wait for.
  if (agora() < bloqueadoAte) { pthread_mutex_unlock(&mtx); return 1; }
  e = achar(id);
  r = e ? e->respondeu && !e->emVoo : 0;
  pthread_mutex_unlock(&mtx);
  return r;
}

void trailerytb_esquecer_url(const char *url) {
  int i, achou = 0;
  if (!url || !url[0]) return;
  pthread_mutex_lock(&mtx);
  for (i = 0; i < nTab; i++)
    if (tab[i].respondeu && !tab[i].emVoo && !strcmp(tab[i].url, url)) {
      tab[i].valeAte = 0;
      achou = 1;
    }
  pthread_mutex_unlock(&mtx);
  if (achou) {
    printf("[trailer] youtube: url falhou no player, sai do cache\n");
    salvarDisco();
  }
}

// The local server asks for `id`'s reduced playlist (0 = none or expired).
int trailerytb_manifesto(const char *id, char *dst, size_t n) {
  Entrada *e;
  int ok = 0;
  if (!trailerytb_id_valido(id) || !dst || !n) return 0;
  pthread_mutex_lock(&mtx);
  e = achar(id);
  if (e && e->manif && agora() < e->valeAte && strlen(e->manif) < n) {
    snprintf(dst, n, "%s", e->manif);
    ok = 1;
  }
  pthread_mutex_unlock(&mtx);
  return ok;
}

#ifdef NUVIO_TRAILERYTB_TEST
// Tests: an answer as if the lookup had come back, without the network.
void trailerytb_teste_resposta(const char *id, const char *url, int larg, int alt, int hls) {
  Entrada *e;
  pthread_mutex_lock(&mtx);
  e = reservar(id);
  e->emVoo = 0; e->respondeu = 1;
  snprintf(e->url, sizeof e->url, "%s", url ? url : "");
  e->larg = url ? larg : 0; e->alt = url ? alt : 0; e->hls = url && hls;
  e->valeAte = agora() + (url && !hls ? YTB_PROG_TTL_S : 3600);
  if (e->hls) qGravar(id, larg, alt, agora());
  pthread_mutex_unlock(&mtx);
  if (e->hls) salvarDisco();
}
void trailerytb_teste_esquecer(void) {
  int i;
  pthread_mutex_lock(&mtx);
  for (i = 0; i < nTab; i++) free(tab[i].manif);
  memset(tab, 0, sizeof tab); nTab = proxSlot = 0;
  memset(qtab, 0, sizeof qtab); nQ = proxQ = 0;
  pthread_mutex_unlock(&mtx);
}
void trailerytb_teste_expirar_urls(void) {
  int i;
  pthread_mutex_lock(&mtx);
  for (i = 0; i < nTab; i++) tab[i].valeAte = 1;
  pthread_mutex_unlock(&mtx);
}
#endif
