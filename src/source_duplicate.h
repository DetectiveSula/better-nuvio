/* Verified file identity and presentation grouping. No URL normalization, filename/title guessing,
 * playback-list mutation, network calls or heap work. Full equality verifies
 * hash-table collisions; unknown torrent file indices never establish equality. */
#ifndef NV_SOURCE_DUPLICATE_H
#define NV_SOURCE_DUPLICATE_H
#include "streams.h"
#include <string.h>
#include <stdint.h>
#include <ctype.h>
static inline const char *source_duplicate_torrent(const Stream *s) {
  const char *h=s->infoHash[0]?s->infoHash:s->hashTorrent;
  if(s->fileIdx<0 || strlen(h)!=40)return NULL;
  for(int k=0;k<40;k++)if(!isxdigit((unsigned char)h[k]))return NULL;
  return h;
}
/* Negative content evidence follows the exact file across provider aliases.
 * Deliberately independent of presentation tags and prior rejection flags. */
static inline int source_duplicate_file(const Stream *a,const Stream *b) {
  const char *ah=source_duplicate_torrent(a),*bh=source_duplicate_torrent(b);
  if(ah||bh) {
    if(!ah||!bh||a->fileIdx!=b->fileIdx)return 0;
    for(int k=0;k<40;k++)if(tolower((unsigned char)ah[k])!=tolower((unsigned char)bh[k]))return 0;
    return 1;
  }
  return !a->cacheRequerResolver&&!b->cacheRequerResolver&&a->url[0]&&b->url[0]&&
    !strcmp(a->url,b->url)&&!strcmp(a->cabecalhos,b->cabecalhos);
}
static inline int source_duplicate_same(const Stream *a,const Stream *b) {
  if(a->identidadeRejeitada||b->identidadeRejeitada||a->naoVideo||b->naoVideo)return 0;
  if(a->mp4!=b->mp4||a->filtro.naoVod!=b->filtro.naoVod||a->altura!=b->altura||a->badges!=b->badges||a->dolbyVision!=b->dolbyVision||a->dolbyAtmos!=b->dolbyAtmos||
     a->tamanhoBytes!=b->tamanhoBytes||a->tamanhoMB!=b->tamanhoMB||a->foraCache!=b->foraCache||
     a->emCache!=b->emCache||a->cacheNegado!=b->cacheNegado||
     strcmp(a->audioIdiomas,b->audioIdiomas)||strcmp(a->legendaIdiomas,b->legendaIdiomas)||
     memcmp(a->filtro.valores,b->filtro.valores,sizeof a->filtro.valores)||strcmp(a->filtro.grupo,b->filtro.grupo))return 0;
  const char *ah=source_duplicate_torrent(a),*bh=source_duplicate_torrent(b);
  if(ah||bh)return ah&&bh&& a->fileIdx==b->fileIdx&&!strcmp(ah,bh);
  return !a->cacheRequerResolver&&!b->cacheRequerResolver&&a->url[0]&&b->url[0]&&
    !strcmp(a->url,b->url)&&!strcmp(a->cabecalhos,b->cabecalhos);
}
static inline unsigned source_duplicate_bytes(unsigned h,const void *data,size_t n) {
  const unsigned char *p=data;for(size_t k=0;k<n;k++)h=(h^p[k])*16777619u;return h;
}
static inline unsigned source_duplicate_hash(const Stream *s) {
  const char *torrent=source_duplicate_torrent(s);
  const char *key=torrent?torrent:(!s->cacheRequerResolver?s->url:"");unsigned h=2166136261u;
  for(const unsigned char *p=(const unsigned char *)key;*p;p++)h=(h^*p)*16777619u;
  if(torrent)h=(h^(unsigned)s->fileIdx)*16777619u;
  else if(*key)for(const unsigned char *p=(const unsigned char *)s->cabecalhos;*p;p++)h=(h^*p)*16777619u;
  else h^=(unsigned)((uintptr_t)s>>4);
  uint64_t scalar[]={(unsigned)s->altura,(unsigned)s->mp4,(unsigned)s->dolbyVision,(unsigned)s->dolbyAtmos,(unsigned)s->foraCache,(unsigned)s->emCache,(unsigned)s->cacheNegado,(unsigned)s->filtro.naoVod,(uint64_t)s->tamanhoMB};
  h=source_duplicate_bytes(h,scalar,sizeof scalar);
  h=source_duplicate_bytes(h,&s->badges,sizeof s->badges);
  h=source_duplicate_bytes(h,&s->tamanhoBytes,sizeof s->tamanhoBytes);
  h=source_duplicate_bytes(h,s->filtro.valores,sizeof s->filtro.valores);
  h=source_duplicate_bytes(h,s->audioIdiomas,strlen(s->audioIdiomas));
  h=source_duplicate_bytes(h,s->legendaIdiomas,strlen(s->legendaIdiomas));
  h=source_duplicate_bytes(h,s->filtro.grupo,strlen(s->filtro.grupo));
  return h;
}
#endif
