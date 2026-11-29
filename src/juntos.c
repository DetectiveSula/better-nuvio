// WATCH TOGETHER — o cliente da TV. Desenho e regras em juntos.h; protocolo em
// servidor/juntos/src/logica.js; relogio em juntos_sync.h.
#include "juntos.h"
#include "juntos_json.h"
#include "juntos_sync.h"
#include "ajustes.h"
#include "discordws.h"
#include "familia.h"
#include "perfilinfantil.h"
#include "perfis.h"
#include "rede.h"
#include "recomenda.h"
#include "sessao.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

#if defined(__EMSCRIPTEN__)
#define JT_PLAT "wgt"
#elif defined(NV_TPK)
#define JT_PLAT "tpk"
#elif defined(NV_ANDROID)
#define JT_PLAT "android"
#elif defined(NV_LG) || defined(NV_WEBOS)
#define JT_PLAT "lg"
#elif defined(__APPLE__)
#define JT_PLAT "mac"
#else
#define JT_PLAT "linux"
#endif

#define JT_TEMPO_REDE      12      // s por pedido HTTP

// O Worker das salas: NUVIO_JUNTOS_API_URL (tools/env.sh), ou o do social.
#ifndef NV_JUNTOS_API_URL
#define NV_JUNTOS_API_URL ""
#endif
static const char *base(void) { return NV_JUNTOS_API_URL[0] ? NV_JUNTOS_API_URL : recomenda_url_base(); }
#define JT_FAMILIA_MS      20000   // no maximo uma leitura da Familia por isto
#define JT_PING_MS         5000
#define JT_REACAO_MS       4200    // quanto uma reacao fica no ar
#define JT_REACOES_MAX     8
#define JT_ESTADO_MIN_MS   1000    // "carregando 42%" no maximo uma vez por s
#define JT_RECONECTAR_MS   3000

static long long agoraMs(void) {
  struct timeval tv;
  gettimeofday(&tv, NULL);
  return (long long)tv.tv_sec * 1000LL + tv.tv_usec / 1000;
}

// ---------------------------------------------------------------- HTTP (fio)
enum { PED_NADA = 0, PED_CRIAR, PED_ENTRAR, PED_FAMILIA, PED_FIM };
typedef struct {
  int tipo;
  char rota[64];
  char corpo[2600];
  // saida
  int status;
  char *resposta;
  unsigned ger;
} Pedido;

static pthread_mutex_t trava = PTHREAD_MUTEX_INITIALIZER;
static Pedido *emVoo;        // um por vez
static Pedido *pronto;       // resposta esperando o fio principal
static unsigned geracao;     // sair/perfil novo invalida respostas velhas

static void *fioPedido(void *u) {
  Pedido *p = u;
  const char *cab[4];
  char aut[3100], via[48], perf[48], url[400];
  if (recomenda_cab_conta(cab, aut, sizeof aut, via, sizeof via, perf, sizeof perf)) {
    snprintf(url, sizeof url, "%s%s", base(), p->rota);
    if (p->corpo[0]) p->resposta = rede_postar_st(url, JT_TEMPO_REDE, cab, p->corpo, &p->status);
    else p->resposta = rede_baixar_st(url, JT_TEMPO_REDE, cab, &p->status);
  }
  memset(aut, 0, sizeof aut);
  pthread_mutex_lock(&trava);
  emVoo = NULL;
  if (pronto) { free(pronto->resposta); free(pronto); }
  pronto = p;
  pthread_mutex_unlock(&trava);
  return NULL;
}
static int pedir(int tipo, const char *rota, const char *corpo) {
  Pedido *p;
  pthread_t f;
  pthread_mutex_lock(&trava);
  if (emVoo) { pthread_mutex_unlock(&trava); return 0; }
  p = calloc(1, sizeof *p);
  if (!p) { pthread_mutex_unlock(&trava); return 0; }
  p->tipo = tipo; p->ger = geracao;
  snprintf(p->rota, sizeof p->rota, "%s", rota);
  snprintf(p->corpo, sizeof p->corpo, "%s", corpo ? corpo : "");
  emVoo = p;
  pthread_mutex_unlock(&trava);
  if (pthread_create(&f, NULL, fioPedido, p) != 0) {
    pthread_mutex_lock(&trava); emVoo = NULL; pthread_mutex_unlock(&trava);
    free(p);
    return 0;
  }
  pthread_detach(f);
  return 1;
}

// Pedido SOLTO: ninguem espera a resposta (fim da sala, renovar a sala). Nao
// disputa a vaga do `emVoo`: um "fim" perdido deixava a sala na lista.
static void *fioSolto(void *u) {
  Pedido *p = u;
  const char *cab[4];
  char aut[3100], via[48], perf[48], url[400];
  if (recomenda_cab_conta(cab, aut, sizeof aut, via, sizeof via, perf, sizeof perf)) {
    snprintf(url, sizeof url, "%s%s", base(), p->rota);
    free(rede_postar_st(url, JT_TEMPO_REDE, cab, p->corpo, &p->status));
  }
  memset(aut, 0, sizeof aut);
  free(p);
  return NULL;
}
static void pedirSolto(const char *rota, const char *corpo) {
  Pedido *p = calloc(1, sizeof *p);
  pthread_t f;
  if (!p) return;
  snprintf(p->rota, sizeof p->rota, "%s", rota);
  snprintf(p->corpo, sizeof p->corpo, "%s", corpo);
  if (pthread_create(&f, NULL, fioSolto, p) != 0) { free(p); return; }
  pthread_detach(f);
}

// ---------------------------------------------------------------- estado
enum { F_NADA = 0, F_PEDINDO, F_CONECTANDO, F_NA_SALA };
static struct {
  int fase, anf;
  char sala[40], eu[96], nomeAnf[64];
  char wsBase[200], webBase[200];
  char bilhete[2800];
  DiscordWs *ws;
  Uint32 abriuEm, proxPing, proxReconectar, proxVivo;
  int avisouFonte;
  int tentativas;
  // relogio
  long long offset;  // servidor - local (ms)
  int rtt, temOffset, rttMelhor;
  // a sala
  JtRel rel;
  int temRel;
  unsigned seq;
  char ep[64], titulo[160], poster[512];
  char esperando[4][96];
  int nEsperando;
  long long prazo;
  int esperaS;
  JtMembro m[JT_MEMBROS_MAX];
  int nm;
  char impHash[48], impRotulo[64], impArquivo[120];
  double impDurS;
  char celCodigo[16], celUrl[320];
  // reacoes
  struct { char de[96], k[16]; Uint32 em; } reac[JT_REACOES_MAX];
  int nreac;
  Uint32 reagiuEm;   // a ultima que ESTA TV mandou (o servidor aceita 1 a cada 2 s)
  // pedidos ao app
  int pedeTocar;
  char tocarEp[64];
  double tocarPos;
  char aviso[160];
} J;

