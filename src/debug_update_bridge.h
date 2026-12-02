#ifndef DEBUG_UPDATE_BRIDGE_H
#define DEBUG_UPDATE_BRIDGE_H
#include <stddef.h>
#if defined(NV_TPK) && defined(NV_SEM_ATUALIZACAO) && !defined(NV_TPK40)
int debug_update_queue(const char *body);
void debug_update_state(char *out,size_t cap);
#endif
#endif
