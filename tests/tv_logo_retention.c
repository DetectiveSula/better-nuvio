// Exercise the actual logo cache without network/GL: a published small logo
// stays visible for larger requests; animation sizes cannot repeatedly queue it.
#ifndef TV_LOGO_SOURCE
#define TV_LOGO_SOURCE "../src/tex_cache.c"
#endif
#include TV_LOGO_SOURCE
#include <assert.h>
int main(void) {
  SDL_Init(SDL_INIT_TIMER);
  mtx=SDL_CreateMutex(); cond=SDL_CreateCond(); condDec=SDL_CreateCond();
  nMax=8; rodando=1;
  Item *it=&itens[0];
  strcpy(it->caminho,"https://invalid.test/christmas-title.png");
  it->hash=hashCaminho(it->caminho); it->estado=PRONTO; it->tex=91;
  it->w=128; it->h=64; it->fonteW=2048;
  it->tetoUsado=640; it->limite=640;
  // Repeated requests well above the 25% threshold no longer promote logos.
  for(int i=0;i<100;i++) {
    assert(tex_obter_logo_larg(it->caminho,900)==91);
    assert(it->estado==PRONTO && filaIni==filaFim);
  }
  // A real large jump promotes once, retaining the old texture throughout.
  assert(tex_obter_logo_larg(it->caminho,1600)==91);
  int pending=filaFim;
  assert(it->estado==PENDENTE && pending!=filaIni);
  for(int i=0;i<100;i++) {
    assert(tex_obter_logo_larg(it->caminho,1600)==91);
    assert(filaFim==pending);
  }
  // Alpha-only tint must preserve internal light/dark artwork, not fill it.
  it->lum=20; it->croma=0; it->desvio1=81;
  assert(!tex_marca_escura(it->caminho));
  it->desvio1=2; assert(tex_marca_escura(it->caminho));
  // Loaded row logos get the same bounded residency as their artwork.
  tex_residencia_inicio(2); tex_residencia_marcar(it->caminho,2);
  assert(distancia(it)==0);
  // A late response for this title is rejected after selection moves elsewhere.
  Item *next=&itens[1];
  strcpy(next->caminho,"https://invalid.test/another-title.png");
  next->hash=hashCaminho(next->caminho); next->estado=PENDENTE;
  assert(!mesmoPedido(1,it->caminho) && mesmoPedido(1,next->caminho));
  assert(next->tex==0 && !strcmp(next->caminho,"https://invalid.test/another-title.png"));
  desistir(0);
  assert(it->tex==91 && it->estado==PRONTO);
  for(int i=0;i<100;i++) assert(tex_obter_logo_larg(it->caminho,1600)==91);
  assert(filaFim==pending);
  // Cold artwork churn must not evict a small loaded logo first. If only
  // logos remain cold they can still be reclaimed: no extra budget/pinning.
  memset(itens,0,sizeof itens); nMax=2; bytesUsados=0;
  itens[0].estado=PRONTO;itens[0].logo=1;itens[0].uso=1;
  itens[1].estado=PRONTO;itens[1].uso=100;
  assert(despejar(0)==1 && itens[0].estado==PRONTO);
  assert(despejar(0)==0);
  puts("PASS cold artwork evicts before logos; logo-only cache remains reclaimable");
  puts("PASS logo retained through promotion/cancellation; no repeated queue in 300 requests");
  return 0;
}