// O que esta TV sabe dela mesma (para estado/impressao).
static struct {
  int aberto, tocandoAntes, criouSala;
  char ep[64], titulo[160], poster[512];
  char hash[48], arquivo[120], rotulo[64];
  int idx, altura;
  long long bytes;
  double dur, prepS, pos;
  int ultimoSt, ultimoPct, ultimaFonte;
  Uint32 ultimoEstadoEm, buscouEm;
  int vel; Uint32 velEm;   // velocidade pedida para fechar a deriva (100 = 1x)
  int velOk;               // o player consegue mudar a velocidade agora
  int medirLead;           // depois de um seek da sala: medir onde caiu
  Uint32 sozinhoEm;        // sozinho na sala: ultima vez que a sala seguiu esta TV
  Uint32 recriarEm;        // sala perdida/recusada: so tenta abrir de novo depois disto
  int aplicando;
} P = { .prepS = 1.2, .velOk = 1 };

static Uint32 familiaEm;
// O app esta trocando o player PARA a sala (juntos_pediu_tocar): o fechamento
// do player antigo no caminho nao e "sair da sala".
static int trocandoParaSala;
static int familiaUltimaN = -1;

int juntos_disponivel(void) {
  char u[80], j[3000];
  int ok;
  if (!base()[0] || !sessao_logada()) return 0;
  ok = sessao_identidade_local_copiar(u, sizeof u, j, sizeof j);
  memset(j, 0, sizeof j);
  return ok;
}

void juntos_iniciar(void) {
  memset(&J, 0, sizeof J);
}

static long long srvAgora(void) { return agoraMs() + J.offset; }

static void jsonEsc(char *dst, size_t tam, const char *s) {
  size_t k = 0;
  if (!tam) return;
  for (; s && *s && k + 7 < tam; s++) {
    unsigned char c = (unsigned char)*s;
    if (c == '"' || c == '\\') { dst[k++] = '\\'; dst[k++] = (char)c; }
    else if (c < 0x20) k += (size_t)snprintf(dst + k, tam - k, "\\u%04x", c);
    else dst[k++] = (char)c;
  }
  dst[k] = 0;
}

// Quem sou eu na sala: o nome e a foto do PERFIL ativo. O nuvio-juntos nao le
// os perfis do Nuvio, entao a TV conta (a conta ja prova que e da Familia).
static void quemSou(char *dst, size_t tam) {
  const ContaPerfil *p = perfis_item_ativo();
  char nome[200], av[640];
  jsonEsc(nome, sizeof nome, p ? p->nome : "");
  jsonEsc(av, sizeof av, p && !strncmp(p->avatarUrl, "https://", 8) ? p->avatarUrl : "");
  snprintf(dst, tam, ",\"nome\":\"%s\",\"av\":\"%s\"", nome, av);
}

#ifdef NV_JUNTOS_TESTE
static void (*testeSaida)(const char *);
#endif
static void enviar(const char *msg) {
#ifdef NV_JUNTOS_TESTE
  if (testeSaida && J.fase) { testeSaida(msg); return; }
#endif
  if (J.ws && dws_estado(J.ws) == DWS_ABERTO) dws_enviar(J.ws, msg);
}

// Uma reacao DESTA TV (os mesmos cinco do celular). O servidor devolve a
// todos, esta TV inclusive: ela sobe pela borda como as outras.
int juntos_reagir(const char *k) {
  static const char *ok[] = { "risada", "susto", "coracao", "palmas", "hein" };
  char m[64];
  Uint32 t = SDL_GetTicks();
  int valida = 0;
  for (int i = 0; i < 5; i++) if (k && !strcmp(k, ok[i])) valida = 1;
  if (!valida || J.fase != F_NA_SALA) { printf("[juntos] reacao %s nao enviada (fase %d)\n", k ? k : "?", J.fase); return 0; }
  if (J.reagiuEm && t - J.reagiuEm < 2000) { printf("[juntos] reacao %s: cedo demais\n", k); return 0; }
  printf("[juntos] reacao %s enviada (ws %d)\n", k, J.ws ? dws_estado(J.ws) : -1);
  J.reagiuEm = t | 1;
  snprintf(m, sizeof m, "{\"t\":\"reacao\",\"k\":\"%s\"}", k);
  enviar(m);
  return 1;
}

static void fecharWs(void) {
  if (J.ws) { dws_fechar(J.ws); J.ws = NULL; }
}

static void limparSala(void) {
  fecharWs();
  memset(&J, 0, sizeof J);
  P.criouSala = 0;
}

void juntos_sair(void) {
  char corpo[96];
  if (!J.fase) return;
  if (J.ws && dws_estado(J.ws) == DWS_ABERTO) enviar("{\"t\":\"sair\"}");
  // O anfitriao sozinho fecha a sala de vez; com gente, o servidor passa o
  // controle em 30 s (logica.js) e a sala segue sem ele.
  if (J.anf && J.sala[0]) {
    int outros = 0;
    for (int i = 0; i < J.nm; i++) if (!J.m[i].eu && J.m[i].on) outros++;
    if (!outros) {
      snprintf(corpo, sizeof corpo, "{\"id\":\"%s\"}", J.sala);
      pedirSolto("/v1/sala/fim", corpo);
    }
  }
  pthread_mutex_lock(&trava); geracao++; pthread_mutex_unlock(&trava);
  printf("[juntos] saiu da sala %.8s\n", J.sala);
  limparSala();
}

int juntos_na_sala(void) { return J.fase >= F_PEDINDO; }
int juntos_anfitriao(void) { return J.fase && J.anf; }
const char *juntos_nome_anfitriao(void) { return J.nomeAnf; }

