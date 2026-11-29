// WATCH TOGETHER: leitor JSON minimo para as mensagens da sala (servidor/juntos).
//
// As mensagens sao pequenas (o Durable Object fecha o socket acima de 2 KB na
// ida; na volta um snapshot com 5 membros fica perto disso) e de forma fixa,
// entao basta achar uma chave no nivel de cima de um objeto e ler o valor.
// Nada de arvore: cada leitura e uma varredura, sem malloc.
//
// `o` aponta para o '{' de um objeto (ou '[' de uma lista, em jt_lista_*).
// Tudo devolve NULL/0 quando nao acha — e quem chama decide o padrao.
#ifndef NV_JUNTOS_JSON_H
#define NV_JUNTOS_JSON_H
#include <stdlib.h>
#include <string.h>

static inline const char *jt_ws(const char *p) {
  while (p && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) p++;
  return p;
}
// Pula um valor inteiro (string, numero, objeto, lista, literal). Devolve o
// caractere logo depois dele, ou NULL num texto truncado.
static inline const char *jt_pular(const char *p) {
  int prof = 0;
  p = jt_ws(p);
  if (!p || !*p) return NULL;
  if (*p == '"') {
    for (p++; *p; p++) {
      if (*p == '\\') { if (!p[1]) return NULL; p++; }
      else if (*p == '"') return p + 1;
    }
    return NULL;
  }
  if (*p != '{' && *p != '[') {
    while (*p && *p != ',' && *p != '}' && *p != ']' && *p != ' ' && *p != '\n') p++;
    return p;
  }
  for (; *p; p++) {
    if (*p == '"') { p = jt_pular(p); if (!p) return NULL; p--; continue; }
    if (*p == '{' || *p == '[') prof++;
    else if (*p == '}' || *p == ']') { if (--prof == 0) return p + 1; }
  }
  return NULL;
}
// O valor da chave `k` no nivel de cima do objeto `o`.
static inline const char *jt_campo(const char *o, const char *k) {
  size_t n = strlen(k);
  const char *p = jt_ws(o);
  if (!p || *p != '{') return NULL;
  p++;
  for (;;) {
    p = jt_ws(p);
    if (!p || *p != '"') return NULL;
    const char *ini = p + 1, *fim = jt_pular(p);
    if (!fim) return NULL;
    int igual = (size_t)(fim - 1 - ini) == n && !strncmp(ini, k, n);
    p = jt_ws(fim);
    if (!p || *p != ':') return NULL;
    p = jt_ws(p + 1);
    if (igual) return p;
    p = jt_pular(p);
    p = jt_ws(p);
    if (!p || *p != ',') return NULL;
    p++;
  }
}
// Copia a string da chave (sem as aspas, com os escapes simples desfeitos).
// 1 quando achou uma string.
static inline int jt_str(const char *o, const char *k, char *dst, size_t tam) {
  const char *p = jt_campo(o, k);
  size_t j = 0;
  if (tam) dst[0] = 0;
  if (!p || *p != '"' || !tam) return 0;
  for (p++; *p && *p != '"'; p++) {
    char c = *p;
    if (c == '\\' && p[1]) {
      p++;
      c = *p == 'n' ? '\n' : *p == 't' ? '\t' : *p == 'u' ? '?' : *p;
      if (*p == 'u') { int k2 = 0; while (k2 < 4 && p[1]) { p++; k2++; } }
    }
    if (j + 1 < tam) dst[j++] = c;
  }
  dst[j] = 0;
  return 1;
}
static inline double jt_num(const char *o, const char *k, double padrao) {
  const char *p = jt_campo(o, k);
  char *fim;
  double v;
  if (!p) return padrao;
  if (!strncmp(p, "true", 4)) return 1;
  if (!strncmp(p, "false", 5)) return 0;
  if (!strncmp(p, "null", 4)) return padrao;
  v = strtod(p, &fim);
  return fim == p ? padrao : v;
}
static inline long long jt_ll(const char *o, const char *k, long long padrao) {
  const char *p = jt_campo(o, k);
  char *fim;
  long long v;
  if (!p) return padrao;
  v = strtoll(p, &fim, 10);
  return fim == p ? padrao : v;
}
// Percorre uma lista: comeca com `*it = NULL`; a cada chamada devolve o
// proximo elemento (ponteiro para o inicio dele) ou NULL no fim.
static inline const char *jt_lista_prox(const char *lista, const char **it) {
  const char *p;
  if (!lista) return NULL;
  if (!*it) {
    p = jt_ws(lista);
    if (!p || *p != '[') return NULL;
    p = jt_ws(p + 1);
    if (!p || *p == ']') return NULL;
    *it = p;
    return p;
  }
  p = jt_pular(*it);
  p = jt_ws(p);
  if (!p || *p != ',') return NULL;
  p = jt_ws(p + 1);
  *it = p;
  return p;
}
#endif
