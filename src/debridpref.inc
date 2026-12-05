// The account's TorBox stream preferences, applied as regular Nuvio applies
// them. Port of NuvioTV 1.1.1 DebridStreamPresentation.apply +
// DirectDebridStreamFilter.applyPreferencesWithFacts, one add-on at a time:
//
//   1. With debrid on, a cached debrid source of another service than the
//      preferred one is left out (isInactiveResolverStream).
//   2. The add-on's cached debrid sources (clientResolve type "debrid", known
//      service, isCached true) go through the filters, are sorted by the
//      account's sort criteria (stable, so ties keep the add-on's order) and
//      cut by the limits.
//   3. The add-on's other sources follow, in the add-on's order.
//
// The preferences come from the account's profile settings blob,
// features.debrid_settings (DebridSettingsDataStore): "stream_preferences"
// (gson JSON of DebridStreamPreferences) or, without it, the legacy keys.
// Included by streams.c and by the tests. Needs js.h and debridfatos.h.
#include "debridfatos.h"
#include "js.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>

enum { DR_K_RES, DR_K_QUAL, DR_K_VIS, DR_K_AUD, DR_K_CAN, DR_K_ENC, DR_K_SIZE, DR_K_LANG, DR_K_GROUP, DR_K_N };

typedef struct { int rank[16]; unsigned req, exc; } DrDim;

typedef struct {
  int ativo;            // debrid_enabled
  int servico;          // preferred_resolver_provider_id, DR_SERV_*
  int maxRes, maxPorRes, maxPorQual, minGb, maxGb;
  DrDim res, qual, vis, aud, can, enc, lin;
  char reqGrupo[16][48], excGrupo[16][48];
  int nReqGrupo, nExcGrupo;
  struct { unsigned char chave, asc; } ordem[24];
  int nOrdem;
} DebridPrefs;

static const char *const DRP_RES[] = {"P2160", "P1440", "P1080", "P720", "P576", "P480", "P360", "UNKNOWN", NULL};
static const char *const DRP_QUAL[] = {"BLURAY_REMUX", "BLURAY", "WEB_DL", "WEBRIP", "HDRIP", "HD_RIP", "DVDRIP",
                                       "HDTV", "CAM", "TS", "TC", "SCR", "UNKNOWN", NULL};
static const char *const DRP_VIS[] = {"HDR_DV", "DV_ONLY", "HDR_ONLY", "HDR10_PLUS", "HDR10", "DV", "HDR", "HLG",
                                      "TEN_BIT", "THREE_D", "IMAX", "AI", "SDR", "H_OU", "H_SBS", "UNKNOWN", NULL};
static const char *const DRP_AUD[] = {"ATMOS", "DD_PLUS", "DD", "DTS_X", "DTS_HD_MA", "DTS_HD", "DTS_ES", "DTS",
                                      "TRUEHD", "OPUS", "FLAC", "AAC", "UNKNOWN", NULL};
static const char *const DRP_CAN[] = {"CH_2_0", "CH_5_1", "CH_6_1", "CH_7_1", "UNKNOWN", NULL};
static const char *const DRP_ENC[] = {"AV1", "HEVC", "AVC", "XVID", "DIVX", "UNKNOWN", NULL};
static const char *const DRP_LIN[] = {"EN", "HI", "IT", "ES", "FR", "DE", "PT", "PL", "CS", "LA", "JA", "KO",
                                      "ZH", "HE", "MULTI", "UNKNOWN", NULL};
static const char *const DRP_CHAVE[] = {"RESOLUTION", "QUALITY", "VISUAL_TAG", "AUDIO_TAG", "AUDIO_CHANNEL",
                                        "ENCODE", "SIZE", "LANGUAGE", "RELEASE_GROUP", NULL};
// The "preferred" defaults (defaultOrder). Visual and channel orders differ
// from the enum order; languages have none.
static const signed char DRP_VIS_PADRAO[] = {DR_V_HDR_DV, DR_V_DV_ONLY, DR_V_HDR_ONLY, DR_V_HDR10P, DR_V_HDR10, DR_V_DV,
                                             DR_V_HDR, DR_V_HLG, DR_V_10BIT, DR_V_IMAX, DR_V_SDR, DR_V_3D, DR_V_AI,
                                             DR_V_HOU, DR_V_HSBS, DR_V_UNKNOWN, -1};
