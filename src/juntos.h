// WATCH TOGETHER ("Assistir Juntos") — o cliente da TV.
//
// Servidor: servidor/juntos (sala = Durable Object, relogio compartilhado) e
// servidor/recomendacoes/src/sala.js (quem pode entrar; emite o bilhete).
//
// DESENHO APROVADO PELO DONO (28/11/2026, mockups 06a/06c/04a):
//   - NAO EXISTE "abrir sala". A TV de um perfil que partilha com a Familia
//     (ajustes_familia_partilhar) abre uma sala sozinha quando o player comeca a
//     tocar um titulo; os outros perfis da conta veem o cartao dele em "Family
//     Watching" como "Watching now" e entram com Join. Sem codigo, sem convite.
//   - Cada TV toca a PROPRIA fonte. O que se divide e o relogio (pos0, t0) do
//     servidor: play agendado, espera curta por quem esta no buffer (20 s) e
//     depois "alcancando" (ver juntos_sync.h).
//   - No player: rostos no canto de cima a direita, reacoes do celular subindo
//     pela borda direita, faixa "Waiting for Sam · 18 s" (juntosui.c).
//
// Tudo aqui roda no fio principal, menos o HTTP (um fio por pedido, um por vez).
#ifndef NV_JUNTOS_H
#define NV_JUNTOS_H
#include <SDL2/SDL.h>
#include <stddef.h>

#define JT_MEMBROS_MAX 8

enum {
  JT_M_ENTRANDO = 0, JT_M_PROCURANDO, JT_M_CARREGANDO, JT_M_PRONTO, JT_M_TOCANDO,
  JT_M_PAUSADO, JT_M_SEMFONTE, JT_M_ERRO, JT_M_AUSENTE
};

typedef struct {
  char id[96], nome[64], av[320];
  int  st, pct, anf, on, alc, cel, eu;
  int  fonte;              // JT_F_* (juntos_sync.h)
} JtMembro;

// Uma sala viva de OUTRO perfil desta conta (GET /v1/sala/familia).
typedef struct {
  char id[40], ep[64], titulo[160];
  int  perfil;
} JtSalaFamilia;

void juntos_iniciar(void);
// Por quadro, do laco do app (rede, relogio, reacoes, pedidos da Familia).
void juntos_quadro(Uint32 agora);
// 1 quando ha servico + sessao de conta: sem isso o recurso nao aparece.
int  juntos_disponivel(void);

// ---- Family Watching ---------------------------------------------------------
// A Home esta na tela: le as salas da Familia (no maximo a cada 20 s). O
// resultado vai para familia_definir_ao_vivo (o cartao "Watching now").
void juntos_familia_pedir(void);

// ---- sala --------------------------------------------------------------------
// Join no cartao da Familia: entra na sala `salaId` (pedido assincrono). O app
// le juntos_pediu_tocar para abrir o titulo; o relogio alinha o resto.
int  juntos_entrar(const char *salaId, const char *nomeAnfitriao);
int  juntos_na_sala(void);          // conectado (ou conectando) a uma sala
int  juntos_anfitriao(void);
void juntos_sair(void);
// Pedido do app: tocar `ep` ("tt..." ou "tt...:T:E") a partir de `pos` s.
int  juntos_pediu_tocar(char *ep, size_t tam, double *pos);
// Texto curto para um aviso (entrada recusada, sala acabou...). Uma vez.
int  juntos_pediu_aviso(char *dst, size_t tam);

// ---- player -----------------------------------------------------------------
// O player abriu um VOD com id `ep`; `titulo`/`poster` para a sala.
void juntos_player_abriu(const char *ep, const char *titulo, const char *poster);
void juntos_player_fechou(void);
// A fonte escolhida (impressao do release; nunca URL). hash "" = sem torrent.
void juntos_player_fonte(const char *hash, int idx, long long bytes, const char *arquivo,
                         int altura, const char *rotulo);
// Gestos da PESSOA no player (nao os que juntos mandou aplicar).
void juntos_local_pausa(int pausado, double pos);
void juntos_local_busca(double pos);
// Por quadro com o player aberto. Devolve o que o player deve fazer:
// JT_NADA / JT_TOCAR / JT_PAUSAR / JT_BUSCAR (*pos), ver juntos_sync.h.
int  juntos_player_quadro(double pos, double dur, int tocando, int carregando, int pct,
                          double *posAlvo);
// O player marca o trecho em que aplica o que juntos mandou: os gestos que
// passarem por juntos_local_* nesse meio nao voltam para a sala.
void juntos_aplicando(int sim);
// Manda uma reacao (risada, susto, coracao, palmas, hein). 0 = fora de sala
// ou cedo demais (uma a cada 2 s).
int  juntos_reagir(const char *k);
// Velocidade (centesimos) que a sala pede para fechar uma deriva pequena;
// 0 fora de sala. O player aplica e devolve 1x quando volta a 0.
int  juntos_velocidade(void);
// O player diz, a cada quadro, se a velocidade funciona agora (sem ela a
// sala alinha por seek acima de 2 s; com ela, so acima de 5 s).
void juntos_player_velocidade_ok(int ok);

// ---- o que a interface mostra -----------------------------------------------
int  juntos_n_membros(void);
const JtMembro *juntos_membro(int i);
// Reacao `i` ainda no ar (mais nova primeiro): quem, qual (risada, susto,
// coracao, palmas, hein) e ha quantos ms chegou. 0 quando acabou a lista.
int  juntos_reacao(int i, char *de, size_t nd, char *k, size_t nk, Uint32 *idadeMs);
// A sala espera alguem no buffer: o nome dele e os segundos que faltam.
int  juntos_esperando(char *nome, size_t tam, int *seg, int *prazoTotal);
// Esta TV esta atras do grupo (alcancando): quantos segundos.
double juntos_atraso(void);
int  juntos_fonte_minha(void);            // JT_F_* desta TV
const char *juntos_nome_anfitriao(void);
// Endereco do celular (QR) depois de juntos_pedir_celular; "" enquanto nao.
void juntos_pedir_celular(void);
const char *juntos_url_celular(void);
const char *juntos_imp_anfitriao(char *rotulo, size_t nr, double *durS);

#ifdef NV_JUNTOS_TESTE
void juntos_teste_sala(const char *eu, int anf);
void juntos_teste_mensagem(const char *json);
void juntos_teste_player(double pos);
void juntos_teste_saida(void (*fn)(const char *));
double juntos_teste_alvo(void);
int juntos_teste_estado(void);
#endif
#endif