// ---------------------------------------------------------------- bilhete
// Quem sou eu na sala: o campo `pessoa` do bilhete (a primeira parte e JSON
// em base64url). Sem isso nao da para marcar "(you)" nem saber se sou o anfitriao.
static void pessoaDoBilhete(const char *b, char *dst, size_t tam) {
  static const char *alfa = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
  char out[1600];
  size_t k = 0;
  unsigned v = 0;
  int bits = 0;
  dst[0] = 0;
  for (const char *p = b; *p && *p != '.' && k + 1 < sizeof out; p++) {
    const char *q = strchr(alfa, *p);
    if (!q) break;
    v = (v << 6) | (unsigned)(q - alfa);
    bits += 6;
    if (bits >= 8) { bits -= 8; out[k++] = (char)((v >> bits) & 0xff); }
  }
  out[k] = 0;
  jt_str(out, "pessoa", dst, tam);
}

static void conectar(void) {
  char url[3000];
  fecharWs();
  snprintf(url, sizeof url, "%s?b=%s", J.wsBase, J.bilhete);
  J.ws = dws_abrir(url);
  J.fase = F_CONECTANDO;
  J.abriuEm = SDL_GetTicks();
  J.temOffset = 0; J.rttMelhor = 0;
  printf("[juntos] conectando a sala %.8s (%s)\n", J.sala, J.anf ? "anfitriao" : "convidado");
}

// Resposta de /v1/sala ou /v1/sala/entrar: {id, bilhete, ws, web, resumo?}.
static int lerEntrada(const char *r) {
  char ws[200];
  if (!jt_str(r, "id", J.sala, sizeof J.sala) || !jt_str(r, "bilhete", J.bilhete, sizeof J.bilhete) ||
      !jt_str(r, "ws", ws, sizeof ws) || !J.sala[0] || !J.bilhete[0] || strncmp(ws, "ws", 2))
    return 0;
  snprintf(J.wsBase, sizeof J.wsBase, "%s", ws);
  jt_str(r, "web", J.webBase, sizeof J.webBase);
  pessoaDoBilhete(J.bilhete, J.eu, sizeof J.eu);
  { const char *res = jt_campo(r, "resumo");
    if (res) {
      char ep[64];
      const char *a = jt_campo(res, "anfitriao");
      if (jt_str(res, "ep", ep, sizeof ep)) snprintf(J.ep, sizeof J.ep, "%s", ep);
      jt_str(res, "titulo", J.titulo, sizeof J.titulo);
      if (a && !J.nomeAnf[0]) jt_str(a, "nome", J.nomeAnf, sizeof J.nomeAnf);
    } }
  return 1;
}

// ---------------------------------------------------------------- Familia
void juntos_familia_pedir(void) {
  Uint32 t = SDL_GetTicks();
  if (!ajustes_familia()) return;
  if (familiaEm && t - familiaEm < JT_FAMILIA_MS) return;
  if (!juntos_disponivel()) return;
  if (pedir(PED_FAMILIA, perfil_infantil_ativo() ? "/v1/sala/familia?infantil=1" : "/v1/sala/familia", NULL))
    familiaEm = t | 1;
}

static void lerFamilia(const char *r) {
  FamAoVivo v[FAM_MAX];
  int n = 0;
  const char *lista = jt_campo(r, "salas"), *it = NULL, *x;
  while (lista && n < FAM_MAX && (x = jt_lista_prox(lista, &it))) {
    memset(&v[n], 0, sizeof v[n]);
    v[n].perfil = (int)jt_num(x, "perfil", 0);
    jt_str(x, "id", v[n].sala, sizeof v[n].sala);
    jt_str(x, "ep", v[n].ep, sizeof v[n].ep);
    jt_str(x, "titulo", v[n].titulo, sizeof v[n].titulo);
    if (v[n].perfil > 0 && v[n].sala[0] && v[n].ep[0]) n++;
  }
  familia_definir_ao_vivo(v, n);
  if (n != familiaUltimaN) printf("[juntos] familia: %d sala(s) viva(s)\n", n);
  familiaUltimaN = n;
}

// ---------------------------------------------------------------- entrar / criar
int juntos_entrar(const char *salaId, const char *nomeAnfitriao) {
  char corpo[1100], eu[900];
  if (!salaId || !salaId[0] || !juntos_disponivel()) return 0;
  if (J.fase) {
    if (!strcmp(J.sala, salaId)) return 1;   // ja nela
    juntos_sair();
  }
  quemSou(eu, sizeof eu);
  snprintf(corpo, sizeof corpo, "{\"id\":\"%.39s\"%s%s}", salaId,
           perfil_infantil_ativo() > 0 ? ",\"infantil\":1" : "", eu);
  if (!pedir(PED_ENTRAR, "/v1/sala/entrar", corpo)) return 0;
  J.fase = F_PEDINDO; J.anf = 0;
  snprintf(J.sala, sizeof J.sala, "%s", salaId);
  snprintf(J.nomeAnf, sizeof J.nomeAnf, "%s", nomeAnfitriao ? nomeAnfitriao : "");
  printf("[juntos] entrando na sala %.8s\n", salaId);
  return 1;
}

// So ids IMDb viram sala: o servidor recusa o resto (tt\d+(:T:E)?).
static int epValido(const char *ep) {
  const char *p = ep;
  if (strncmp(p, "tt", 2)) return 0;
  for (p += 2; *p >= '0' && *p <= '9'; p++) {}
  if (p == ep + 2) return 0;
  if (!*p) return 1;
  int partes = 0;
  while (*p == ':') {
    const char *q = ++p;
    while (*p >= '0' && *p <= '9') p++;
    if (p == q) return 0;
    partes++;
  }
  return !*p && partes == 2;
}

