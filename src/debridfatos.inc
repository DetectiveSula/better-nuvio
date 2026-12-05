// Port of NuvioTV 1.1.1 DirectDebridStreamFilter.streamFacts (and
// StreamTextSizeParser) for one source. Included by stream_parse.c, which
// fills DebridTextos from the add-on's JSON, and by the tests.
//
// Every rule here is NuvioTV's, regex for regex, so the account's TorBox
// preferences sort the same sources into the same order on both apps:
//   token(t)      (^|[^a-z0-9])t([^a-z0-9]|$)   on lowercased text
//   contains(t)   plain substring
// Texts are lowercased byte by byte (ASCII); other bytes are never [a-z0-9],
// as in Kotlin's lowercase() + [^a-z0-9].
#include "debridfatos.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdio.h>

#define DR_LISTA_MAX 12

typedef struct {
  // Stream.name, title, description, quality, clientResolve.torrentName,
  // clientResolve.filename, raw.torrentName, raw.filename (NULL = absent).
  const char *textos[8];
  // clientResolve.stream.raw.parsed
  const char *pRes, *pQual, *pCodec, *pGrupo, *pTitulo;
  const char *pHdr[DR_LISTA_MAX], *pAudio[DR_LISTA_MAX], *pCanais[DR_LISTA_MAX], *pLinguas[DR_LISTA_MAX];
  int nHdr, nAudio, nCanais, nLinguas;
  int temHdr, temAudio; // the list exists (joinToString gives "" for an empty one)
  const char *crTitulo;  // clientResolve.title
  const char *crTipo, *crServico;
  int crEmCache;         // clientResolve.isCached == true
  long long tamanho;     // raw.size ?: behaviorHints.videoSize; -1 absent
} DebridTextos;

static int drAn(unsigned char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); }

static char *drMinusc(const char *s) {
  size_t n = s ? strlen(s) : 0;
  char *o = malloc(n + 1);
  if (!o) return NULL;
  for (size_t i = 0; i < n; i++) o[i] = (char)tolower((unsigned char)s[i]);
  o[n] = 0;
  return o;
}

static int drToken(const char *t, const char *tok) {
  size_t n = strlen(tok);
  if (!t || !n) return 0;
  for (const char *p = strstr(t, tok); p; p = strstr(p + 1, tok)) {
    if (p > t && drAn((unsigned char)p[-1])) continue;
    if (drAn((unsigned char)p[n])) continue;
    return 1;
  }
  return 0;
}
static int drContem(const char *t, const char *s) { return t && strstr(t, s) != NULL; }

// Joins NULL-skipping parts with ' ', lowercased: Kotlin's
// listOfNotNull(...).joinToString(" ").lowercase().
static char *drJuntar(const char *const *partes, int n) {
  size_t tam = 1;
  for (int i = 0; i < n; i++) if (partes[i]) tam += strlen(partes[i]) + 1;
  char *o = malloc(tam), *w = o;
  if (!o) return NULL;
  int primeiro = 1;
  for (int i = 0; i < n; i++) {
    if (!partes[i]) continue;
    if (!primeiro) *w++ = ' ';
    primeiro = 0;
    for (const char *s = partes[i]; *s; s++) *w++ = (char)tolower((unsigned char)*s);
  }
  *w = 0;
  return o;
}

static const char *const DR_RES_TOKENS[DR_RES_UNKNOWN][5] = {
  {"2160p", "2160", "4k", "uhd", NULL}, {"1440p", "1440", "2k", NULL}, {"1080p", "1080", "fhd", NULL},
  {"720p", "720", "hd", NULL}, {"576p", "576", NULL}, {"480p", "480", "sd", NULL}, {"360p", "360", NULL}};

static int drResolucao(const char *v) {
  if (!v) return -1;
  char *t = drMinusc(v);
  int r = -1;
  if (!t) return -1;
  for (int k = 0; k < DR_RES_UNKNOWN && r < 0; k++)
    for (int j = 0; DR_RES_TOKENS[k][j]; j++) if (drToken(t, DR_RES_TOKENS[k][j])) { r = k; break; }
  free(t);
  return r;
}

