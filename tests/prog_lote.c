// PROGRESS BATCH (.tpk): 164 remote rows applied in one sync (the S90C log of
// 2026-11-26: `[sync] passo 7646 ms: progresso=7643.9`, "164 linhas, 164
// aceitas"). Unbatched every accepted row rewrote the whole file; inside
// prog_lote_inicio/fim it is written once with the same content.
// dados_gravar writes a real file with fsync, so the time is a flash proxy.
#include "progresso.h"
#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

static char *arquivo;
static int gravacoes;
static long bytes;
static const char *caminho;
char *dados_ler(const char *nome) { (void)nome; return arquivo ? strdup(arquivo) : NULL; }
int dados_gravar(const char *nome, const char *c) {
  (void)nome;
  free(arquivo); arquivo = strdup(c);
  gravacoes++; bytes += (long)strlen(c);
  if (caminho) {
    int fd = open(caminho, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd >= 0) { if (write(fd, c, strlen(c)) < 0) perror("write"); fsync(fd); close(fd); }
  }
  return 1;
}
int dados_apagar(const char *nome) { (void)nome; free(arquivo); arquivo = NULL; return 1; }
int perfis_ativo(void) { return 1; }

static double agoraMs(void) {
  struct timeval tv; gettimeofday(&tv, NULL); return tv.tv_sec * 1000.0 + tv.tv_usec / 1000.0;
}

int main(int argc, char **argv) {
  const int N = 164;
  caminho = argc > 1 ? argv[1] : NULL;
  prog_invalidar();
  double t0 = agoraMs();
  prog_lote_inicio();
  int aceitos = 0;
  for (int i = 0; i < N; i++) {
    ProgRegistro r;
    memset(&r, 0, sizeof r);
    snprintf(r.contentId, sizeof r.contentId, "tt%07d", 1000000 + i);
    snprintf(r.tipo, sizeof r.tipo, "movie");
    r.temporada = -1; r.episodio = 0;
    r.posSeg = 600 + i; r.durSeg = 6000;
    r.lastWatchedMs = 1757000000000LL + i * 1000LL;
    aceitos += prog_aplicar_remoto(&r);
  }
  prog_lote_fim();
  double ms = agoraMs() - t0;
  printf("[prog-lote] rows=%d accepted=%d file-writes=%d bytes-written=%ld time=%.1f ms%s\n",
         N, aceitos, gravacoes, bytes, ms, caminho ? " (real file + fsync)" : "");
  assert(aceitos == N);
  // Every row is in the file, whichever way it was written.
  int linhas = 0;
  for (const char *p = arquivo; p && *p; ) {
    const char *fim = strchr(p, '\n');
    size_t n = fim ? (size_t)(fim - p) : strlen(p);
    char linha[512]; snprintf(linha, sizeof linha, "%.*s", (int)(n < 511 ? n : 511), p);
    if (strstr(linha, "tt1")) linhas++;
    p = fim ? fim + 1 : p + n;
  }
  assert(linhas == N);
#ifdef NV_TPK
  assert(gravacoes == 1);
#else
  assert(gravacoes == N);
#endif
  return 0;
}
