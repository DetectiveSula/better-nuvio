// Bind stream results to the immutable request, including its verified wire
// alias. Stremio streams need not carry content IDs. Missing IDs remain unknown;
// names, release years, filenames and AIO streamData.id never establish identity.
// Header-only adapter also works with the isolated addon transport fixtures.
#ifndef NV_STREAMIDENTITY_H
#define NV_STREAMIDENTITY_H
#include "streams.h"
#include "idbase.h"
#include "js.h"
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  const char *original, *wire, *type;
  int season, episode;
} NvStreamIdentity;

static inline const char *nv_sid_space(const char *p) {
  while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
  return p;
}
// Only called after full JSON validation. Borrow spans without copying URLs.
static inline const char *nv_sid_end(const char *p) {
  if (*p == '{' || *p == '[') return js_fim(p);
  if (*p == '"') {
    for (p++; *p; p++) {
      if (*p == '\\') p++;
      else if (*p == '"') return p + 1;
    }
    return p;
  }
  while (*p && *p != ',' && *p != '}' && *p != ']' && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r') p++;
  return p;
}
static inline int nv_sid_next(const char **cursor, char *key, size_t n, const char **value) {
  const char *p = nv_sid_space(*cursor);
  if (*p == ',') p = nv_sid_space(p + 1);
  if (*p != '"') return 0;
  key[0] = 0; js_identificador_em(p, nv_sid_end(p), key, n);
  p = nv_sid_space(nv_sid_end(p));
  if (*p != ':') return 0;
  *value = nv_sid_space(p + 1);
  *cursor = nv_sid_end(*value);
  return 1;
}
static inline int nv_sid_text(const char *v, char *dst, size_t n) {
  dst[0] = 0;
  if (!strncmp(v, "null", 4)) return 1;
  return *v == '"' && js_identificador_em(v, nv_sid_end(v), dst, n);
}
static inline int nv_sid_number(const char *v, int *n) {
  char text[32], *end;
  int quoted = *v == '"';
  if (quoted) { if (!js_identificador_em(v, nv_sid_end(v), text, sizeof text)) return 0; v = text; }
  double d = strtod(v, &end);
  if (end == v || !isfinite(d) || d < 0 || d > INT_MAX || d != (double)(int)d) return 0;
  end = (char *)nv_sid_space(end);
  if (*end && (quoted || (*end != ',' && *end != '}' && *end != ']'))) return 0;
  *n = (int)d; return 1;
}
static inline int nv_sid_namespace(const char *a, const char *b) {
  if (idbase_e_imdb(a) || idbase_e_imdb(b)) return idbase_e_imdb(a) && idbase_e_imdb(b);
  size_t an = strcspn(a, ":"), bn = strcspn(b, ":");
  return a[an] == ':' && b[bn] == ':' && an == bn && !strncmp(a, b, an);
}
static inline int nv_sid_id(const NvStreamIdentity *target, const char *id, int video) {
  const char *known[] = {target->original, target->wire};
  for (unsigned i = 0; i < 2; i++) {
    if (!nv_sid_namespace(id, known[i])) continue;
    if (video || idbase_tem_episodio(id)) {
      if (!strcmp(id, known[i])) return 1;
    } else {
      size_t n = idbase_len(known[i]);
      if (strlen(id) == n && !strncmp(id, known[i], n)) return 1;
    }
  }
  // An asserted identifier must match the request or a verified wire alias.
  // Do not infer an unverified namespace mapping from the title or year.
  return 0;
}
static inline int nv_sid_object(const char *obj, const NvStreamIdentity *target, int metadata, int depth) {
  const char *p = obj + 1, *v;
  char key[64], seen[4][192] = {{0}};
  if (depth > 8) return 0;
  while (nv_sid_next(&p, key, sizeof key, &v)) {
    int kind = -1, video = 0;
    if (!strcmp(key, "contentId") || !strcmp(key, "content_id")) kind = 0;
    else if (!strcmp(key, "videoId") || !strcmp(key, "video_id")) { kind = 1; video = 1; }
    else if (!strcmp(key, "imdbId") || !strcmp(key, "imdb_id") || !strcmp(key, "imdb")) kind = 2;
    else if (!strcmp(key, "tmdbId") || !strcmp(key, "tmdb_id") || !strcmp(key, "tmdb")) kind = 3;
    else if (metadata && !strcmp(key, "id")) kind = 0;
    if (kind >= 0) {
      char id[192] = "";
      if (kind == 3 && strncmp(v, "null", 4) && strncmp(v, "\"\"", 2)) {
        int number;
        if (!nv_sid_number(v, &number) || number <= 0) return 0;
        snprintf(id, sizeof id, "tmdb:%d", number);
      } else if (!nv_sid_text(v, id, sizeof id)) return 0;
      if (!id[0]) continue; // optional/missing identifier; never infer one
      if (kind == 2 && (!idbase_e_imdb(id) || !id[2] || strspn(id + 2, "0123456789") != strlen(id + 2))) return 0;
      if (seen[kind][0] && strcmp(seen[kind], id)) return 0;
      snprintf(seen[kind], sizeof seen[kind], "%s", id);
      if (!nv_sid_id(target, id, video)) return 0;
    } else if (!strcmp(key,"seasons") || !strcmp(key,"episodes")) {
      if (!strncmp(v,"null",4)) continue;
      if (*v!='[') return 0;
      int wanted=!strcmp(key,"seasons")?target->season:target->episode;
      const char *a=nv_sid_space(v+1);int count=0,found=0;
      while(*a!=']') {
        int number;if(!nv_sid_number(a,&number))return 0;
        if(!strcmp(target->type,"movie")&&number>0)return 0;
        count++;found|=number==wanted;
        a=nv_sid_space(nv_sid_end(a));
        if(*a==',')a=nv_sid_space(a+1);else if(*a!=']')return 0;
      }
      if(wanted>0&&count&&!found)return 0;
    } else if (!strcmp(key, "season") || !strcmp(key, "episode")) {
      if (!strncmp(v, "null", 4)) continue;
      int number, season = !strcmp(key, "season");
      if (!nv_sid_number(v, &number)) return 0;
      if (!strcmp(target->type, "movie") && number > 0) return 0;
      if (target->episode > 0 && (!season || target->season >= 0) &&
          number != (season ? target->season : target->episode)) return 0;
    } else if (!strcmp(key, "type") || !strcmp(key, "contentType") || !strcmp(key, "content_type") || !strcmp(key, "mediaType")) {
      char type[32] = "";
      if (!nv_sid_text(v, type, sizeof type)) return 0;
      if (!strcmp(type,"film")) strcpy(type,"movie");
      if (!strcmp(type, "show") || !strcmp(type, "tv") || !strcmp(type,"episode")) strcpy(type, "series");
      if ((!strcmp(type, "movie") || !strcmp(type, "series")) && strcmp(type, target->type)) return 0;
    } else if (!strcmp(key, "streamData") || !strcmp(key, "clientResolve") ||
               !strcmp(key, "stream") || !strcmp(key, "raw") ||
               !strcmp(key, "parsed") || !strcmp(key, "parsedFile")) {
      // AIO transport/release objects may assert content IDs, type or episode.
      // Their plain `id` remains an opaque stream key, never a content ID.
      if (!strncmp(v, "null", 4)) continue;
      if (*v == '{' && !nv_sid_object(v, target, 0, depth + 1)) return 0;
    } else if (!strcmp(key, "meta") || !strcmp(key, "metadata") || !strcmp(key, "ids")) {
      if (!strncmp(v, "null", 4)) continue;
      if (*v != '{' || !nv_sid_object(v, target, 1, depth + 1)) return 0;
    }
  }
  return 1;
}

static inline int stream_pedido_extrair_estado(const char *json, const char *provider,
                                       const char *original, const char *wire,
                                       const char *type, Stream **out, int *conflict) {
  if (conflict) *conflict = 0;
  *out = NULL;
  if (!type || (strcmp(type, "movie") && strcmp(type, "series"))) return stream_extrair(json, provider, out);
  if (!json || !original || !wire || !js_documento_valido(json)) return 0;
  const char *root = nv_sid_space(json);
  if (*root != '{') return 0;
  NvStreamIdentity target = {original, wire, type, 0, 0};
  idbase_episodio(wire, &target.season, &target.episode);
  if (!nv_sid_object(root, &target, 1, 0)) {
    if (conflict) *conflict = 1;
    printf("[addons] %s: stream response ignored (unverifiable or conflicting content identity)\n", provider);
    return 0;
  }
  const char *array = NULL, *v, *cursor = root + 1;
  char key[64]; int arrays = 0;
  while (nv_sid_next(&cursor, key, sizeof key, &v))
    if (!strcmp(key, "streams")) { array = v; arrays++; }
  if (arrays != 1 || !array || *array != '[') return 0;
  const char *p = nv_sid_space(array + 1);
  int rejected = 0;
  while (*p == '{') {
    if (!nv_sid_object(p, &target, 0, 0)) rejected++;
    p = nv_sid_space(js_fim(p));
    if (*p == ',') p = nv_sid_space(p + 1);
  }
  if (*p != ']') return 0;
  if (!rejected) return stream_extrair(json, provider, out);
  if (conflict) *conflict = 1;
  // Preserve the normal zero-copy parser path; allocate only when removing
  // contradictory results, and preserve all fields of each accepted stream.
  char *filtered = malloc(strlen(json) + 16);
  if (!filtered) return -1;
  const char prefix[] = "{\"streams\":[";
  size_t used = sizeof prefix - 1; int kept = 0;
  memcpy(filtered, prefix, used);
  p = nv_sid_space(array + 1);
  while (*p == '{') {
    const char *end = js_fim(p);
    if (nv_sid_object(p, &target, 0, 0)) {
      if (kept++) filtered[used++] = ',';
      memcpy(filtered + used, p, (size_t)(end - p)); used += (size_t)(end - p);
    }
    p = nv_sid_space(end); if (*p == ',') p = nv_sid_space(p + 1);
  }
  memcpy(filtered + used, "]}", 3);
  printf("[addons] %s: ignored %d stream(s) with unverifiable or conflicting content identity\n", provider, rejected);
  int n = stream_extrair(filtered, provider, out);
  free(filtered); return n;
}
static inline int stream_pedido_extrair(const char *json, const char *provider,
    const char *original, const char *wire, const char *type, Stream **out) {
  return stream_pedido_extrair_estado(json, provider, original, wire, type, out, NULL);
}
#endif