static void criarSala(double pos) {
  char corpo[2600], tit[330], pos2[600], arq[250], rot[140], eu[900];
  if (!epValido(P.ep)) return;
  quemSou(eu, sizeof eu);
  jsonEsc(tit, sizeof tit, P.titulo);
  jsonEsc(pos2, sizeof pos2, !strncmp(P.poster, "https://", 8) ? P.poster : "");
  jsonEsc(arq, sizeof arq, P.arquivo);
  jsonEsc(rot, sizeof rot, P.rotulo);
  snprintf(corpo, sizeof corpo,
           "{\"ep\":\"%s\",\"titulo\":\"%s\",\"poster\":\"%s\",\"pos\":%.1f,\"espera\":20,"
           "\"controle\":\"todos\",\"familia\":1%s%s,\"imp\":{%s%s%s\"durMs\":%.0f,\"altura\":%d,\"bytes\":%lld,"
           "\"arquivo\":\"%s\",\"rotulo\":\"%s\"}}",
           P.ep, tit, pos2, pos, perfil_infantil_ativo() > 0 ? ",\"infantil\":1" : "", eu,
           strlen(P.hash) == 40 ? "\"hash\":\"" : "", strlen(P.hash) == 40 ? P.hash : "",
           strlen(P.hash) == 40 ? "\"," : "",
           P.dur * 1000.0, P.altura, P.bytes, arq, rot);
  if (!pedir(PED_CRIAR, "/v1/sala", corpo)) return;
  J.fase = F_PEDINDO; J.anf = 1;
  snprintf(J.ep, sizeof J.ep, "%s", P.ep);   // a sala e DESTE episodio
  P.criouSala = 1;
  printf("[juntos] abrindo sala para %s\n", P.ep);
}

// ---------------------------------------------------------------- mensagens
static int stDe(const char *s) {
  static const char *n[] = { "entrando", "procurando", "carregando", "pronto", "tocando",
                             "pausado", "semfonte", "erro", "ausente" };
  for (int i = 0; i < 9; i++) if (!strcmp(s, n[i])) return i;
  return JT_M_ENTRANDO;
}
static int fonteDe(const char *s) {
  if (!strcmp(s, "mesma")) return JT_F_MESMA;
  if (!strcmp(s, "parecida")) return JT_F_PARECIDA;
  if (!strcmp(s, "diferente")) return JT_F_DIFERENTE;
  return JT_F_NENHUMA;
}
static void lerMembro(const char *o, JtMembro *m) {
  char st[16] = "", f[16] = "";
  memset(m, 0, sizeof *m);
  jt_str(o, "id", m->id, sizeof m->id);
  jt_str(o, "nome", m->nome, sizeof m->nome);
  jt_str(o, "av", m->av, sizeof m->av);
  jt_str(o, "st", st, sizeof st);
  m->st = stDe(st);
  m->pct = (int)jt_num(o, "pct", 0);
  m->anf = (int)jt_num(o, "anf", 0);
  m->on = (int)jt_num(o, "on", 0);
  m->alc = (int)jt_num(o, "alc", 0);
  m->cel = (int)jt_num(o, "cel", 0);
  if (jt_str(o, "fonte", f, sizeof f)) m->fonte = fonteDe(f); else m->fonte = -1;
  m->eu = J.eu[0] && !strcmp(m->id, J.eu);
  if (!m->nome[0]) snprintf(m->nome, sizeof m->nome, "?");
}
static void atualizarAnfitriao(void) {
  for (int i = 0; i < J.nm; i++) if (J.m[i].anf) {
    J.anf = J.m[i].eu;
    snprintf(J.nomeAnf, sizeof J.nomeAnf, "%s", J.m[i].nome);
  }
}
static void lerSnapshot(const char *msg) {
  const char *rel = jt_campo(msg, "rel"), *ms = jt_campo(msg, "membros"), *cfg = jt_campo(msg, "cfg");
  char st[16] = "", ep[64] = "";
  long long s = jt_ll(msg, "s", 0);
  // Sem pong ainda: o "s" do snapshot da um relogio grosso ja na entrada.
  if (s && !J.temOffset) J.offset = s - agoraMs();
  J.seq = (unsigned)jt_num(msg, "seq", J.seq);
  if (rel) {
    jt_str(rel, "estado", st, sizeof st);
    J.rel.estado = jt_estado_de(st);
    J.rel.pos0 = jt_num(rel, "pos0", 0);
    J.rel.t0 = jt_ll(rel, "t0", 0);
    J.temRel = 1;
    J.nEsperando = 0;
    { const char *l = jt_campo(rel, "esperando"), *it = NULL, *x;
      while (l && J.nEsperando < 4 && (x = jt_lista_prox(l, &it))) {
        if (*x == '"') {
          size_t k = 0;
          for (x++; *x && *x != '"' && k + 1 < sizeof J.esperando[0]; x++) J.esperando[J.nEsperando][k++] = *x;
          J.esperando[J.nEsperando][k] = 0;
          J.nEsperando++;
        }
      } }
    J.prazo = jt_ll(rel, "prazo", 0);
    if (jt_str(rel, "ep", ep, sizeof ep) && ep[0] && strcmp(ep, J.ep)) {
      int trocou = J.ep[0] != 0;
      snprintf(J.ep, sizeof J.ep, "%s", ep);
      // Episodio seguinte na sala (ou a primeira vez do convidado): o app abre.
      if (!J.anf && (trocou || !P.aberto || strcmp(P.ep, ep))) {
        J.pedeTocar = 1;
        snprintf(J.tocarEp, sizeof J.tocarEp, "%s", ep);
        J.tocarPos = jt_alvo(&J.rel, srvAgora());
      }
    }
  }
  if (ms) {
    const char *it = NULL, *x;
    J.nm = 0;
    while (J.nm < JT_MEMBROS_MAX && (x = jt_lista_prox(ms, &it))) lerMembro(x, &J.m[J.nm++]);
    atualizarAnfitriao();
  }
  if (cfg) {
    const char *imp = jt_campo(cfg, "imp");
    J.esperaS = (int)jt_num(cfg, "espera", 20);
    jt_str(cfg, "titulo", J.titulo, sizeof J.titulo);
    if (imp) {
      jt_str(imp, "hash", J.impHash, sizeof J.impHash);
      jt_str(imp, "rotulo", J.impRotulo, sizeof J.impRotulo);
      jt_str(imp, "arquivo", J.impArquivo, sizeof J.impArquivo);
      J.impDurS = jt_num(imp, "durMs", 0) / 1000.0;
    }
  }
}
static void lerMembroSolto(const char *msg) {
  JtMembro m;
  lerMembro(msg, &m);
  for (int i = 0; i < J.nm; i++) if (!strcmp(J.m[i].id, m.id)) { J.m[i] = m; atualizarAnfitriao(); return; }
  if (J.nm < JT_MEMBROS_MAX) J.m[J.nm++] = m;
  atualizarAnfitriao();
}
static void novaReacao(const char *de, const char *k) {
  if (J.nreac == JT_REACOES_MAX) memmove(&J.reac[0], &J.reac[1], sizeof J.reac[0] * (JT_REACOES_MAX - 1)), J.nreac--;
  snprintf(J.reac[J.nreac].de, sizeof J.reac[0].de, "%s", de);
  snprintf(J.reac[J.nreac].k, sizeof J.reac[0].k, "%s", k);
  J.reac[J.nreac].em = SDL_GetTicks();
  J.nreac++;
}

