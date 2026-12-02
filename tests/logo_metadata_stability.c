#include "artehero.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static int loaded=1;
static float ready(const char *u) {return loaded && strstr(u,"old-a.png") ? 2.0f:0;}
int main(void) {
 CatItem a={0},b={0};strcpy(a.imdb,"tt1111111");strcpy(a.tipo,"movie");
 strcpy(a.logo,"https://image.tmdb.org/t/p/w500/old-a.png");
 artehero_qualidade(1);artehero_definir_logo_carregada(ready);
 assert(strstr(artehero_logo_sessao_larg(&a,320),"old-a.png"));
 b=a;strcpy(b.imdb,"tt2222222");strcpy(b.logo,"https://image.tmdb.org/t/p/w500/other.png");
 strcpy(a.logo,"https://image.tmdb.org/t/p/w500/new-a.png");
 for(int i=0;i<100;i++) {
  artehero_logo_sessao_observar(&b);
  assert(strstr(artehero_logo_sessao_larg(&b,320),"other.png"));
  artehero_logo_sessao_observar(&a);
  assert(strstr(artehero_logo_sessao_larg(&a,320),"old-a.png"));
 }
 artehero_logo_sessao_iniciar(&b);
 artehero_logo_sessao_iniciar(&a);
 assert(strstr(artehero_logo_sessao(&a),"old-a.png"));
 artehero_logo_sessao_iniciar(NULL);
 // A different content type cannot inherit the movie's selected texture.
 b=a;strcpy(b.tipo,"series");assert(strstr(artehero_logo_sessao_larg(&b,320),"new-a.png"));
 // Actual eviction releases the old selection; no request for a stale URL.
 loaded=0;assert(strstr(artehero_logo_sessao_larg(&a,320),"new-a.png"));
 // A quality change deliberately starts a new selection.
 loaded=1;strcpy(a.logo,"https://image.tmdb.org/t/p/w500/old-a.png");
 artehero_logo_sessao_larg(&a,320);artehero_qualidade(0);
 strcpy(a.logo,"https://image.tmdb.org/t/p/w500/new-a.png");
 assert(strstr(artehero_logo_sessao_larg(&a,320),"/w500/new-a.png"));
 puts("PASS per-title loaded logo survives metadata/focus changes; identity, eviction, quality remain isolated");
}
