#include "source_duplicate.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 Stream a={.fileIdx=-1},b={.fileIdx=-1};
 strcpy(a.url,"https://video.invalid/play?token=a");b=a;
 assert(source_duplicate_same(&a,&b));assert(source_duplicate_hash(&a)==source_duplicate_hash(&b));
 strcpy(b.url,"https://video.invalid/play?token=b");assert(!source_duplicate_same(&a,&b));
 b=a;strcpy(b.cabecalhos,"Authorization: other");assert(!source_duplicate_same(&a,&b));
 b=a;b.cacheRequerResolver=1;assert(!source_duplicate_same(&a,&b));
 b=a;b.altura=1080;assert(!source_duplicate_same(&a,&b));
 b=a;b.tamanhoBytes=1;assert(!source_duplicate_same(&a,&b));
 b=a;strcpy(b.audioIdiomas,"fr");assert(!source_duplicate_same(&a,&b));
 a.url[0]=0;b=a;strcpy(a.hashTorrent,"0123456789abcdef0123456789abcdef01234567");b=a;
 assert(!source_duplicate_same(&a,&b));a.fileIdx=2;b=a;strcpy(b.url,"https://other.invalid/route");
 assert(source_duplicate_same(&a,&b));assert(source_duplicate_hash(&a)==source_duplicate_hash(&b));
 b.fileIdx=3;assert(!source_duplicate_same(&a,&b));b=a;b.identidadeRejeitada=1;assert(!source_duplicate_same(&a,&b));
 assert(source_duplicate_file(&a,&b)); // Rejection flags do not change file identity.
 b=a;b.altura=720;strcpy(b.provedor,"Other route");assert(source_duplicate_file(&a,&b));
 strcpy(b.hashTorrent,"0123456789ABCDEF0123456789ABCDEF01234567");assert(source_duplicate_file(&a,&b));
 b.fileIdx=3;assert(!source_duplicate_file(&a,&b));b.fileIdx=-1;assert(!source_duplicate_file(&a,&b));
 a.infoHash[0]=a.hashTorrent[0]=0;a.fileIdx=-1;strcpy(a.url,"https://example.invalid/exact");b=a;
 assert(source_duplicate_file(&a,&b));strcpy(b.cabecalhos,"Cookie: different");assert(!source_duplicate_file(&a,&b));
 puts("PASS verified duplicate proof: exact URL+headers or hash+file; no filename/size/label guesses; unknown files, tracks, metadata, resolver endpoints and identity rejection stay distinct");
}
