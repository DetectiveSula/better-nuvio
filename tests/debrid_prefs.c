// The account's TorBox stream preferences sort and filter like regular Nuvio.
//
// Same fixtures and the same expected sizes as NuvioTV 1.1.1's
// DirectDebridStreamFilterTest (the Oppenheimer and Megamind TorBox
// responses), parsed by Nuvio+'s own stream parser and run through
// debridpref.inc with the preferences as the account blob carries them.
#include "streams.h"
#include "../src/debridpref.inc"
#include "../src/debridfatos.inc"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const DebridFatos *fatos(const Stream *s) { return &s->dr; }
DEBRID_PREFS_APLICAR(aplicar, Stream, fatos)

static int falhas;
static Stream *base;
static int nBase;

static char *ler(const char *caminho) {
  FILE *f = fopen(caminho, "rb");
  assert(f);
  fseek(f, 0, SEEK_END);
  long n = ftell(f);
  fseek(f, 0, SEEK_SET);
  char *b = malloc((size_t)n + 1);
  assert(b && fread(b, 1, (size_t)n, f) == (size_t)n);
  b[n] = 0;
  fclose(f);
  return b;
}

// The blob's features.debrid_settings with `prefs` as stream_preferences.
static char *feature(const char *prefs, const char *extra) {
  static char out[8192];
  char esc[4096];
  size_t k = 0;
  for (const char *p = prefs; *p && k + 2 < sizeof esc; p++) {
    if (*p == '"' || *p == '\\') esc[k++] = '\\';
    esc[k++] = *p;
  }
  esc[k] = 0;
  snprintf(out, sizeof out,
           "{\"debrid_enabled\":{\"type\":\"boolean\",\"value\":true}%s%s%s%s%s}",
           prefs[0] ? ",\"stream_preferences\":{\"type\":\"string\",\"value\":\"" : "", prefs[0] ? esc : "",
           prefs[0] ? "\"}" : "", extra && *extra ? "," : "", extra ? extra : "");
  return out;
}

static void confere(const char *nome, const char *feat, const long long *esperado, int nEsperado, int ordenado) {
  DebridPrefs p;
  Stream *v = malloc(sizeof(Stream) * (size_t)nBase);
  memcpy(v, base, sizeof(Stream) * (size_t)nBase);
  assert(debridPrefsLer(&p, feat));
  int n = aplicar(&p, v, nBase, NULL);
  int ok = n == nEsperado;
  for (int i = 0; ok && ordenado && i < n; i++) ok = v[i].dr.tamanho == esperado[i];
  for (int i = 0; ok && !ordenado && esperado && i < nEsperado; i++) {
    int achou = 0;
    for (int j = 0; j < n; j++) achou |= v[j].dr.tamanho == esperado[i];
    ok = achou;
  }
  if (!ok) {
    falhas++;
    printf("FALHOU %s: %d fonte(s):", nome, n);
    for (int i = 0; i < n; i++) printf(" %lld", v[i].dr.tamanho);
    printf("\n");
  } else printf("ok %s\n", nome);
  free(v);
}

static void conta(const char *nome, const char *feat, int nEsperado) { confere(nome, feat, NULL, nEsperado, 0); }

#define L(...) ((const long long[]){__VA_ARGS__}), (int)(sizeof((const long long[]){__VA_ARGS__}) / sizeof(long long))

static void carregar(const char *arquivo) {
  free(base);
  char *json = ler(arquivo);
  nBase = stream_extrair(json, "TB", &base);
  free(json);
}

// NuvioTV's test stream(): name "Stream", title "Title", resolve() texts.
static unsigned linguas(const char *descricao, const char *crTitulo, const char *pTitulo,
                        const char *const *pLinguas, int nL) {
  DebridTextos t;
  DebridFatos f;
  memset(&t, 0, sizeof t);
  t.textos[0] = "Stream"; t.textos[1] = "Title"; t.textos[2] = descricao;
  t.textos[4] = "Torrent"; t.textos[5] = "video   .mkv"; t.textos[6] = "Torrent  "; t.textos[7] = "video   .mkv";
  t.crTitulo = crTitulo ? crTitulo : "Title"; t.pTitulo = pTitulo;
  t.crTipo = "debrid"; t.crServico = "torbox"; t.crEmCache = 1; t.tamanho = -1;
  for (int i = 0; i < nL; i++) t.pLinguas[i] = pLinguas[i];
  t.nLinguas = nL;
  debridFatosCalcular(&f, &t);
  return f.linguas;
}
#define B(l) (1u << DR_L_##l)
static void lingua(const char *nome, unsigned obtido, unsigned esperado) {
  if (obtido != esperado) { falhas++; printf("FALHOU %s: %#x != %#x\n", nome, obtido, esperado); }
  else printf("ok %s\n", nome);
}

