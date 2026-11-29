// WATCH TOGETHER: o leitor das mensagens da sala (juntos_json.h) e as regras do
// relogio (juntos_sync.h), sem rede e sem player.
//   bash tests/juntos.sh
#include "juntos_json.h"
#include "juntos_sync.h"
#include <assert.h>
#include <stdio.h>

static void json(void) {
  // Um snapshot como o que logica.js manda (snapshot()), com aninhamento,
  // string com aspas escapadas e lista de membros.
  const char *m = "{\"t\":\"sala\",\"seq\":7,\"s\":1795875670736,"
    "\"rel\":{\"ep\":\"tt0903747:3:4\",\"estado\":\"esperando\",\"pos0\":812.5,\"t0\":1795875670000,"
    "\"esperando\":[\"nuvio:aaa:3\"],\"prazo\":1795875690000},"
    "\"membros\":[{\"id\":\"nuvio:aaa\",\"nome\":\"Henrique \\\"H\\\"\",\"st\":\"tocando\",\"anf\":true,\"on\":true},"
    "{\"id\":\"nuvio:aaa:3\",\"nome\":\"Marina\",\"st\":\"carregando\",\"pct\":42,\"anf\":false,\"on\":true,\"alc\":true}],"
    "\"cfg\":{\"titulo\":\"Breaking Bad\",\"imp\":{\"hash\":\"abc\",\"durMs\":2052000},\"espera\":20}}";
  char s[96];
  const char *rel = jt_campo(m, "rel"), *ms = jt_campo(m, "membros"), *it = NULL, *x;
  assert(jt_str(m, "t", s, sizeof s) && !strcmp(s, "sala"));
  assert(jt_ll(m, "s", 0) == 1795875670736LL);
  assert(rel && jt_str(rel, "estado", s, sizeof s) && !strcmp(s, "esperando"));
  assert(jt_num(rel, "pos0", 0) == 812.5);
  assert(jt_ll(rel, "t0", 0) == 1795875670000LL);
  // "ep" do rel, nao um "ep" de mais fundo.
  assert(jt_str(rel, "ep", s, sizeof s) && !strcmp(s, "tt0903747:3:4"));
  assert(!jt_campo(m, "ep"));   // so no nivel de cima
  { const char *l = jt_campo(rel, "esperando"), *i2 = NULL;
    assert(jt_lista_prox(l, &i2) && *i2 == '"' && !jt_lista_prox(l, &i2)); }
  x = jt_lista_prox(ms, &it);
  assert(x && jt_str(x, "nome", s, sizeof s) && !strcmp(s, "Henrique \"H\""));
  assert(jt_num(x, "anf", 0) == 1 && jt_num(x, "alc", 0) == 0);
  x = jt_lista_prox(ms, &it);
  assert(x && jt_num(x, "pct", 0) == 42 && jt_num(x, "alc", 0) == 1);
  assert(!jt_lista_prox(ms, &it));
  assert(jt_num(jt_campo(jt_campo(m, "cfg"), "imp"), "durMs", 0) == 2052000);
  // Truncado: nada estoura, nada e achado.
  assert(!jt_str("{\"a\":", "a", s, sizeof s));
  assert(jt_num("{\"a\":null}", "a", 5) == 5);
}

