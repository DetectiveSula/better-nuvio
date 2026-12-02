#include NV_LAB_CACHE_SOURCE
#include <assert.h>
int main(void){
 const char *path="/tmp/0123456789abcdef.jpg";
 assert(s90_cache_file(path)==-1);atomic_store(&s_idx_estado,2);
 assert(s90_cache_file(path)==0);cachearte_nativo_indice_registrar(path,512);assert(s90_cache_file(path)==0);
 cachearte_nativo_indice_registrar(path,513);assert(s90_cache_file(path)==1);
 /* Deliberately hold the real index lock: render-side lookup must return
  * pending immediately, not wait or misclassify the file as absent. */
 pthread_mutex_lock(&s_idx_mtx);assert(s90_cache_file(path)==-1);pthread_mutex_unlock(&s_idx_mtx);
 cachearte_nativo_indice_remover(path);assert(s90_cache_file(path)==0);
 puts("PASS: nonblocking index lookup, busy/unready pending, 512/513-byte boundary and eviction");return 0;
}