static void receber(const char *msg) {
  char t[16] = "";
  if (!jt_str(msg, "t", t, sizeof t)) return;
  if (!strcmp(t, "pong")) {
    long long c = jt_ll(msg, "c", 0), s = jt_ll(msg, "s", 0), agora = agoraMs();
    int rtt = (int)(agora - c);
    if (c > 0 && s > 0 && rtt >= 0 && rtt < 10000) {
      J.rtt = rtt;
      // A amostra de menor RTT e a mais honesta: o atraso foi simetrico.
      if (!J.temOffset || rtt <= J.rttMelhor + 20) {
        J.offset = s + rtt / 2 - agora;
        J.rttMelhor = !J.temOffset || rtt < J.rttMelhor ? rtt : J.rttMelhor;
        J.temOffset = 1;
      }
    }
  } else if (!strcmp(t, "sala")) {
    int primeira = J.fase != F_NA_SALA;
    if (primeira) printf("[juntos] na sala %.8s\n", J.sala);
    J.fase = F_NA_SALA;
    J.tentativas = 0;
    lerSnapshot(msg);
    // O CONVIDADO ACABOU DE ENTRAR: abre o titulo ja no ponto da sala (o
    // relogio corrige o resto), em vez de o player perguntar "retomar?".
    if (primeira && !J.anf && J.ep[0] && (!P.aberto || strcmp(P.ep, J.ep))) {
      J.pedeTocar = 1;
      snprintf(J.tocarEp, sizeof J.tocarEp, "%s", J.ep);
      J.tocarPos = jt_alvo(&J.rel, srvAgora());
    }
  } else if (!strcmp(t, "membro")) {
    lerMembroSolto(msg);
  } else if (!strcmp(t, "reacao")) {
    char de[96], k[16];
    if (jt_str(msg, "de", de, sizeof de) && jt_str(msg, "k", k, sizeof k)) {
      novaReacao(de, k);
      printf("[juntos] reacao recebida de %.40s: %s\n", de, k);
    }
  } else if (!strcmp(t, "celular")) {
    jt_str(msg, "codigo", J.celCodigo, sizeof J.celCodigo);
    if (J.webBase[0] && J.celCodigo[0])
      snprintf(J.celUrl, sizeof J.celUrl, "%s%s%s", J.webBase, J.sala, J.celCodigo);
  } else if (!strcmp(t, "recusado")) {
    char k[24] = "";
    jt_str(msg, "k", k, sizeof k);
    if (!strcmp(k, "so_anfitriao")) snprintf(J.aviso, sizeof J.aviso, "%s", "Só quem abriu a sala controla agora");
  }
}

// ---------------------------------------------------------------- quadro
static void respostas(void) {
  Pedido *p;
  pthread_mutex_lock(&trava);
  p = pronto; pronto = NULL;
  pthread_mutex_unlock(&trava);
  if (!p) return;
  if (p->ger != geracao) { free(p->resposta); free(p); return; }
  if (p->tipo == PED_FAMILIA) {
    if (p->resposta && p->status == 200) lerFamilia(p->resposta);
  } else if (p->tipo == PED_CRIAR || p->tipo == PED_ENTRAR) {
    if (p->resposta && p->status == 200 && lerEntrada(p->resposta)) {
      conectar();
    } else {
      printf("[juntos] %s falhou: HTTP %d\n", p->tipo == PED_CRIAR ? "abrir sala" : "entrar", p->status);
      if (p->tipo == PED_ENTRAR)
        snprintf(J.aviso, sizeof J.aviso, "%s", p->status == 404 ? "Essa sessão já acabou"
                                                : p->status == 403 ? "Não foi possível entrar nessa sessão"
                                                : "Sem conexão com Assistir Juntos");
      // Nao tenta a cada quadro, mas tenta de novo em 30 s: um soluco de rede
      // nao pode tirar esta TV da Familia ate o proximo titulo.
      limparSala();
      P.recriarEm = (SDL_GetTicks() + 30000u) | 1;
    }
  }
  free(p->resposta);
  free(p);
}

