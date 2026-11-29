// WATCH TOGETHER — o que aparece na tela (desenho em juntos.h; mockups 06a,
// 06c e 04a aprovados pelo dono em 28/11/2026).
//
//   - Home: OK num cartao "Watching now" da Familia abre a ilha "Juntar-se a
//     <nome> / Abrir titulo", ancorada embaixo do cartao (juntosui_escolha_*).
//   - Player: rostos no canto de cima a direita (o anel diz o estado), reacoes
//     do celular subindo pela borda direita, a faixa "Esperando Sam · 18 s" e
//     "Alcancando · 6 s atras" no alto, e avisos curtos da fonte.
#ifndef NV_JUNTOSUI_H
#define NV_JUNTOSUI_H
#include "gfx.h"
#include <SDL2/SDL.h>

// O cartao da Familia em foco (para ancorar a ilha); familia_ui.c avisa.
void juntosui_cartao_foco(GfxRect r);

// A escolha do cartao ao vivo. `sala` e o id da sala, `nome` o perfil,
// `titulo`/`linha` o que ele assiste ("T3 E4"), `indiceCatalogo` o cartao.
void juntosui_escolha_abrir(const char *sala, const char *nome, const char *avatar, const char *id,
                            const char *titulo, const char *linha, int indiceCatalogo);
int  juntosui_escolha_aberta(void);
// 1 = consumiu o evento.
int  juntosui_escolha_evento(const SDL_Event *e);
void juntosui_escolha_desenhar(Uint32 agora);
// O que a pessoa escolheu: 1 = abrir o titulo (*indice), uma vez.
int  juntosui_pediu_titulo(int *indice);

// Por cima do player, com a sala aberta.
void juntosui_player_desenhar(Uint32 agora);

// REAGIR DA TV (opcao B, dono 29/11/2026): CIMA com os controles escondidos
// abre os cinco no canto de baixo a direita; ESQUERDA/DIREITA escolhem, OK
// manda, Voltar fecha. Fecha sozinho em 6 s sem tecla ou fora da sala.
void juntosui_reacao_abrir(void);
int  juntosui_reacao_aberta(void);
int  juntosui_reacao_evento(const SDL_Event *e);   // 1 = consumiu
#endif