static void relogio(void) {
  JtRel r = { JT_TOCANDO, 100.0, 10000 };
  JtAcao a;
  // Agendado para t0: antes dele, alvo parado em pos0; depois, andando.
  assert(!jt_deve_tocar(&r, 9500) && jt_alvo(&r, 9500) == 100.0);
  assert(jt_deve_tocar(&r, 12000) && jt_alvo(&r, 12000) == 102.0);
  // No relogio, tocando: nada.
  a = jt_decidir(&r, 12000, 101.5, 1, 0, 99999, 1.2, JT_DERIVA_MAX_S); assert(a.acao == JT_NADA);
  // Parado e devia tocar, perto: toca.
  a = jt_decidir(&r, 12000, 101.8, 0, 0, 99999, 1.2, JT_DERIVA_MAX_S); assert(a.acao == JT_TOCAR);
  // Atras 6 s: seek mirando adiante do tempo de preparo.
  a = jt_decidir(&r, 12000, 96.0, 1, 0, 99999, 1.2, JT_DERIVA_MAX_S);
  assert(a.acao == JT_BUSCAR && a.pos > 102.0 && a.pos < 103.5);
  // Logo depois de um seek nao insiste (o seek leva tempo para assentar).
  a = jt_decidir(&r, 12000, 96.0, 1, 0, 1000, 1.2, JT_DERIVA_MAX_S); assert(a.acao != JT_BUSCAR);
  // Carregando: ninguem mexe.
  a = jt_decidir(&r, 12000, 10.0, 0, 1, 99999, 1.2, JT_DERIVA_MAX_S); assert(a.acao == JT_NADA);
  // Play agendado e esta TV ja tocando no ritmo dele (quem abriu a sala):
  // segue tocando em vez de parar ate t0.
  a = jt_decidir(&r, 9400, 99.4, 1, 0, 99999, 1.2, JT_DERIVA_MAX_S); assert(a.acao == JT_NADA);
  // ...mas uma TV fora do ritmo para e espera.
  a = jt_decidir(&r, 9400, 50.0, 1, 0, 99999, 1.2, JT_DERIVA_MAX_S); assert(a.acao == JT_PAUSAR);
  // Pausado na sala: quem toca pausa; parado longe alinha o quadro.
  r.estado = JT_PAUSADO; r.pos0 = 300; r.t0 = 0;
  a = jt_decidir(&r, 50000, 299.0, 1, 0, 99999, 1.2, JT_DERIVA_MAX_S); assert(a.acao == JT_PAUSAR && a.pos == 300);
  a = jt_decidir(&r, 50000, 290.0, 0, 0, 99999, 1.2, JT_DERIVA_MAX_S); assert(a.acao == JT_BUSCAR && a.pos == 300);
  a = jt_decidir(&r, 50000, 299.6, 0, 0, 99999, 1.2, JT_DERIVA_MAX_S); assert(a.acao == JT_NADA);
  // Esperando alguem: todos param no mesmo quadro.
  r.estado = JT_ESPERANDO;
  a = jt_decidir(&r, 50000, 300.1, 1, 0, 99999, 1.2, JT_DERIVA_MAX_S); assert(a.acao == JT_PAUSAR);
  // Lobby: ninguem e puxado para o pos0 de ninguem.
  r.estado = JT_LOBBY; r.pos0 = 0;
  a = jt_decidir(&r, 50000, 812.0, 0, 0, 99999, 1.2, JT_DERIVA_MAX_S); assert(a.acao == JT_NADA);
  // Atraso so conta tocando.
  r.estado = JT_TOCANDO; r.pos0 = 100; r.t0 = 10000;
  assert(jt_atraso(&r, 16000, 100.0) == 6.0 && jt_atraso(&r, 16000, 107.0) == 0);
  assert(jt_estado_de("tocando") == JT_TOCANDO && jt_estado_de("xyz") == JT_LOBBY);
}

static void fonte(void) {
  const char *h = "0123456789abcdef0123456789abcdef01234567";
  assert(jt_fonte_tipo(h, 2052, "0123456789ABCDEF0123456789ABCDEF01234567", 2100, 1) == JT_F_MESMA);
  assert(jt_fonte_tipo(h, 2052, "", 2054, 1) == JT_F_PARECIDA);
  assert(jt_fonte_tipo(h, 2052, "", 2095, 1) == JT_F_DIFERENTE);
  assert(jt_fonte_tipo("", 0, "", 2095, 1) == JT_F_PARECIDA);   // sem duracao do anfitriao
  assert(jt_fonte_tipo(h, 2052, h, 2052, 0) == JT_F_NENHUMA);
  assert(!strcmp(jt_fonte_nome(JT_F_DIFERENTE), "diferente"));
}

// Deriva pequena: velocidade, com histerese; grande: 1x (o seek resolve).
static void velocidade(void) {
  assert(jt_velocidade(0.1, 100, JT_DERIVA_MAX_S) == 100);     // dentro do ruido: nada
  assert(jt_velocidade(-0.4, 100, JT_DERIVA_MAX_S) == 105);    // atras 0,4 s: acelera 5%
  assert(jt_velocidade(0.4, 100, JT_DERIVA_MAX_S) == 95);      // adiante: segura 5%
  assert(jt_velocidade(-1.5, 100, JT_DERIVA_MAX_S) == 110);    // 1,5 s: 10%
  assert(jt_velocidade(-0.15, 105, JT_DERIVA_MAX_S) == 105);   // ajustando: segue ate fechar
  assert(jt_velocidade(-0.05, 105, JT_DERIVA_MAX_S) == 100);   // fechou: 1x
  assert(jt_velocidade(0.2, 105, JT_DERIVA_MAX_S) == 95);      // passou do ponto: inverte
  assert(jt_velocidade(-2.5, 100, JT_DERIVA_MAX_S) == 100);    // acima da tolerancia: seek
  // Com velocidade, ate 5 s sem seek: 3 s atras = 15%.
  assert(jt_velocidade(-3.0, 100, JT_DERIVA_VEL_S) == 115);
  { JtRel r = { JT_TOCANDO, 100.0, 10000 };
    JtAcao a = jt_decidir(&r, 12000, 98.5, 1, 0, 99999, 1.2, JT_DERIVA_VEL_S);   // 3,5 s atras
    assert(a.acao == JT_NADA);
    a = jt_decidir(&r, 12000, 96.0, 1, 0, 99999, 1.2, JT_DERIVA_VEL_S);          // 6 s atras
    assert(a.acao == JT_BUSCAR); }
}

int main(void) {
  json();
  relogio();
  fonte();
  velocidade();
  puts("ok Watch Together: room messages, scheduled play, drift/seek/pause rules, speed nudge, release match");
  return 0;
}