static int drQualidade(const char *t) {
  if (drContem(t, "remux")) return DR_Q_REMUX;
  if (drContem(t, "blu-ray") || drContem(t, "bluray") || drContem(t, "bdrip") || drContem(t, "brrip")) return DR_Q_BLURAY;
  if (drContem(t, "web-dl") || drContem(t, "webdl")) return DR_Q_WEBDL;
  if (drContem(t, "webrip") || drContem(t, "web-rip")) return DR_Q_WEBRIP;
  if (drContem(t, "hdrip")) return DR_Q_HDRIP;
  if (drContem(t, "hd-rip") || drContem(t, "hcrip")) return DR_Q_HCHDRIP;
  if (drContem(t, "dvdrip")) return DR_Q_DVDRIP;
  if (drContem(t, "hdtv")) return DR_Q_HDTV;
  if (drToken(t, "cam")) return DR_Q_CAM;
  if (drToken(t, "ts")) return DR_Q_TS;
  if (drToken(t, "tc")) return DR_Q_TC;
  if (drToken(t, "scr")) return DR_Q_SCR;
  return DR_Q_UNKNOWN;
}

// isDolbyVisionToken / isHdrToken: the parsed value with the separators taken out.
static int drNormalIgual(const char *v, int mais, const char *const *alvos) {
  char b[64];
  size_t k = 0;
  for (; v && *v && k + 1 < sizeof b; v++) {
    unsigned char c = (unsigned char)tolower((unsigned char)*v);
    if (drAn(c) || (mais && c == '+')) b[k++] = (char)c;
  }
  b[k] = 0;
  for (int i = 0; alvos[i]; i++) if (!strcmp(b, alvos[i])) return 1;
  return 0;
}

static unsigned short drVisual(const DebridTextos *e, const char *busca) {
  static const char *const dvs[] = {"dv", "dovi", "dolbyvision", NULL};
  static const char *const hdrs[] = {"hdr", "hdr10", "hdr10+", "hdr10plus", "hlg", NULL};
  const char *partes[DR_LISTA_MAX + 1];
  int n = 0, dv = 0, hdr = 0;
  for (int i = 0; i < e->nHdr; i++) {
    partes[n++] = e->pHdr[i];
    dv |= drNormalIgual(e->pHdr[i], 0, dvs);
    hdr |= drNormalIgual(e->pHdr[i], 1, hdrs);
  }
  partes[n++] = busca;
  dv |= drToken(busca, "dv") || drToken(busca, "dovi") || drToken(busca, "dolbyvision") ||
        drToken(busca, "dolby vision") || drToken(busca, "dolby.vision") ||
        drToken(busca, "dolby_vision") || drToken(busca, "dolby-vision");
  // hdr10+ needs no token of its own: "hdr10" already ends before the '+'.
  hdr |= drToken(busca, "hdr") || drToken(busca, "hdr10") || drToken(busca, "hdr10plus") || drToken(busca, "hlg");
  char *t = drJuntar(partes, n);
  unsigned m = 0;
  if (!t) return 1u << DR_V_UNKNOWN;
  if (dv && hdr) m |= 1u << DR_V_HDR_DV;
  if (dv && !hdr) m |= 1u << DR_V_DV_ONLY;
  if (hdr && !dv) m |= 1u << DR_V_HDR_ONLY;
  if (drContem(t, "hdr10+") || drContem(t, "hdr10plus")) m |= 1u << DR_V_HDR10P;
  if (drContem(t, "hdr10")) m |= 1u << DR_V_HDR10;
  if (dv) m |= 1u << DR_V_DV;
  if (hdr) m |= 1u << DR_V_HDR;
  if (drToken(t, "hlg")) m |= 1u << DR_V_HLG;
  if (drContem(t, "10bit") || drContem(t, "10 bit")) m |= 1u << DR_V_10BIT;
  if (drToken(t, "3d")) m |= 1u << DR_V_3D;
  if (drToken(t, "imax")) m |= 1u << DR_V_IMAX;
  if (drToken(t, "ai")) m |= 1u << DR_V_AI;
  if (drToken(t, "sdr")) m |= 1u << DR_V_SDR;
  if (drContem(t, "h-ou")) m |= 1u << DR_V_HOU;
  if (drContem(t, "h-sbs")) m |= 1u << DR_V_HSBS;
  free(t);
  return (unsigned short)(m ? m : 1u << DR_V_UNKNOWN);
}