static const signed char DRP_CAN_PADRAO[] = {DR_C_71, DR_C_61, DR_C_51, DR_C_20, DR_C_UNKNOWN, -1};

static int drpNome(const char *const *nomes, const char *s) {
  for (int i = 0; nomes[i]; i++) if (!strcmp(nomes[i], s)) return i;
  return -1;
}

// Next element of a JSON array: `p` is just after '[' or after the previous
// element. NULL at ']'. *fim gets the element's end.
static const char *drpElem(const char *p, const char *lim, const char **fim) {
  while (p < lim && (isspace((unsigned char)*p) || *p == ',')) p++;
  if (p >= lim || *p == ']') return NULL;
  const char *q = p;
  if (*q == '"') {
    for (q++; q < lim && *q != '"'; q++) if (*q == '\\' && q + 1 < lim) q++;
    if (q >= lim) return NULL;
    q++;
  } else if (*q == '{' || *q == '[') {
    q = js_fim(q);
    if (!q || q > lim) return NULL;
  } else {
    while (q < lim && *q != ',' && *q != ']') q++;
  }
  *fim = q;
  return p;
}

// List of enum names -> callback per known value. -1: key absent (or null),
// else the number of elements (unknown names count too, as gson's nulls do).
static int drpLista(const char *obj, const char *fimObj, const char *chave, const char *const *nomes,
                    signed char *out, int cap) {
  const char *v = js_valor_raiz_em(obj, fimObj, chave), *f, *e;
  int n = 0, k = 0;
  if (!v || *v != '[') return -1;
  for (const char *p = v + 1; (e = drpElem(p, fimObj, &f)); p = f) {
    char nome[48];
    n++;
    if (*e != '"' || !js_cadeia(e, nome, sizeof nome)) continue;
    int i = drpNome(nomes, nome);
    if (i >= 0 && k < cap) out[k++] = (signed char)i;
  }
  if (k < cap) out[k] = -1;
  return n;
}

static void drpRank(DrDim *d, const signed char *ordem) {
  for (int i = 0; i < 16; i++) d->rank[i] = INT_MAX;
  for (int i = 0; ordem && ordem[i] >= 0; i++) if (d->rank[ordem[i]] == INT_MAX) d->rank[ordem[i]] = i;
}

static void drpRankPadrao(DrDim *d, int n) {
  for (int i = 0; i < 16; i++) d->rank[i] = i < n ? i : INT_MAX;
}

static unsigned drpMascara(const signed char *v) {
  unsigned m = 0;
  for (int i = 0; v[i] >= 0; i++) m |= 1u << v[i];
  return m;
}

// preferredX: absent or empty -> default order. requiredX/excludedX: sets.
static void drpDim(const char *o, const char *f, const char *pref, const char *req, const char *exc,
                   const char *const *nomes, DrDim *d, const signed char *padrao, int nPadrao) {
  signed char v[32];
  if (drpLista(o, f, pref, nomes, v, 31) > 0) drpRank(d, v);
  else if (padrao) drpRank(d, padrao);
  else drpRankPadrao(d, nPadrao);
  d->req = drpLista(o, f, req, nomes, v, 31) > 0 ? drpMascara(v) : 0;
  d->exc = drpLista(o, f, exc, nomes, v, 31) > 0 ? drpMascara(v) : 0;
}

static void drpGrupos(const char *o, const char *f, const char *chave, char out[16][48], int *n) {
  const char *v = js_valor_raiz_em(o, f, chave), *e, *fe;
  *n = 0;
  if (!v || *v != '[') return;
  for (const char *p = v + 1; (e = drpElem(p, f, &fe)) && *n < 16; p = fe) {
    char g[48], *a, *z;
    if (*e != '"' || !js_cadeia(e, g, sizeof g)) continue;
    for (a = g; *a && isspace((unsigned char)*a); a++) {}
    for (z = a + strlen(a); z > a && isspace((unsigned char)z[-1]); z--) {}
    *z = 0;
    if (!*a) continue;
    int dup = 0;
    for (int i = 0; i < *n; i++) if (!strcmp(out[i], a)) dup = 1;
    if (!dup) snprintf(out[(*n)++], 48, "%s", a);
  }
}

