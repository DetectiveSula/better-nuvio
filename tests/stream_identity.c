#ifndef NV_TEST_IDENTITY_SOURCE
#define NV_TEST_IDENTITY_SOURCE "streamidentity.h"
#endif
#include NV_TEST_IDENTITY_SOURCE
#include <assert.h>

static void check(const char *body, const char *original, const char *wire, int expected) {
  Stream *out = NULL;
  int n = stream_pedido_extrair(body, "AIO fixture", original, wire, "series", &out);
  if (n != expected) fprintf(stderr, "expected %d, got %d: %s\n", expected, n, body);
  assert(n == expected);
  if (n) assert(out && !strcmp(out[0].url, "https://video.invalid/right"));
  free(out);
}
static void source(const char *fields, int expected) {
  char body[4096];
  snprintf(body, sizeof body, "{\"streams\":[{\"url\":\"https://video.invalid/right\"%s}]}", fields);
  check(body, "tt1000001:2:3", "tt1000001:2:3", expected);
}
int main(void) {
  source(",\"raw\":\"opaque provider payload\",\"streamData\":{\"id\":\"opaque\"}", 1);
  source("", 1); // standard Stremio does not require a content ID
  source(",\"name\":\"Namesake (2013)\",\"title\":\"Namesake\"", 1);
  source(",\"id\":\"tt10000010\",\"streamData\":{\"id\":\"internal-source-id\",\"parsedFile\":{\"year\":\"2013\"}}", 1);
  source(",\"imdbId\":null,\"contentId\":\"\",\"tmdbId\":\"\"", 1);
  source(",\"contentId\":\"tt1000001\",\"imdb_id\":\"tt1000001\",\"season\":2,\"episode\":3", 1);
  source(",\"videoId\":\"tt1000001:2:3\"", 1);
  source(",\"contentId\":\"tt10000010\"", 0);
  source(",\"video_id\":\"tt1000001:2:4\"", 0);
  source(",\"imdbId\":\"tt10000010\"", 0);
  source(",\"imdbId\":\"tt1000001\",\"imdb_id\":\"tt10000010\"", 0);
  source(",\"imdbId\":\"tt1000001\",\"imdbId\":\"tt10000010\"", 0);
  source(",\"imdb\\u0049d\":\"tt10000010\"", 0);
  source(",\"imdbId\":{}", 0);
  source(",\"imdbId\":\"tt1000001\\u0000other\"", 0);
  source(",\"imdbId\":123", 0);
  source(",\"season\":1,\"episode\":3", 0);
  source(",\"season\":2,\"episode\":4", 0);
  source(",\"season\":\"2,3\"", 0);
  source(",\"episode\":1e99", 0);
  source(",\"tmdbId\":1e99", 0);
  source(",\"type\":\"movie\"", 0);
  source(",\"type\":\"http\"", 1); // AIO transport type is not a content type
  source(",\"metadata\":{\"ids\":{\"imdb\":\"tt10000010\"}}", 0);
  source(",\"metadata\":{\"name\":\"Namesake\",\"year\":2013}", 1);
  source(",\"behaviorHints\":{\"proxyHeaders\":{\"request\":{\"imdbId\":\"tt10000010\"}},\"bingeGroup\":\"same-quality\"}", 1);
  // An asserted alias needs proof from the lookup, never a title/year match.
  source(",\"tmdbId\":101", 0);
  check("{\"meta\":{\"id\":\"tt1000001\",\"name\":\"Namesake\"},\"streams\":[{\"tmdbId\":101,\"imdbId\":\"tt1000001\",\"url\":\"https://video.invalid/right\"}]}",
        "tmdb:101:2:3", "tt1000001:2:3", 1);
  check("{\"streams\":[{\"tmdbId\":102,\"url\":\"https://video.invalid/right\"}]}", "tmdb:101:2:3", "tt1000001:2:3", 0);
  check("{\"streams\":[{\"contentId\":\"provider:first\",\"url\":\"https://video.invalid/right\"}]}", "provider:first:2:3", "provider:first:2:3", 1);
  check("{\"streams\":[{\"contentId\":\"provider:second\",\"url\":\"https://video.invalid/right\"}]}", "provider:first:2:3", "provider:first:2:3", 0);
  check("{\"streams\":[{\"url\":\"https://video.invalid/wrong\",\"imdbId\":\"tt10000010\"},{\"url\":\"https://video.invalid/right\"},{\"url\":\"https://video.invalid/wrong\",\"episode\":4}]}", "tt1000001:2:3", "tt1000001:2:3", 1);
  check("{\"metadata\":{\"id\":\"tt10000010\",\"name\":\"Namesake\"},\"streams\":[{\"url\":\"https://video.invalid/right\"}]}", "tt1000001:2:3", "tt1000001:2:3", 0);
  check("{\"streams\":[{\"url\":\"https://video.invalid/right\"}],\"streams\":[]}", "tt1000001:2:3", "tt1000001:2:3", 0);
  check("{\"other\":{\"streams\":[{\"url\":\"https://video.invalid/right\"}]}}", "tt1000001:2:3", "tt1000001:2:3", 0);
  check("{\"streams\":[{\"url\":\"https://video.invalid/right\"}]", "tt1000001:2:3", "tt1000001:2:3", 0);
  {
    // Filtering another source must preserve torrent and playback hints.
    const char *body = "{\"streams\":[{\"imdbId\":\"tt10000010\",\"url\":\"https://video.invalid/wrong\"},"
      "{\"imdbId\":\"tt1000001\",\"infoHash\":\"abc\",\"fileIdx\":3,\"sources\":[\"tracker:udp://tracker.invalid\"],"
      "\"clientResolve\":{\"isCached\":true},\"behaviorHints\":{\"bingeGroup\":\"quality-group\","
      "\"filename\":\"Namesake.S02E03.mkv\",\"proxyHeaders\":{\"request\":{\"Origin\":\"https://origin.invalid\"}}}}]}";
    Stream *out = NULL;
    assert(stream_pedido_extrair(body, "fixture", "tt1000001:2:3", "tt1000001:2:3", "series", &out) == 1);
    assert(!strcmp(out[0].infoHash, "abc") && out[0].fileIdx == 3);
    assert(!strcmp(out[0].bingeGroup, "quality-group") && out[0].emCache);
    assert(strstr(out[0].cabecalhos, "https://origin.invalid") && strstr(out[0].fontes, "tracker.invalid"));
    free(out);
  }
  // Exact request from the reported Sources screen. Filenames are display
  // evidence only; nested content assertions must never override the request.
  check("{\"streams\":[{\"url\":\"https://video.invalid/right\",\"streamData\":{\"id\":\"opaque-aio-source\",\"parsedFile\":{\"type\":\"movie\",\"title\":\"The Hunger Games\"}}}]}","tt2771780:3:2","tt2771780:3:2",0);
  check("{\"streams\":[{\"url\":\"https://video.invalid/right\",\"streamData\":{\"ids\":{\"imdbId\":\"tt1392170\"}}}]}","tt2771780:3:2","tt2771780:3:2",0);
  check("{\"streams\":[{\"url\":\"https://video.invalid/right\",\"clientResolve\":{\"stream\":{\"raw\":{\"contentId\":\"tt1392170\",\"type\":\"movie\"}}}}]}","tt2771780:3:2","tt2771780:3:2",0);
  check("{\"streams\":[{\"url\":\"https://video.invalid/right\",\"streamData\":{\"id\":\"opaque\",\"parsedFile\":{\"seasons\":[3],\"episodes\":[1]}}}]}","tt2771780:3:2","tt2771780:3:2",0);
  check("{\"streams\":[{\"url\":\"https://video.invalid/right\",\"streamData\":{\"id\":\"opaque\",\"parsedFile\":{\"type\":\"episode\",\"seasons\":[3],\"episodes\":[1,2,3]}}}]}","tt2771780:3:2","tt2771780:3:2",1);
  check("{\"streams\":[{\"url\":\"https://video.invalid/right\",\"streamData\":{\"parsedFile\":{\"title\":\"Leg Day\",\"year\":2015}}}]}","tt2771780:3:2","tt2771780:3:2",1);
  puts("PASS stream identity: exact IDs/episodes, verified aliases, missing/malformed IDs, opaque AIO fields and root boundaries");
}