void juntos_quadro(Uint32 agora) {
  respostas();
  if (!J.ws) {
    // Caiu: reconecta pedindo bilhete novo (o antigo e de uso unico, 60 s).
    if (J.fase == F_CONECTANDO && J.proxReconectar && (int)(agora - J.proxReconectar) >= 0) {
      char corpo[1100], eu[900];
      J.proxReconectar = 0;
      quemSou(eu, sizeof eu);
      snprintf(corpo, sizeof corpo, "{\"id\":\"%s\"%s}", J.sala, eu);
      if (pedir(PED_ENTRAR, "/v1/sala/entrar", corpo)) J.fase = F_PEDINDO;
    }
    return;
  }
  { int e = dws_estado(J.ws);
    if (e == DWS_CAIU) {
      int cod = dws_codigo_fechamento(J.ws);
      fecharWs();
      printf("[juntos] conexao caiu (codigo %d)\n", cod);
      if (cod == 1000 || cod == 4410 || cod == 4404 || cod == 4403 || cod == 4409 || ++J.tentativas > 5) {
        if (!J.anf || cod != 1000)
          snprintf(J.aviso, sizeof J.aviso, "%s", cod == 4409 ? "Essa sessão está cheia"
                                                 : cod == 4403 ? "Não foi possível entrar nessa sessão"
                                                 : "A sessão acabou");
        limparSala();
        P.recriarEm = (SDL_GetTicks() + 30000u) | 1;
        return;
      }
      J.fase = F_CONECTANDO;
      J.proxReconectar = (agora + JT_RECONECTAR_MS * J.tentativas) | 1;
      return;
    }
    if (e != DWS_ABERTO) return; }
  // Recem-aberto: apresenta-se e mede o relogio.
  if (!J.proxPing) {
    char ola[96];
    snprintf(ola, sizeof ola, "{\"t\":\"ola\",\"plat\":\"%s\",\"rtt\":%d}", JT_PLAT, J.rtt);
    enviar(ola);
    J.proxPing = agora | 1;
  }
  if ((int)(agora - J.proxPing) >= 0) {
    char ping[64];
    snprintf(ping, sizeof ping, "{\"t\":\"ping\",\"c\":%lld}", agoraMs());
    enviar(ping);
    // Tres pings rapidos para o primeiro relogio; depois um a cada 5 s.
    J.proxPing = (agora + (J.temOffset ? JT_PING_MS : 400)) | 1;
  }
  for (int k = 0; k < 32; k++) {
    char *m = dws_receber(J.ws);
    if (!m) break;
    receber(m);
    free(m);
  }
  // Anfitriao: a linha da sala na lista da Familia vale 3 min; renova a cada 60 s.
  if (J.anf && J.fase == F_NA_SALA && (!J.proxVivo || (int)(agora - J.proxVivo) >= 0)) {
    if (J.proxVivo) {
      // Com a linha inteira: se ela venceu (app parado mais de 3 min), o
      // servidor a recoloca na lista da Familia.
      char corpo[2000], tit[330], pos[620], eu[900];
      jsonEsc(tit, sizeof tit, J.titulo);
      jsonEsc(pos, sizeof pos, !strncmp(J.poster, "https://", 8) ? J.poster : "");
      quemSou(eu, sizeof eu);
      snprintf(corpo, sizeof corpo, "{\"id\":\"%s\",\"ep\":\"%s\",\"titulo\":\"%s\",\"poster\":\"%s\"%s}",
               J.sala, J.ep, tit, pos, eu);
      pedirSolto("/v1/sala/vivo", corpo);
    }
    J.proxVivo = (agora + 60000) | 1;
  }
  // Reacoes vencidas saem da fila.
  // Com sinal: a reacao que chegou NESTE quadro tem `em` depois de `agora`, e a
  // conta sem sinal dava ~4 bilhoes — ela sumia antes de ser desenhada.
  while (J.nreac && (int)(agora - J.reac[0].em) > JT_REACAO_MS) {
    memmove(&J.reac[0], &J.reac[1], sizeof J.reac[0] * (size_t)(J.nreac - 1));
    J.nreac--;
  }
}

int juntos_pediu_tocar(char *ep, size_t tam, double *pos) {
  if (!J.pedeTocar) return 0;
  J.pedeTocar = 0;
  trocandoParaSala = 1;
  snprintf(ep, tam, "%s", J.tocarEp);
  if (pos) *pos = J.tocarPos;
  return 1;
}
int juntos_pediu_aviso(char *dst, size_t tam) {
  if (!J.aviso[0]) return 0;
  snprintf(dst, tam, "%s", J.aviso);
  J.aviso[0] = 0;
  return 1;
}

// ---------------------------------------------------------------- player
void juntos_player_abriu(const char *ep, const char *titulo, const char *poster) {
  int mesmo = P.aberto && !strcmp(P.ep, ep ? ep : "");
  trocandoParaSala = 0;
  // O ANFITRIAO PASSOU DE EPISODIO: a sala vai junto (cmd "proximo": lobby com
  // mini-barreira de 15 s no servidor, e cada TV abre o episodio novo). Outro
  // TITULO, sem ninguem na sala ou fora dela: fecha e o play abre uma nova.
  if (!mesmo && J.fase && J.anf && strcmp(J.ep, ep ? ep : "")) {
    int outros = 0;
    for (int i = 0; i < J.nm; i++) if (!J.m[i].eu && J.m[i].on) outros++;
    size_t base = strcspn(ep ? ep : "", ":");
    if (J.fase == F_NA_SALA && outros && ep && !strncmp(ep, J.ep, base) && J.ep[base] == ':' && ep[base] == ':') {
      char m[160];
      snprintf(m, sizeof m, "{\"t\":\"cmd\",\"op\":\"proximo\",\"ep\":\"%s\",\"seqBase\":%u}", ep, J.seq);
      enviar(m);
      snprintf(J.ep, sizeof J.ep, "%s", ep);
      mesmo = 1;   // a sala continua; nao abrir outra
      P.criouSala = 1;
    } else juntos_sair();
  }
  memset(P.hash, 0, sizeof P.hash);
  P.arquivo[0] = P.rotulo[0] = 0; P.bytes = 0; P.idx = -1; P.altura = 0; P.dur = 0;
  P.aberto = 1; P.tocandoAntes = 0; P.ultimoSt = -1; P.ultimaFonte = -1;
  P.vel = 100;
  J.avisouFonte = 0;
  if (!mesmo && !J.fase) P.criouSala = 0;
  snprintf(P.ep, sizeof P.ep, "%s", ep ? ep : "");
  snprintf(P.titulo, sizeof P.titulo, "%s", titulo ? titulo : "");
  snprintf(P.poster, sizeof P.poster, "%s", poster ? poster : "");
}
void juntos_player_fechou(void) {
  if (!P.aberto) return;
  P.aberto = 0;
  if (trocandoParaSala) return;
  if (J.fase) juntos_sair();
  P.criouSala = 0;
}
void juntos_player_fonte(const char *hash, int idx, long long bytes, const char *arquivo,
                         int altura, const char *rotulo) {
  snprintf(P.hash, sizeof P.hash, "%s", hash ? hash : "");
  for (char *c = P.hash; *c; c++) if (*c >= 'A' && *c <= 'F') *c = (char)(*c + 32);
  P.idx = idx; P.bytes = bytes; P.altura = altura;
  // So o nome do arquivo, nunca um caminho ou URL (o servidor tambem recusa).
  { const char *b = arquivo ? arquivo : "";
    if (strstr(b, "://")) b = "";
    const char *u = strrchr(b, '/');
    snprintf(P.arquivo, sizeof P.arquivo, "%s", u ? u + 1 : b); }
  snprintf(P.rotulo, sizeof P.rotulo, "%s", rotulo && !strstr(rotulo, "://") ? rotulo : "");
}