static int drpInt(const char *o, const char *f, const char *chave, int padrao) {
  const char *v = js_valor_raiz_em(o, f, chave);
  if (!v || !(isdigit((unsigned char)*v) || *v == '-')) return padrao;
  return atoi(v);
}
static int drpLimitar(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static void drpPadrao(DebridPrefs *p) {
  int ativo = p->ativo, serv = p->servico;
  memset(p, 0, sizeof *p);
  p->ativo = ativo; p->servico = serv;
  drpRankPadrao(&p->res, DR_RES_N); drpRankPadrao(&p->qual, DR_Q_N);
  drpRank(&p->vis, DRP_VIS_PADRAO); drpRankPadrao(&p->aud, DR_A_N);
  drpRank(&p->can, DRP_CAN_PADRAO); drpRankPadrao(&p->enc, DR_E_N);
  drpRankPadrao(&p->lin, 0);
}

// gson DebridStreamPreferences + DebridSettingsDataStore.normalized().
static void drpLerPreferencias(DebridPrefs *p, const char *o) {
  const char *f = js_fim(o);
  if (!f) return;
  int mr = drpInt(o, f, "maxResults", 0);
  p->maxRes = mr <= 0 ? 0 : drpLimitar(mr, 1, 100);
  p->maxPorRes = drpLimitar(drpInt(o, f, "maxPerResolution", 0), 0, 100);
  p->maxPorQual = drpLimitar(drpInt(o, f, "maxPerQuality", 0), 0, 100);
  p->minGb = drpLimitar(drpInt(o, f, "sizeMinGb", 0), 0, 100);
  p->maxGb = drpLimitar(drpInt(o, f, "sizeMaxGb", 0), 0, 100);
  drpDim(o, f, "preferredResolutions", "requiredResolutions", "excludedResolutions", DRP_RES, &p->res, NULL, DR_RES_N);
  drpDim(o, f, "preferredQualities", "requiredQualities", "excludedQualities", DRP_QUAL, &p->qual, NULL, DR_Q_N);
  drpDim(o, f, "preferredVisualTags", "requiredVisualTags", "excludedVisualTags", DRP_VIS, &p->vis, DRP_VIS_PADRAO, 0);
  drpDim(o, f, "preferredAudioTags", "requiredAudioTags", "excludedAudioTags", DRP_AUD, &p->aud, NULL, DR_A_N);
  drpDim(o, f, "preferredAudioChannels", "requiredAudioChannels", "excludedAudioChannels", DRP_CAN, &p->can, DRP_CAN_PADRAO, 0);
  drpDim(o, f, "preferredEncodes", "requiredEncodes", "excludedEncodes", DRP_ENC, &p->enc, NULL, DR_E_N);
  drpDim(o, f, "preferredLanguages", "requiredLanguages", "excludedLanguages", DRP_LIN, &p->lin, NULL, 0);
  drpGrupos(o, f, "requiredReleaseGroups", p->reqGrupo, &p->nReqGrupo);
  drpGrupos(o, f, "excludedReleaseGroups", p->excGrupo, &p->nExcGrupo);
  const char *v = js_valor_raiz_em(o, f, "sortCriteria"), *e, *fe;
  p->nOrdem = 0;
  if (v && *v == '[')
    for (const char *q = v + 1; (e = drpElem(q, f, &fe)); q = fe) {
      if (*e != '{' || p->nOrdem >= (int)(sizeof p->ordem / sizeof *p->ordem)) continue;
      char chave[32] = "RESOLUTION", dir[8] = "DESC";
      js_texto_raiz_em(e, fe, "key", chave, sizeof chave);
      js_texto_raiz_em(e, fe, "direction", dir, sizeof dir);
      int k = drpNome(DRP_CHAVE, chave);
      if (k < 0) continue;
      p->ordem[p->nOrdem].chave = (unsigned char)k;
      p->ordem[p->nOrdem].asc = !strcmp(dir, "ASC");
      p->nOrdem++;
    }
}

// One member of the blob's feature: {"type":..., "value":...}. Its value.
static const char *drpValor(const char *feat, const char *fimFeat, const char *chave, const char **fim) {
  const char *m = js_valor_raiz_em(feat, fimFeat, chave);
  if (!m || *m != '{') return NULL;
  const char *mf = js_fim(m);
  if (!mf) return NULL;
  const char *v = js_valor_raiz_em(m, mf, "value");
  if (!v) return NULL;
  if (fim) *fim = mf;
  return v;
}

static int drpTexto(const char *feat, const char *ff, const char *chave, char *dst, size_t tam) {
  const char *v = drpValor(feat, ff, chave, NULL);
  dst[0] = 0;
  return v && *v == '"' && js_cadeia(v, dst, tam);
}

// The legacy keys (DebridSettingsDataStore.legacyStreamPreferences).
static void drpLegado(DebridPrefs *p, const char *feat, const char *ff) {
  char s[32];
  const char *v = drpValor(feat, ff, "stream_max_results", NULL);
  int mr = v && (isdigit((unsigned char)*v) || *v == '-') ? atoi(v) : 0;
  p->maxRes = mr <= 0 ? 0 : drpLimitar(mr, 1, 100);
  drpTexto(feat, ff, "stream_sort_mode", s, sizeof s);
  if (!strcmp(s, "QUALITY_DESC")) {
    p->ordem[0].chave = DR_K_RES; p->ordem[1].chave = DR_K_QUAL; p->ordem[2].chave = DR_K_SIZE;
    p->nOrdem = 3;
  } else if (!strcmp(s, "SIZE_DESC")) { p->ordem[0].chave = DR_K_SIZE; p->nOrdem = 1; }
  else if (!strcmp(s, "SIZE_ASC")) { p->ordem[0].chave = DR_K_SIZE; p->ordem[0].asc = 1; p->nOrdem = 1; }
  drpTexto(feat, ff, "stream_minimum_quality", s, sizeof s);
  int minimo = !strcmp(s, "P720") ? 720 : !strcmp(s, "P1080") ? 1080 : !strcmp(s, "P2160") ? 2160 : 0;
  static const int alturas[DR_RES_UNKNOWN] = {2160, 1440, 1080, 720, 576, 480, 360};
  for (int i = 0; i < DR_RES_UNKNOWN; i++) if (alturas[i] >= minimo) p->res.req |= 1u << i;
  const unsigned dv = 1u << DR_V_DV | 1u << DR_V_DV_ONLY | 1u << DR_V_HDR_DV;
  const unsigned hdr = 1u << DR_V_HDR | 1u << DR_V_HDR10 | 1u << DR_V_HDR10P | 1u << DR_V_HLG |
                       1u << DR_V_HDR_ONLY | 1u << DR_V_HDR_DV;
  drpTexto(feat, ff, "stream_dolby_vision_filter", s, sizeof s);
  if (!strcmp(s, "EXCLUDE")) p->vis.exc |= dv; else if (!strcmp(s, "ONLY")) p->vis.req |= dv;
  drpTexto(feat, ff, "stream_hdr_filter", s, sizeof s);
  if (!strcmp(s, "EXCLUDE")) p->vis.exc |= hdr; else if (!strcmp(s, "ONLY")) p->vis.req |= hdr;
  drpTexto(feat, ff, "stream_codec_filter", s, sizeof s);
  if (!strcmp(s, "H264")) p->enc.req = 1u << DR_E_AVC;
  else if (!strcmp(s, "HEVC")) p->enc.req = 1u << DR_E_HEVC;
  else if (!strcmp(s, "AV1")) p->enc.req = 1u << DR_E_AV1;
}

// `feat`: the blob's features.debrid_settings object. 1 when debrid is on.
static int debridPrefsLer(DebridPrefs *p, const char *feat) {
  memset(p, 0, sizeof *p);
  if (!feat || *feat != '{') return 0;
  const char *ff = js_fim(feat), *v, *fv;
  if (!ff) return 0;
  v = drpValor(feat, ff, "debrid_enabled", NULL);
  p->ativo = v && !strncmp(v, "true", 4);
  char serv[32];
  if (drpTexto(feat, ff, "preferred_resolver_provider_id", serv, sizeof serv)) p->servico = drServico(serv);
  drpPadrao(p);
  v = drpValor(feat, ff, "stream_preferences", &fv);
  int lido = 0;
  if (v && *v == '"') {
    size_t cap = (size_t)(fv - v) + 1;
    char *json = malloc(cap);
    if (json && js_cadeia(v, json, cap)) {
      const char *o = json;
      while (isspace((unsigned char)*o)) o++;
      if (*o == '{' && js_fim(o)) { drpLerPreferencias(p, o); lido = 1; }
    }
    free(json);
  }
  if (!lido) drpLegado(p, feat, ff);
  return p->ativo;
}

static int drpRankAny(const DrDim *d, unsigned m) {
  int r = INT_MAX;
  for (int i = 0; i < 16; i++) if ((m & (1u << i)) && d->rank[i] < r) r = d->rank[i];
  return r;
}

static int drpGrupoEm(const char *g, char l[16][48], int n) {
  for (int i = 0; i < n; i++) if (!strcasecmp(g, l[i])) return 1;
  return 0;
}

static int drpPassa(const DebridPrefs *p, const DebridFatos *f) {
  if (p->res.req && !(p->res.req & (1u << f->res))) return 0;
  if (p->res.exc & (1u << f->res)) return 0;
  if (p->qual.req && !(p->qual.req & (1u << f->qual))) return 0;
  if (p->qual.exc & (1u << f->qual)) return 0;
  if (p->vis.req && !(p->vis.req & f->visual)) return 0;
  if (p->vis.exc & f->visual) return 0;
  if (p->aud.req && !(p->aud.req & f->audio)) return 0;
  if (p->aud.exc & f->audio) return 0;
  if (p->can.req && !(p->can.req & f->canais)) return 0;
  if (p->can.exc & f->canais) return 0;
  if (p->enc.req && !(p->enc.req & (1u << f->enc))) return 0;
  if (p->enc.exc & (1u << f->enc)) return 0;
  if (p->lin.req && !(p->lin.req & f->linguas)) return 0;
  if (f->linguas && !(f->linguas & ~p->lin.exc)) return 0;
  if (p->nReqGrupo && !drpGrupoEm(f->grupo, (char (*)[48])p->reqGrupo, p->nReqGrupo)) return 0;
  if (p->nExcGrupo && drpGrupoEm(f->grupo, (char (*)[48])p->excGrupo, p->nExcGrupo)) return 0;
  if (p->minGb > 0 && f->tamanho >= 0 && f->tamanho < (long long)p->minGb * 1000000000LL) return 0;
  if (p->maxGb > 0 && f->tamanho >= 0 && f->tamanho > (long long)p->maxGb * 1000000000LL) return 0;
  return 1;
}

static int drpCmpInt(int a, int b) { return a < b ? -1 : a > b; }

static int drpComparar(const DebridPrefs *p, const DebridFatos *a, const DebridFatos *b) {
  for (int i = 0; i < p->nOrdem; i++) {
    int asc = p->ordem[i].asc, c = 0;
    // NuvioTV: rank keys compare * -direction (DESC = best rank first);
    // SIZE compares * direction (DESC = biggest first).
    int sinal = asc ? -1 : 1;
    switch (p->ordem[i].chave) {
      case DR_K_RES: c = drpCmpInt(p->res.rank[a->res], p->res.rank[b->res]) * sinal; break;
      case DR_K_QUAL: c = drpCmpInt(p->qual.rank[a->qual], p->qual.rank[b->qual]) * sinal; break;
      case DR_K_VIS: c = drpCmpInt(drpRankAny(&p->vis, a->visual), drpRankAny(&p->vis, b->visual)) * sinal; break;
      case DR_K_AUD: c = drpCmpInt(drpRankAny(&p->aud, a->audio), drpRankAny(&p->aud, b->audio)) * sinal; break;
      case DR_K_CAN: c = drpCmpInt(drpRankAny(&p->can, a->canais), drpRankAny(&p->can, b->canais)) * sinal; break;
      case DR_K_ENC: c = drpCmpInt(p->enc.rank[a->enc], p->enc.rank[b->enc]) * sinal; break;
      case DR_K_SIZE: {
        long long x = a->tamanho < 0 ? 0 : a->tamanho, y = b->tamanho < 0 ? 0 : b->tamanho;
        c = (x < y ? -1 : x > y) * (asc ? 1 : -1);
        break;
      }
      case DR_K_LANG: {
        int x = a->linguas ? drpRankAny(&p->lin, a->linguas) : INT_MAX;
        int y = b->linguas ? drpRankAny(&p->lin, b->linguas) : INT_MAX;
        c = drpCmpInt(x, y) * sinal;
        break;
      }
      case DR_K_GROUP: c = strcasecmp(a->grupo, b->grupo); c = c < 0 ? -1 : c > 0; break;
    }
    if (c) return c;
  }
  return 0;
}

// Reorders one add-on's sources in place, as NuvioTV presents them. Returns
// the new count (sources the preferences leave out are dropped). `fatos(i)` is
// the facts of v[i]. Generic over the element so the tests can use plain
// structs; streams.c passes Stream with its `dr` member.
#define DEBRID_PREFS_APLICAR(NOME, TIPO, FATOS)                                                   \
  static int NOME(const DebridPrefs *p, TIPO *v, int n, int *tirados) {                          \
    int *idx = malloc(sizeof(int) * (size_t)(n ? n : 1)), nd = 0, ok = 0;                        \
    TIPO *copia = malloc(sizeof(TIPO) * (size_t)(n ? n : 1));                                    \
    if (tirados) *tirados = 0;                                                                   \
    if (!idx || !copia || !p->ativo) { free(idx); free(copia); return n; }                       \
    for (int i = 0; i < n; i++) {                                                                \
      const DebridFatos *f = FATOS(&v[i]);                                                       \
      if (!f->gerido) continue;                                                                  \
      ok = 1;                                                                                    \
      if (p->servico && f->servico != p->servico) continue;                                      \
      if (drpPassa(p, f)) idx[nd++] = i;                                                         \
    }                                                                                            \
    if (!ok) { free(idx); free(copia); return n; }                                               \
    for (int i = 1; i < nd; i++) {                                                               \
      int x = idx[i], j = i;                                                                     \
      while (j > 0 && drpComparar(p, FATOS(&v[idx[j - 1]]), FATOS(&v[x])) > 0) {                 \
        idx[j] = idx[j - 1]; j--;                                                                \
      }                                                                                          \
      idx[j] = x;                                                                                \
    }                                                                                            \
    int porRes[DR_RES_N] = {0}, porQual[DR_Q_N] = {0}, k = 0;                                    \
    for (int i = 0; i < nd; i++) {                                                               \
      const DebridFatos *f = FATOS(&v[idx[i]]);                                                  \
      if (p->maxRes > 0 && k >= p->maxRes) break;                                                \
      if (p->maxPorRes > 0 && porRes[f->res] >= p->maxPorRes) continue;                          \
      if (p->maxPorQual > 0 && porQual[f->qual] >= p->maxPorQual) continue;                      \
      porRes[f->res]++; porQual[f->qual]++;                                                      \
      copia[k++] = v[idx[i]];                                                                    \
    }                                                                                            \
    for (int i = 0; i < n; i++)                                                                  \
      if (!FATOS(&v[i])->gerido) copia[k++] = v[i];                                              \
    if (tirados) *tirados = n - k;                                                               \
    memcpy(v, copia, sizeof(TIPO) * (size_t)k);                                                  \
    free(idx); free(copia);                                                                      \
    return k;                                                                                    \
  }