static unsigned short drAudio(const DebridTextos *e, const char *busca) {
  const char *partes[DR_LISTA_MAX + 1];
  int n = 0;
  for (int i = 0; i < e->nAudio; i++) partes[n++] = e->pAudio[i];
  partes[n++] = busca;
  char *t = drJuntar(partes, n);
  unsigned m = 0;
  if (!t) return 1u << DR_A_UNKNOWN;
  if (drToken(t, "atmos")) m |= 1u << DR_A_ATMOS;
  if (drContem(t, "dd+") || drContem(t, "ddp") || drContem(t, "dolby digital plus")) m |= 1u << DR_A_DDP;
  if (drToken(t, "dd") || drContem(t, "ac3") || drContem(t, "dolby digital")) m |= 1u << DR_A_DD;
  if (drContem(t, "dts:x") || drContem(t, "dtsx")) m |= 1u << DR_A_DTSX;
  if (drContem(t, "dts-hd ma") || drContem(t, "dtshd ma")) m |= 1u << DR_A_DTSHDMA;
  if (drContem(t, "dts-hd") || drContem(t, "dtshd")) m |= 1u << DR_A_DTSHD;
  if (drContem(t, "dts-es") || drContem(t, "dtses")) m |= 1u << DR_A_DTSES;
  if (drToken(t, "dts")) m |= 1u << DR_A_DTS;
  if (drContem(t, "truehd") || drContem(t, "true hd")) m |= 1u << DR_A_TRUEHD;
  if (drToken(t, "opus")) m |= 1u << DR_A_OPUS;
  if (drToken(t, "flac")) m |= 1u << DR_A_FLAC;
  if (drToken(t, "aac")) m |= 1u << DR_A_AAC;
  free(t);
  return (unsigned short)(m ? m : 1u << DR_A_UNKNOWN);
}

static unsigned char drCanais(const DebridTextos *e, const char *busca) {
  const char *partes[DR_LISTA_MAX + 1];
  int n = 0;
  for (int i = 0; i < e->nCanais; i++) partes[n++] = e->pCanais[i];
  partes[n++] = busca;
  char *t = drJuntar(partes, n);
  unsigned m = 0;
  if (!t) return 1u << DR_C_UNKNOWN;
  if (drToken(t, "7.1")) m |= 1u << DR_C_71;
  if (drToken(t, "6.1")) m |= 1u << DR_C_61;
  if (drToken(t, "5.1") || drToken(t, "6ch")) m |= 1u << DR_C_51;
  if (drToken(t, "2.0")) m |= 1u << DR_C_20;
  free(t);
  return (unsigned char)(m ? m : 1u << DR_C_UNKNOWN);
}

static int drEncode(const char *t) {
  if (drToken(t, "av1")) return DR_E_AV1;
  if (drToken(t, "hevc") || drToken(t, "h265") || drToken(t, "x265")) return DR_E_HEVC;
  if (drToken(t, "avc") || drToken(t, "h264") || drToken(t, "x264")) return DR_E_AVC;
  if (drToken(t, "xvid")) return DR_E_XVID;
  if (drToken(t, "divx")) return DR_E_DIVX;
  return DR_E_UNKNOWN;
}

static const char *const DR_LINGUA_CODIGO[DR_L_N] = {
  "en", "hi", "it", "es", "fr", "de", "pt", "pl", "cs", "la", "ja", "ko", "zh", "he", "multi", "unknown"};
static const char *const DR_LINGUA_NOME[DR_L_N] = {
  "english", "hindi", "italian", "spanish", "french", "german", "portuguese", "polish", "czech",
  "latino", "japanese", "korean", "chinese", "hebrew", "multi", "unknown"};
static const char *const DR_LINGUA_ALIAS[DR_L_N][6] = {
  {"eng", "english", NULL}, {"hin", "hindi", NULL}, {"ita", "italian", "italiano", NULL},
  {"spa", "esp", "spanish", "espanol", "castellano", NULL}, {"fre", "french", "truefrench", NULL},
  {"ger", "deu", "german", "deutsch", NULL}, {"portuguese", "portugues", NULL}, {"pol", "polish", NULL},
  {"cze", "czech", NULL}, {"latino", NULL}, {"jpn", "japanese", NULL}, {"kor", "korean", NULL},
  {"chinese", NULL}, {"heb", "hebrew", NULL}, {NULL}, {NULL}};

static int drLinguaDe(const char *v) {
  char *t = drMinusc(v), *a, *z;
  int r = -1;
  if (!t) return -1;
  for (a = t; *a && isspace((unsigned char)*a); a++) {}
  for (z = a + strlen(a); z > a && isspace((unsigned char)z[-1]); z--) {}
  *z = 0;
  for (int l = 0; l < DR_L_N && r < 0; l++) {
    if (!strcmp(a, DR_LINGUA_CODIGO[l]) || !strcmp(a, DR_LINGUA_NOME[l])) r = l;
    for (int j = 0; r < 0 && DR_LINGUA_ALIAS[l][j]; j++) if (!strcmp(a, DR_LINGUA_ALIAS[l][j])) r = l;
  }
  free(t);
  return r;
}

// titleRegex: the title's words joined by [^a-z0-9]+, after ^ or a non-alnum,
// before a non-alnum or the end. replaceFirst(" ") on `t`, in place.
typedef struct { char palavras[24][48]; int n; int compr; } DrTituloRe;

