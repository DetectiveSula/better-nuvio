// Reuse the account fixture's offline platform services; inspect the real
// account mutex to reproduce a worker holding it during checkpoint I/O.
#define main accountRegressionMain
#include "bnaccount.c"
#undef main
#include "../src/bnaccount.c"
#include <time.h>

static pthread_mutex_t readyLock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t readyCond = PTHREAD_COND_INITIALIZER;
static int ready;
static double nowMs(void) {
  struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
  return t.tv_sec * 1000.0 + t.tv_nsec / 1e6;
}
static void *checkpoint(void *arg) {
  BnAccount *a = arg;
  pthread_mutex_lock(&a->mutex);
  pthread_mutex_lock(&readyLock); ready = 1;
  pthread_cond_signal(&readyCond); pthread_mutex_unlock(&readyLock);
  usleep(250000);
  pthread_mutex_unlock(&a->mutex);
  return NULL;
}
int main(int argc, char **argv) {
  assert(argc == 2); snprintf(root, sizeof root, "%s", argv[1]); schema();
  active = bna_open(defs, 3); assert(active); active->pulled = 1;
  pthread_t worker; assert(!pthread_create(&worker, NULL, checkpoint, active));
  pthread_mutex_lock(&readyLock);
  while (!ready) pthread_cond_wait(&readyCond, &readyLock);
  pthread_mutex_unlock(&readyLock);
  double start = nowMs(); int pulled = bna_pulled(active); double elapsed = nowMs()-start;
  printf("[tpk-account] busy checkpoint: poll=%.3f ms pulled=%d\n", elapsed, pulled);
#ifdef NV_TPK
  assert(!pulled && elapsed < 50);
#else
  assert(pulled);
#endif
  pthread_join(worker, NULL);
  assert(bna_pulled(active));
  generation++; assert(!bna_pulled(active)); assert(bna_close(active));
  puts("PASS: busy poll, completed pull retry and stale-session rejection");
}