static void cmd(const char *op, double pos) {
  char m[160];
  snprintf(m, sizeof m, "{\"t\":\"cmd\",\"op\":\"%s\",\"pos\":%.2f,\"seqBase\":%u}", op, pos, J.seq);
  enviar(m);
}
// O GESTO DESTA TV VALE JA no relogio local, ate o snapshot do servidor
// confirmar: sem isso o proprio quadro desfazia a pausa (a sala ainda dizia
// "tocando") e a TV voltava a tocar por um RTT antes de parar de novo.
void juntos_local_pausa(int pausado, double pos) {
  if (P.aplicando || J.fase != F_NA_SALA) return;
  cmd(pausado ? "pausa" : "play", pos);
  if (!J.temRel) return;
  if (pausado) { J.rel.estado = JT_PAUSADO; J.rel.pos0 = pos; J.rel.t0 = srvAgora(); }
  else { J.rel.estado = JT_TOCANDO; J.rel.pos0 = pos + 0.6; J.rel.t0 = srvAgora() + 600; }
}
void juntos_local_busca(double pos) {
  if (P.aplicando || J.fase != F_NA_SALA) return;
  P.buscouEm = SDL_GetTicks();
  cmd("seek", pos);
  if (!J.temRel) return;
  J.rel.pos0 = pos;
  J.rel.t0 = srvAgora() + (J.rel.estado == JT_TOCANDO ? 600 : 0);
}

static void mandarEstado(int st, int pct, int fonte) {
  static const char *n[] = { "entrando", "procurando", "carregando", "pronto", "tocando",
                             "pausado", "semfonte", "erro" };
  char m[200];
  Uint32 t = SDL_GetTicks();
  if (st < 0 || st > JT_M_ERRO) return;
  if (st == P.ultimoSt && fonte == P.ultimaFonte &&
      (st != JT_M_CARREGANDO || pct == P.ultimoPct || t - P.ultimoEstadoEm < JT_ESTADO_MIN_MS)) return;
  P.ultimoSt = st; P.ultimoPct = pct; P.ultimaFonte = fonte; P.ultimoEstadoEm = t;
  snprintf(m, sizeof m, "{\"t\":\"estado\",\"st\":\"%s\",\"pct\":%d,\"fonte\":{\"tipo\":\"%s\"},\"rtt\":%d,\"prep\":%d}",
           n[st], pct, jt_fonte_nome(fonte), J.rtt, (int)(P.prepS * 1000));
  enviar(m);
}

int juntos_fonte_minha(void) {
  int temFonte = P.dur > 1.0 || P.hash[0] || P.arquivo[0];
  return jt_fonte_tipo(J.impHash, J.impDurS, P.hash, P.dur, temFonte);
}

static int outrosOnline(void);
static double derivaMax(void);
int juntos_player_quadro(double pos, double dur, int tocando, int carregando, int pct, double *posAlvo) {
  JtAcao a;
  int fonte;
  if (!P.aberto) return JT_NADA;
  if (dur > 1.0) P.dur = dur;
  P.pos = pos;
  // ANFITRIAO SEM SALA: o primeiro play de verdade abre a sala (uma vez por
  // titulo). So quem partilha com a Familia; perfil sem sessao nao.
  // Diagnostico: tocando sem sala, diz UMA vez por titulo o que faltou.
  { static char visto[64];
    if (!J.fase && tocando && !carregando && P.dur > 1.0 && strcmp(visto, P.ep)) {
      snprintf(visto, sizeof visto, "%s", P.ep);
      printf("[juntos] tocando %s: criou=%d partilhar=%d disponivel=%d recriar=%d\n", P.ep, P.criouSala,
             ajustes_familia_partilhar(), juntos_disponivel(),
             P.recriarEm ? (int)(P.recriarEm - SDL_GetTicks()) : 0);
    } }
  if (!J.fase && !P.criouSala && tocando && !carregando && P.dur > 1.0 &&
      (!P.recriarEm || (int)(SDL_GetTicks() - P.recriarEm) >= 0) &&
      ajustes_familia_partilhar() && juntos_disponivel())
    criarSala(pos);
  if (J.fase != F_NA_SALA || !J.temRel) return JT_NADA;
  fonte = J.anf ? JT_F_MESMA : juntos_fonte_minha();
  if (!J.anf && !J.avisouFonte && !carregando && P.dur > 1.0 && J.impDurS > 1.0) {
    J.avisouFonte = 1;
    if (fonte == JT_F_PARECIDA)
      snprintf(J.aviso, sizeof J.aviso, "%s", "Release parecido com o de quem abriu, em sincronia");
    else if (fonte == JT_F_DIFERENTE)
      snprintf(J.aviso, sizeof J.aviso, "%s", "Sua cópia é outro release: cenas podem ficar alguns segundos fora");
  }
  // O anfitriao que abriu a sala tocando poe o relogio para andar.
  if (J.anf && J.rel.estado == JT_LOBBY && tocando && !carregando) {
    cmd("comecar", pos + (J.rtt > 0 ? J.rtt / 1000.0 : 0.3) + 0.6);
    J.rel.estado = JT_TOCANDO;   // otimista ate o snapshot chegar
    J.rel.pos0 = pos + 0.6; J.rel.t0 = srvAgora() + 600;
  }
  mandarEstado(carregando ? JT_M_CARREGANDO : tocando ? JT_M_TOCANDO
               : J.rel.estado == JT_LOBBY ? JT_M_PRONTO : JT_M_PAUSADO, pct, fonte);
  // SOZINHO NA SALA: ninguem para seguir. A sala segue ESTA TV (um buffer
  // dela nao vira "Alcancando"), e quem entrar depois cai onde ela esta.
  if (!outrosOnline()) {
    Uint32 t = SDL_GetTicks();
    if (tocando && !carregando && J.rel.estado == JT_TOCANDO && jt_deve_tocar(&J.rel, srvAgora()) &&
        fabs(pos - jt_alvo(&J.rel, srvAgora())) > 1.0 && t - P.sozinhoEm > 5000u) {
      P.sozinhoEm = t;
      cmd("seek", pos);
      J.rel.pos0 = pos; J.rel.t0 = srvAgora();   // otimista ate o snapshot
    }
    P.vel = 100; P.medirLead = 0;
    if (posAlvo) *posAlvo = 0;
    return JT_NADA;
  }
  // O seek da sala caiu onde? Tocando de novo ha 1,5 s, a diferenca e o que o
  // preparo desta TV leva a mais (ou a menos): o proximo mira com isso.
  if (P.medirLead && tocando && !carregando && SDL_GetTicks() - P.buscouEm > 1500u &&
      jt_deve_tocar(&J.rel, srvAgora())) {
    double d = pos - jt_alvo(&J.rel, srvAgora()), n = P.prepS - d;
    P.prepS = n < 0 ? 0 : n > 8 ? 8 : n;
    P.medirLead = 0;
    printf("[juntos] seek caiu %+.1f s do alvo: preparo agora %.1f s\n", d, P.prepS);
  }
  a = jt_decidir(&J.rel, srvAgora(), pos, tocando, carregando, SDL_GetTicks() - P.buscouEm, P.prepS, derivaMax());
  if (a.acao == JT_BUSCAR) {
    P.buscouEm = SDL_GetTicks();
    P.medirLead = jt_deve_tocar(&J.rel, srvAgora());
    printf("[juntos] alinhando por seek (%.1f s fora, preparo %.1f s)\n", pos - jt_alvo(&J.rel, srvAgora()), P.prepS);
  }
  // Deriva pequena: velocidade, reavaliada a cada 500 ms (a posicao do
  // pipeline treme quadro a quadro). Fora disso, 1x na hora.
  { Uint32 t = SDL_GetTicks();
    long long s = srvAgora();
    int v = 100;
    if (a.acao == JT_NADA && tocando && !carregando && jt_deve_tocar(&J.rel, s) &&
        t - P.buscouEm > JT_BUSCA_PAUSA_MS)
      v = t - P.velEm >= 500 ? jt_velocidade(pos - jt_alvo(&J.rel, s), P.vel, derivaMax()) : P.vel;
    if (v != P.vel) { P.vel = v; P.velEm = t; }
  }
  if (posAlvo) *posAlvo = a.pos;
  return a.acao;
}
void juntos_player_velocidade_ok(int ok) { P.velOk = ok; }
// Ninguem mais com a TV ligada na sala: nao ha com quem sincronizar.
static int outrosOnline(void) {
  int n = 0;
  for (int i = 0; i < J.nm; i++) if (!J.m[i].eu && J.m[i].on) n++;
  return n;
}
// Ate onde a deriva fica com a velocidade (sem seek). Logo depois de um seek
// da sala, o dobro: um segundo seek seguido e o que fazia o ciclo.
static double derivaMax(void) {
  double m = P.velOk ? JT_DERIVA_VEL_S : JT_DERIVA_MAX_S;
  return SDL_GetTicks() - P.buscouEm < 30000u ? m * 2.0 : m;
}
int juntos_velocidade(void) { return J.fase == F_NA_SALA && P.aberto && P.vel > 0 ? P.vel : 0; }
void juntos_aplicando(int sim) { P.aplicando = sim; }