static void drTituloMontar(DrTituloRe *re, const char *titulo) {
  re->n = 0; re->compr = 0;
  char *t = drMinusc(titulo);
  if (!t) return;
  for (char *p = t; *p && re->n < 24;) {
    while (*p && !drAn((unsigned char)*p)) p++;
    size_t k = 0;
    while (drAn((unsigned char)*p)) { if (k + 1 < sizeof re->palavras[0]) re->palavras[re->n][k++] = *p; p++; }
    if (k) { re->palavras[re->n][k] = 0; re->n++; }
  }
  free(t);
  // Pattern length, for NuvioTV's sortedByDescending { pattern.length }.
  for (int i = 0; i < re->n; i++) re->compr += (int)strlen(re->palavras[i]) + (i ? 10 : 0);
}

static int drTituloCasa(const DrTituloRe *re, const char *t, size_t ini, size_t *fim) {
  size_t p = ini;
  for (int i = 0; i < re->n; i++) {
    if (i) {
      size_t q = p;
      while (t[q] && !drAn((unsigned char)t[q])) q++;
      if (q == p) return 0;
      p = q;
    }
    size_t n = strlen(re->palavras[i]);
    if (strncmp(t + p, re->palavras[i], n)) return 0;
    p += n;
  }
  if (drAn((unsigned char)t[p])) return 0;
  *fim = p;
  return 1;
}

static void drTituloTirar(const DrTituloRe *re, char *t) {
  if (!re->n) return;
  for (size_t i = 0;; i++) {
    size_t fim, de = i;
    int ok = (i == 0 && drTituloCasa(re, t, 0, &fim)) ||
             (t[i] && !drAn((unsigned char)t[i]) && drTituloCasa(re, t, i + 1, &fim));
    if (ok) {
      // The match (with its leading separator, when there is one) becomes " ".
      memmove(t + de + 1, t + fim, strlen(t + fim) + 1);
      t[de] = ' ';
      return;
    }
    if (!t[i]) return;
  }
}

static unsigned short drLinguas(const DebridTextos *e) {
  unsigned m = 0;
  for (int i = 0; i < e->nLinguas; i++) {
    int l = drLinguaDe(e->pLinguas[i]);
    if (l >= 0) m |= 1u << l;
  }
  if (m) return (unsigned short)m;
  DrTituloRe re[2];
  int nre = 0;
  const char *titulos[2] = {e->pTitulo, e->crTitulo};
  for (int k = 0; k < 2; k++) {
    if (!titulos[k]) continue;
    drTituloMontar(&re[nre], titulos[k]);
    if (!re[nre].n) continue;
    int dup = 0;
    for (int j = 0; j < nre; j++)
      if (re[j].n == re[nre].n && !memcmp(re[j].palavras, re[nre].palavras, sizeof re[0].palavras[0] * (size_t)re[nre].n)) dup = 1;
    if (!dup) nre++;
  }
  if (nre == 2 && re[1].compr > re[0].compr) { DrTituloRe x = re[0]; re[0] = re[1]; re[1] = x; }
  for (int k = 0; k < 8; k++) {
    if (!e->textos[k]) continue;
    char *t = drMinusc(e->textos[k]);
    if (!t) continue;
    for (int j = 0; j < nre; j++) drTituloTirar(&re[j], t);
    for (int l = 0; l < DR_L_N; l++) {
      if (m & (1u << l)) continue;
      if (drToken(t, DR_LINGUA_CODIGO[l])) { m |= 1u << l; continue; }
      for (int j = 0; DR_LINGUA_ALIAS[l][j]; j++) if (drToken(t, DR_LINGUA_ALIAS[l][j])) { m |= 1u << l; break; }
    }
    free(t);
  }
  return (unsigned short)m;
}

// releaseGroupRegex -([a-z0-9][a-z0-9._]{1,24})($|\.) on the lowercased search text.
static void drGrupoDoTexto(const char *t, char *dst, size_t tam) {
  dst[0] = 0;
  for (const char *p = strchr(t, '-'); p; p = strchr(p + 1, '-')) {
    if (!drAn((unsigned char)p[1])) continue;
    int max = 0;
    while (max < 24 && (drAn((unsigned char)p[2 + max]) || p[2 + max] == '.' || p[2 + max] == '_')) max++;
    for (int k = max; k >= 1; k--) {
      char c = p[2 + k];
      if (c == 0 || c == '.') {
        snprintf(dst, tam, "%.*s", k + 1, p + 1);
        return;
      }
    }
  }
}

