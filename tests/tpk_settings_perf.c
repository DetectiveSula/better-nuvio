// Offline Samsung CPU/I/O probe. Only this translation unit uses NV_TPK;
// linked platform services use the Mac implementations. No live account RPCs.
#include "dados.h"
static int reads, writes;
static char *countRead(const char *name) { reads++; return dados_ler(name); }
static int countWrite(const char *name, const char *text) { writes++; return dados_gravar(name, text); }
#define dados_ler countRead
#define dados_gravar countWrite
#include "j4-transport.inc"
#undef dados_ler
#undef dados_gravar

static double nowMs(void) {
  struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
  return t.tv_sec * 1000.0 + t.tv_nsec / 1e6;
}
int main(int argc, char **argv) {
  assert(argc == 2);
  setenv("NUVIO_DADOS", argv[1], 1); dados_iniciar(NULL);
  player_dir(argv[1]); legfontes_dir(argv[1]); ajustes_dir(argv[1]); fil_definir_perfil(1);
  login();
  // Every key must resolve exactly as the old linear first-match lookup did,
  // including options outside profile scope and any duplicate storage keys.
#if defined(NV_TPK) && !defined(TPK_PERF_BASELINE)
  for (int k = 0; k < AJ_N; k++) if (CHAVE[k]) {
    int expected = -1;
    for (int i = 0; i < AJ_N; i++) if (dePerfil(i) && !strcmp(CHAVE[i], CHAVE[k])) { expected = i; break; }
    assert(perfilIndiceBuscar(CHAVE[k]) == expected);
  }
  assert(perfilIndiceBuscar("") == -1 && perfilIndiceBuscar("unknown-setting") == -1);
#endif
  assert(perfilGravarVetor(2, valor));
  int v[AJ_N]; char present[AJ_N];
  double t = nowMs(); reads = writes = 0;
  for (int k = 0; k < 100; k++) {
    memcpy(v, valorPadrao, sizeof v);
    assert(perfilLerVetor(2, v, present));
    for (int i = 0; i < AJ_N; i++) if (dePerfil(i)) assert(present[i] && v[i] == valor[i]);
  }
  printf("[tpk-settings] profile-read mean=%.4f ms reads=%d writes=%d options=%d\n", (nowMs()-t)/100, reads, writes, AJ_N);
  // Family's per-profile sharing check uses the same parser.
  t = nowMs(); reads = writes = 0;
  for (int k = 0; k < 100; k++) (void)ajustes_familia_partilha_perfil(2);
  printf("[tpk-settings] family-sharing mean=%.4f ms reads=%d writes=%d\n", (nowMs()-t)/100, reads, writes);
  assert(ajustes_edicao_iniciar(2));
  t = nowMs(); reads = writes = 0;
  for (int k = 0; k < 120; k++) ajustes_better_passo();
  printf("[tpk-settings] idle-editor mean=%.4f ms reads=%d writes=%d frames=120\n", (nowMs()-t)/120, reads, writes);
  if (getenv("TPK_EXPECT_IDLE")) assert(reads == 0 && writes == 0);
  int prior = valor[AJ_HERO_ANO]; valor[AJ_HERO_ANO] = !prior;
  ajustes_better_passo();
  BnDef *defs = calloc(JB_DEFS_TOTAL, sizeof *defs); assert(defs);
  size_t nd = jbDefsTodas(valor, 1, defs); assert(nd);
  const char *keys[JB_N]; BnValue values[JB_N]; unsigned char known[JB_N]; jbKeys(keys);
  assert(bna_staged_view(2, defs, nd, keys, JB_N, values, known));
  for (size_t i = 0; i < JB_N; i++) if (jbMap[i].op == AJ_HERO_ANO) {
    BnValue expected; assert(jbEncode(AJ_HERO_ANO, !prior, 1, &expected));
    assert(known[i] && jbEqual(values[i], jbEditorObserved[i]) && jbEqual(values[i], expected));
  }
  free(defs); ajustes_edicao_encerrar();
  // Identical idle calls inside the existing 250 ms apply interval.
  jbNextApply = 0; ajustes_better_passo();
  jbNextApply = SDL_GetTicks() + 60000;
  t = nowMs();
  for (int k = 0; k < 1000; k++) ajustes_better_passo();
  printf("[tpk-settings] throttled-poll mean=%.4f ms frames=1000\n", (nowMs()-t)/1000);
  // Throttling the remote projection must not defer a new local edit.
  prior = valor[AJ_HERO_ANO]; valor[AJ_HERO_ANO] = !prior;
  ajustes_better_passo();
  BnValue actual, saved; assert(jbEncode(AJ_HERO_ANO, !prior, 1, &actual));
  assert(bna_get(jbCurrent->account, CHAVE[AJ_HERO_ANO], &saved) && jbEqual(actual, saved));
  puts("PASS: profile values, inactive-profile edit persistence, idle polling");
}