// ---------------------------------------------------------------- interface
int juntos_n_membros(void) { return J.fase == F_NA_SALA ? J.nm : 0; }
const JtMembro *juntos_membro(int i) { return i >= 0 && i < J.nm ? &J.m[i] : NULL; }
int juntos_reacao(int i, char *de, size_t nd, char *k, size_t nk, Uint32 *idadeMs) {
  int j = J.nreac - 1 - i;
  if (i < 0 || j < 0) return 0;
  snprintf(de, nd, "%s", J.reac[j].de);
  snprintf(k, nk, "%s", J.reac[j].k);
  if (idadeMs) *idadeMs = SDL_GetTicks() - J.reac[j].em;
  return 1;
}
int juntos_esperando(char *nome, size_t tam, int *seg, int *prazoTotal) {
  long long falta;
  if (J.fase != F_NA_SALA || J.rel.estado != JT_ESPERANDO || !J.nEsperando) return 0;
  snprintf(nome, tam, "%s", J.esperando[0]);
  for (int i = 0; i < J.nm; i++) if (!strcmp(J.m[i].id, J.esperando[0])) snprintf(nome, tam, "%s", J.m[i].nome);
  falta = J.prazo ? (J.prazo - srvAgora() + 999) / 1000 : 0;
  if (seg) *seg = falta > 0 ? (int)falta : 0;
  if (prazoTotal) *prazoTotal = J.esperaS > 0 ? J.esperaS : 20;
  return 1;
}
double juntos_atraso(void) {
  double d;
  if (J.fase != F_NA_SALA || !J.temRel || !P.aberto || !outrosOnline()) return 0.0;
  // So o que a velocidade nao fecha sozinha vira aviso.
  d = jt_atraso(&J.rel, srvAgora(), P.pos);
  return d >= (P.velOk ? JT_DERIVA_VEL_S : JT_DERIVA_MAX_S) ? d : 0.0;
}
void juntos_pedir_celular(void) {
  if (J.fase == F_NA_SALA && !J.celUrl[0]) enviar("{\"t\":\"celular\",\"chat\":1}");
}
const char *juntos_url_celular(void) { return J.celUrl; }
const char *juntos_imp_anfitriao(char *rotulo, size_t nr, double *durS) {
  if (rotulo) snprintf(rotulo, nr, "%s", J.impRotulo[0] ? J.impRotulo : J.impArquivo);
  if (durS) *durS = J.impDurS;
  return J.impHash;
}

#ifdef NV_JUNTOS_TESTE
// Para os testes e capturas: entra "na sala" sem rede e entrega mensagens como
// se viessem do servidor. `eu` = o id desta TV na sala.
void juntos_teste_sala(const char *eu, int anf) {
  limparSala();
  J.fase = F_NA_SALA; J.anf = anf;
  snprintf(J.eu, sizeof J.eu, "%s", eu);
  snprintf(J.sala, sizeof J.sala, "%s", "0123456789abcdef0123456789abcdef");
}
void juntos_teste_mensagem(const char *json) { receber(json); }
void juntos_teste_player(double pos) { P.aberto = 1; P.pos = pos; }
void juntos_teste_saida(void (*fn)(const char *)) { testeSaida = fn; }
double juntos_teste_alvo(void) { return jt_alvo(&J.rel, srvAgora()); }
int juntos_teste_estado(void) { return J.temRel ? J.rel.estado : -1; }
#endif