int main(void) {
  lingua("ITA.ENG", linguas("Movie.2023.1080p.WEB-DL.ITA.ENG.x264-GRP.mkv", NULL, NULL, NULL, 0), B(EN) | B(IT));
  lingua("TRUEFRENCH", linguas("Movie.2023.TRUEFRENCH.1080p.WEB-DL.x265-GRP.mkv", NULL, NULL, NULL, 0), B(FR));
  lingua("FRENCH", linguas("Movie.2023.FRENCH.1080p.WEB-DL.x265-GRP.mkv", NULL, NULL, NULL, 0), B(FR));
  lingua("German", linguas("Movie.2023.German.DL.1080p.BluRay.x264-GRP.mkv", NULL, NULL, NULL, 0), B(DE));
  lingua("Castellano", linguas("Movie (2023) [BluRay][Castellano].mkv", NULL, NULL, NULL, 0), B(ES));
  lingua("MULTI", linguas("Movie.2023.MULTI.1080p.BluRay.x264-GRP.mkv", NULL, NULL, NULL, 0), B(MULTI));
  lingua("Por.Siempre", linguas("Por.Siempre.2023.1080p.WEB-DL.x264-GRP.mkv", NULL, NULL, NULL, 0), 0);
  lingua("none", linguas("Movie.2023.1080p.WEB-DL.x264-GRP.mkv", NULL, NULL, NULL, 0), 0);
  { const char *const l[] = {"ita", "Eng", "klingon"};
    lingua("parsed words", linguas("Description", NULL, NULL, l, 3), B(IT) | B(EN)); }
  lingua("French Dispatch", linguas("The.French.Dispatch.2021.1080p.BluRay.x264-GRP.mkv", "The French Dispatch", NULL, NULL, 0), 0);
  lingua("Italian Job ENG", linguas("The.Italian.Job.2003.1080p.BluRay.ENG.x264-GRP.mkv", "The Italian Job", NULL, NULL, 0), B(EN));
  lingua("Italian Job ITA", linguas("The Italian Job (2003) 1080p BluRay ITA AC3.mkv", "The Italian Job", NULL, NULL, 0), B(IT));
  lingua("French FRENCH", linguas("French.2020.FRENCH.1080p.WEB-DL.x264-GRP.mkv", "French", NULL, NULL, 0), B(FR));
  lingua("parsed title", linguas("The.French.Dispatch.2021.1080p.BluRay.ITA.x264-GRP.mkv", NULL, "The French Dispatch", NULL, 0), B(IT));

  carregar("tests/fixtures/debrid/oppenheimer.json");
  assert(nBase == 22);
  for (int i = 0; i < nBase; i++) assert(base[i].dr.gerido && base[i].dr.servico == DR_SERV_TORBOX);

  // Default stream_preferences: the add-on's order, all 22.
  { DebridPrefs p; Stream v[22]; memcpy(v, base, sizeof v);
    assert(debridPrefsLer(&p, feature("{}", NULL)));
    assert(aplicar(&p, v, 22, NULL) == 22);
    for (int i = 0; i < 22; i++) assert(v[i].dr.tamanho == base[i].dr.tamanho); }
  // No stream_preferences at all: NuvioTV builds them from the legacy keys,
  // and "minimum quality ANY" there still requires a known resolution
  // (resolutionsForMinimumQuality drops UNKNOWN). Of the five "TB unknown"
  // names, three still say UHD / 2K in the file name: two go.
  { DebridPrefs p; Stream v[22]; memcpy(v, base, sizeof v);
    assert(debridPrefsLer(&p, feature("", NULL)));
    int n = aplicar(&p, v, 22, NULL);
    for (int i = 0; i < n; i++) assert(v[i].dr.res != DR_RES_UNKNOWN);
    if (n != 20) { falhas++; printf("FALHOU legacy default (%d)\n", n); } else printf("ok legacy default\n"); }

  confere("sizeDesc", feature("{\"maxResults\":3,\"sortCriteria\":[{\"key\":\"SIZE\",\"direction\":\"DESC\"}]}", NULL),
          L(104700022239LL, 96867354460LL, 92910562472LL), 1);
  confere("perResolution", feature("{\"maxPerResolution\":1,\"sortCriteria\":[{\"key\":\"SIZE\",\"direction\":\"DESC\"}]}", NULL),
          L(104700022239LL, 51056367324LL, 14559208901LL, 13916786260LL, 5371431742LL, 1468475610LL), 1);
  confere("sizeRange", feature("{\"sizeMinGb\":10,\"sizeMaxGb\":20}", NULL), L(14559208901LL, 13916786260LL), 1);
  confere("required1440", feature("{\"requiredResolutions\":[\"P1440\"]}", NULL), L(14559208901LL, 4622252199LL), 1);
  conta("no720", feature("{\"excludedResolutions\":[\"P720\"]}", NULL), 17);
  confere("webDlOnly", feature("{\"requiredQualities\":[\"WEB_DL\"]}", NULL), L(13916786260LL), 1);
  conta("noWebDl", feature("{\"excludedQualities\":[\"WEB_DL\"]}", NULL), 21);
  confere("hdrDvOnly", feature("{\"requiredVisualTags\":[\"HDR_DV\"]}", NULL),
          L(92910562472LL, 96867354460LL, 87052038851LL, 89079717868LL), 1);
  confere("dvOnly", feature("{\"requiredVisualTags\":[\"DV_ONLY\"]}", NULL), L(89100999892LL), 1);
  confere("hdrOnly", feature("{\"requiredVisualTags\":[\"HDR_ONLY\"]}", NULL), L(14559208901LL, 4622252199LL), 1);
  conta("noImax", feature("{\"excludedVisualTags\":[\"IMAX\"]}", NULL), 18);
  confere("ddpOnly", feature("{\"requiredAudioTags\":[\"DD_PLUS\"]}", NULL),
          L(92910562472LL, 87052038851LL, 13916786260LL), 1);
  { // fiveOneOnly: contains 1_112_357_595
    DebridPrefs p; Stream v[22]; memcpy(v, base, sizeof v);
    assert(debridPrefsLer(&p, feature("{\"requiredAudioChannels\":[\"CH_5_1\"]}", NULL)));
    int n = aplicar(&p, v, 22, NULL), achou = 0;
    for (int i = 0; i < n; i++) achou |= v[i].dr.tamanho == 1112357595LL;
    if (!achou) { falhas++; printf("FALHOU fiveOneOnly\n"); } else printf("ok fiveOneOnly\n"); }
  confere("av1Only", feature("{\"requiredEncodes\":[\"AV1\"]}", NULL), L(14559208901LL), 1);
  confere("xvidOnly", feature("{\"requiredEncodes\":[\"XVID\"]}", NULL), L(1468475610LL), 1);
  confere("polishOnly", feature("{\"requiredLanguages\":[\"PL\"]}", NULL),
          L(96867354460LL, 51056367324LL, 48286797994LL, 1468475610LL), 1);
  confere("latinoOnly", feature("{\"requiredLanguages\":[\"LA\"]}", NULL), L(92910562472LL, 87052038851LL), 1);
  confere("sgfOnly", feature("{\"requiredReleaseGroups\":[\"SGF\"]}", NULL), L(96867354460LL, 51056367324LL), 1);
  conta("noSgf", feature("{\"excludedReleaseGroups\":[\"SGF\"]}", NULL), 20);
  confere("latinoFirst", feature("{\"maxResults\":2,\"preferredLanguages\":[\"LA\"],\"sortCriteria\":[{\"key\":\"LANGUAGE\",\"direction\":\"DESC\"}]}", NULL),
          L(92910562472LL, 87052038851LL), 1);

  carregar("tests/fixtures/debrid/megamind.json");
  assert(nBase == 7);
  conta("megamind default", feature("{}", NULL), 7);
  const char *legado = "\"stream_max_results\":{\"type\":\"int\",\"value\":3},"
                       "\"stream_sort_mode\":{\"type\":\"string\",\"value\":\"SIZE_DESC\"}";
  confere("legacy sizeDesc", feature("", legado), L(24201782274LL, 22719933168LL, 4571523542LL), 1);
  { const char *q = "\"stream_max_results\":{\"type\":\"int\",\"value\":2},"
                    "\"stream_sort_mode\":{\"type\":\"string\",\"value\":\"QUALITY_DESC\"}";
    DebridPrefs p; Stream v[7]; memcpy(v, base, sizeof v);
    assert(debridPrefsLer(&p, feature("", q)));
    int n = aplicar(&p, v, 7, NULL);
    int ok = n == 2 && v[0].dr.res == DR_RES_2160 && v[1].dr.res == DR_RES_1080 && v[0].dr.tamanho == 4571523542LL;
    if (!ok) { falhas++; printf("FALHOU legacy qualityTopTwo\n"); } else printf("ok legacy qualityTopTwo\n"); }
#define LEG(k, v) "\"" k "\":{\"type\":\"string\",\"value\":\"" v "\"}"
  confere("legacy dvOnly", feature("", LEG("stream_dolby_vision_filter", "ONLY")), L(4571523542LL), 1);
  conta("legacy noDv", feature("", LEG("stream_dolby_vision_filter", "EXCLUDE")), 6);
  confere("legacy hdrOnly", feature("", LEG("stream_hdr_filter", "ONLY")), L(4571523542LL), 1);
  conta("legacy noHdr", feature("", LEG("stream_hdr_filter", "EXCLUDE")), 6);
  confere("legacy hevcOnly", feature("", LEG("stream_codec_filter", "HEVC")), L(4571523542LL, 3859136613LL, 2946516232LL), 1);
  conta("legacy avcOnly", feature("", LEG("stream_codec_filter", "H264")), 4);
  conta("legacy minimum1080", feature("", LEG("stream_minimum_quality", "P1080")), 6);
  confere("legacy minimum2160", feature("", LEG("stream_minimum_quality", "P2160")), L(4571523542LL), 1);

  // Debrid off on the account: nothing changes.
  { DebridPrefs p;
    assert(!debridPrefsLer(&p, "{\"debrid_enabled\":{\"type\":\"boolean\",\"value\":false},"
                               "\"stream_max_results\":{\"type\":\"int\",\"value\":1}}")); }

  // Passthrough sources (no clientResolve) come after the sorted debrid ones,
  // in the add-on's order, and are never filtered.
  { Stream v[9]; memcpy(v, base, sizeof(Stream) * 7);
    memset(&v[7], 0, sizeof v[7]); memset(&v[8], 0, sizeof v[8]);
    snprintf(v[7].rotulo, sizeof v[7].rotulo, "direct A"); v[7].dr.tamanho = 1;
    snprintf(v[8].rotulo, sizeof v[8].rotulo, "direct B"); v[8].dr.tamanho = 2;
    // Put a passthrough first: it must still end up after the debrid ones.
    Stream x = v[0]; v[0] = v[7]; v[7] = x;
    DebridPrefs p;
    assert(debridPrefsLer(&p, feature("{\"maxResults\":1,\"sortCriteria\":[{\"key\":\"SIZE\",\"direction\":\"ASC\"}]}", NULL)));
    int n = aplicar(&p, v, 9, NULL);
    int ok = n == 3 && v[0].dr.tamanho == 796639202LL && !strcmp(v[1].rotulo, "direct A") && !strcmp(v[2].rotulo, "direct B");
    if (!ok) { falhas++; printf("FALHOU passthrough (%d)\n", n); } else printf("ok passthrough\n"); }

  // Another service than the preferred one is left out (isInactiveResolverStream).
  { Stream v[7]; memcpy(v, base, sizeof v);
    v[2].dr.servico = DR_SERV_REALDEBRID;
    DebridPrefs p;
    assert(debridPrefsLer(&p, feature("", "\"preferred_resolver_provider_id\":{\"type\":\"string\",\"value\":\"torbox\"}")));
    int n = aplicar(&p, v, 7, NULL);
    if (n != 6) { falhas++; printf("FALHOU inactive resolver (%d)\n", n); } else printf("ok inactive resolver\n"); }

  free(base);
  if (falhas) { printf("%d falha(s)\n", falhas); return 1; }
  printf("debrid_prefs: ok\n");
  return 0;
}
