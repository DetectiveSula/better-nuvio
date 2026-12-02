#ifndef S90_DEBUG_BRIDGE_H
#define S90_DEBUG_BRIDGE_H
#include <stddef.h>
#if defined(NV_TPK) && defined(NV_SEM_ATUALIZACAO) && !defined(NV_TPK40)
int s90_host_queue(const char *body);
void s90_host_state(char *out,size_t cap);
#endif
#endif