// StreamTextSizeParser.sizeBytesFromText: (\d+(?:[.,]\d+)?)\s*(TB|GB|MB|KB)\b
static long long drTamanhoTexto(const char *s) {
  if (!s) return -1;
  for (const char *p = s; *p; p++) {
    if (!isdigit((unsigned char)*p)) continue;
    const char *q = p;
    char num[48];
    size_t k = 0;
    while (isdigit((unsigned char)*q)) { if (k + 1 < sizeof num) num[k++] = *q; q++; }
    if ((*q == '.' || *q == ',') && isdigit((unsigned char)q[1])) {
      if (k + 1 < sizeof num) num[k++] = '.';
      q++;
      while (isdigit((unsigned char)*q)) { if (k + 1 < sizeof num) num[k++] = *q; q++; }
    }
    num[k] = 0;
    while (*q == ' ' || *q == '\t' || *q == '\n' || *q == '\r' || *q == '\f' || *q == '\v') q++;
    char u0 = (char)toupper((unsigned char)q[0]), u1 = (char)toupper((unsigned char)q[1]);
    if (u1 != 'B' || !strchr("TGMK", u0) || !u0) continue;
    unsigned char depois = (unsigned char)q[2];
    if (isalnum(depois) || depois == '_') continue;
    double v = strtod(num, NULL), mult = u0 == 'T' ? 1099511627776.0 : u0 == 'G' ? 1073741824.0 : u0 == 'M' ? 1048576.0 : 1024.0;
    long long b = (long long)(v * mult);
    return b > 0 ? b : -1;
  }
  return -1;
}

static void debridFatosCalcular(DebridFatos *f, const DebridTextos *e) {
  memset(f, 0, sizeof *f);
  f->servico = (unsigned char)drServico(e->crServico);
  f->gerido = e->crTipo && !strcasecmp(e->crTipo, "debrid") && f->servico && e->crEmCache;
  char hdrJ[512] = "", audJ[512] = "";
  for (int i = 0; i < e->nHdr; i++) snprintf(hdrJ + strlen(hdrJ), sizeof hdrJ - strlen(hdrJ), "%s%s", i ? " " : "", e->pHdr[i]);
  for (int i = 0; i < e->nAudio; i++) snprintf(audJ + strlen(audJ), sizeof audJ - strlen(audJ), "%s%s", i ? " " : "", e->pAudio[i]);
  const char *partes[13];
  int n = 0;
  for (int i = 0; i < 8; i++) if (e->textos[i]) partes[n++] = e->textos[i];
  partes[n++] = e->pRes; partes[n++] = e->pQual; partes[n++] = e->pCodec;
  partes[n++] = e->temHdr ? hdrJ : NULL; partes[n++] = e->temAudio ? audJ : NULL;
  char *busca = drJuntar(partes, n);
  if (!busca) { f->res = DR_RES_UNKNOWN; f->qual = DR_Q_UNKNOWN; f->enc = DR_E_UNKNOWN; f->tamanho = -1; return; }
  int r = drResolucao(e->pRes);
  if (r < 0) r = drResolucao(e->pQual);
  if (r < 0) r = drResolucao(e->textos[3]);
  if (r < 0) r = drResolucao(busca);
  f->res = (unsigned char)(r < 0 ? DR_RES_UNKNOWN : r);
  { const char *q[2] = {e->pQual, busca}; char *t = drJuntar(q, 2); f->qual = (unsigned char)(t ? drQualidade(t) : DR_Q_UNKNOWN); free(t); }
  f->visual = drVisual(e, busca);
  f->audio = drAudio(e, busca);
  f->canais = drCanais(e, busca);
  { const char *q[2] = {e->pCodec, busca}; char *t = drJuntar(q, 2); f->enc = (unsigned char)(t ? drEncode(t) : DR_E_UNKNOWN); free(t); }
  f->linguas = drLinguas(e);
  int grupoParsed = 0;
  if (e->pGrupo) for (const char *g = e->pGrupo; *g; g++) if (!isspace((unsigned char)*g)) { grupoParsed = 1; break; }
  if (grupoParsed) snprintf(f->grupo, sizeof f->grupo, "%s", e->pGrupo);
  else drGrupoDoTexto(busca, f->grupo, sizeof f->grupo);
  free(busca);
  f->tamanho = e->tamanho > 0 ? e->tamanho : -1;
  if (f->tamanho < 0) f->tamanho = drTamanhoTexto(e->textos[2]);
  if (f->tamanho < 0) f->tamanho = drTamanhoTexto(e->textos[1]);
  if (f->tamanho < 0) f->tamanho = drTamanhoTexto(e->textos[0]);
}
