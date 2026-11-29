// WATCH TOGETHER: as regras puras do relogio da sala (sem rede, sem player).
//
// O servidor (servidor/juntos/src/logica.js) guarda so (estado, pos0, t0) no
// relogio DELE: posAlvo(t) = tocando ? pos0 + (t - t0)/1000 : pos0. Cada TV
// toca a propria fonte e, a cada quadro, compara a propria posicao com esse
// alvo convertido para o relogio dela. Aqui mora so a decisao — juntos.c
// aplica, e tests/juntos.c cobre os casos.
#ifndef NV_JUNTOS_SYNC_H
#define NV_JUNTOS_SYNC_H
#include <math.h>
#include <string.h>
#include <strings.h>

enum { JT_LOBBY = 0, JT_TOCANDO, JT_PAUSADO, JT_ESPERANDO, JT_FIM };
typedef struct { int estado; double pos0; long long t0; } JtRel;

static inline int jt_estado_de(const char *s) {
  if (!s) return JT_LOBBY;
  if (!strcmp(s, "tocando")) return JT_TOCANDO;
  if (!strcmp(s, "pausado")) return JT_PAUSADO;
  if (!strcmp(s, "esperando")) return JT_ESPERANDO;
  if (!strcmp(s, "fim")) return JT_FIM;
  return JT_LOBBY;
}
// Play agendado: o "tocando" so vale a partir de t0 (o servidor da folga para
// a TV mais lenta). Antes disso todos esperam parados em pos0.
static inline int jt_deve_tocar(const JtRel *r, long long agoraSrv) {
  return r->estado == JT_TOCANDO && agoraSrv >= r->t0;
}
static inline double jt_alvo(const JtRel *r, long long agoraSrv) {
  if (jt_deve_tocar(r, agoraSrv)) return r->pos0 + (double)(agoraSrv - r->t0) / 1000.0;
  return r->pos0;
}

// Tolerancias. Um seek custa um rebuffer de 1-3 s numa TV; corrigir deriva
// pequena com seek faria o video soluçar mais do que a deriva incomoda.
#define JT_DERIVA_MAX_S   2.0    // acima disto, tocando, alinha por seek (sem velocidade)
// Com a velocidade disponivel ela fecha ate isto sem seek: um seek numa TV
// leva 3-5 s de rebuffer e caia atras de novo — o "fica correndo atras".
#define JT_DERIVA_VEL_S   5.0
#define JT_PARADO_MAX_S   1.0    // parado, alinha o quadro (seek barato)
#define JT_BUSCA_PAUSA_MS 4000   // depois de um seek, espera assentar
// Deriva abaixo do seek: corrige pela VELOCIDADE, sem soluco (como o Nuvio:
// 5% acima de 250 ms). Acima de 0,8 s, 10%; acima de 2 s, 15% (5 s em ~35 s).
#define JT_AJUSTE_MIN_S   0.25   // parado no ritmo, comeca a ajustar acima disto
#define JT_AJUSTE_OK_S    0.08   // ajustando, volta a 1x abaixo disto

enum { JT_NADA = 0, JT_TOCAR, JT_PAUSAR, JT_BUSCAR };
typedef struct { int acao; double pos; } JtAcao;

// O que fazer AGORA. `carregando`: o player ainda abre a fonte ou esta no
// buffer — ninguem mexe nele (o servidor decide se espera ou segue).
// `prepS`: quanto esta TV leva de um seek ate tocar; mira-se adiante dele.
static inline JtAcao jt_decidir(const JtRel *r, long long agoraSrv, double pos, int tocando,
                                int carregando, unsigned msDesdeBusca, double prepS, double derivaMax) {
  JtAcao a = { JT_NADA, 0 };
  double alvo, d;
  if (carregando || r->estado == JT_FIM) return a;
  alvo = jt_alvo(r, agoraSrv);
  d = pos - alvo;
  // Play AGENDADO para daqui a pouco e esta TV ja tocando no ritmo dele (quem
  // mandou o comecar/seek, ou o anfitriao que abriu a sala tocando): seguir,
  // em vez de parar ate t0 e soluçar.
  if (r->estado == JT_TOCANDO && agoraSrv < r->t0 && tocando &&
      fabs(pos - (r->pos0 - (double)(r->t0 - agoraSrv) / 1000.0)) <= JT_DERIVA_MAX_S) return a;
  if (!jt_deve_tocar(r, agoraSrv)) {
    if (tocando) { a.acao = JT_PAUSAR; a.pos = alvo; return a; }
    // Lobby: cada um fica onde abriu; so o relogio que ja tem dono alinha.
    if (r->estado != JT_LOBBY && fabs(d) > JT_PARADO_MAX_S && msDesdeBusca > JT_BUSCA_PAUSA_MS) {
      a.acao = JT_BUSCAR; a.pos = alvo;
    }
    return a;
  }
  if (fabs(d) > derivaMax && msDesdeBusca > JT_BUSCA_PAUSA_MS) {
    a.acao = JT_BUSCAR;
    a.pos = alvo + (d < 0 ? prepS : 0.0);
    return a;
  }
  if (!tocando) a.acao = JT_TOCAR;
  return a;
}

// Velocidade (centesimos) para fechar a deriva `d` = pos - alvo, tocando.
// `atual`: a que esta valendo (histerese: comeca acima de AJUSTE_MIN, para
// abaixo de AJUSTE_OK). Acima da tolerancia do seek, 1x: o seek resolve.
static inline int jt_velocidade(double d, int atual, double derivaMax) {
  double a = fabs(d);
  int passo;
  if (a > derivaMax || a < JT_AJUSTE_OK_S) return 100;
  if (atual == 100 && a < JT_AJUSTE_MIN_S) return 100;
  passo = a > 2.0 ? 15 : a > 0.8 ? 10 : 5;
  return d < 0 ? 100 + passo : 100 - passo;   // atras acelera, adiante segura
}

// "Alcancando": atras do grupo por mais que a tolerancia (depois de um buffer
// longo ou de entrar no meio). So para o aviso na tela de quem esta atras.
static inline double jt_atraso(const JtRel *r, long long agoraSrv, double pos) {
  double d = jt_alvo(r, agoraSrv) - pos;
  return jt_deve_tocar(r, agoraSrv) && d > 0 ? d : 0;
}

// IMPRESSAO DO RELEASE (6.9 do plano): o servidor so repassa hash/arquivo/
// bytes/duracao. Mesmo hash = mesma copia; duracao a 3 s = parecida (outra
// qualidade do mesmo corte); senao diferente. Sem duracao de um dos lados nao
// da para saber: trata como parecida, e o relogio absorve.
enum { JT_F_NENHUMA = 0, JT_F_MESMA, JT_F_PARECIDA, JT_F_DIFERENTE };
static inline const char *jt_fonte_nome(int f) {
  return f == JT_F_MESMA ? "mesma" : f == JT_F_PARECIDA ? "parecida" : f == JT_F_DIFERENTE ? "diferente" : "nenhuma";
}
static inline int jt_fonte_tipo(const char *hashAnf, double durAnfS, const char *hashEu, double durEuS, int temFonte) {
  if (!temFonte) return JT_F_NENHUMA;
  if (hashAnf && hashEu && strlen(hashAnf) >= 32 && !strcasecmp(hashAnf, hashEu)) return JT_F_MESMA;
  if (durAnfS <= 1.0 || durEuS <= 1.0) return JT_F_PARECIDA;
  return fabs(durAnfS - durEuS) <= 3.0 ? JT_F_PARECIDA : JT_F_DIFERENTE;
}
#endif
