// WATCH TOGETHER DE PONTA A PONTA: uma TV (o juntos.c de verdade) com um
// player de mentira, falando com a regra de verdade da sala
// (tests/juntos_e2e.mjs). Duas destas rodam juntas: "host" e "guest".
// Cada uma segue um roteiro e confere, em pontos marcados, o que a outra
// fez — pausa, seek, espera por quem esta no buffer — pelo relogio da sala.
//
//   bash tests/juntos_e2e.sh
#include "juntos.h"
#include "juntos_sync.h"
#include <SDL2/SDL.h>
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static int sock, host, falhas;
static const char *quem;
static void sair(const char *m) { (void)m; }
static void mandar(const char *msg) {
  char b[2200];
  int n = snprintf(b, sizeof b, "%s\n", msg);
  if (write(sock, b, (size_t)n) != n) { perror("write"); exit(2); }
}
static char rx[65536];
static size_t nrx;
static void receber(void) {
  ssize_t r;
  while ((r = read(sock, rx + nrx, sizeof rx - 1 - nrx)) > 0) nrx += (size_t)r;
  for (;;) {
    char *nl = memchr(rx, '\n', nrx);
    if (!nl) break;
    *nl = 0;
    juntos_teste_mensagem(rx);
    size_t usado = (size_t)(nl - rx) + 1;
    memmove(rx, rx + usado, nrx - usado);
    nrx -= usado;
  }
}

static double pos, alvo;
static int tocando;
static Uint32 carregaAte;

static void conferir(double t, int ok, const char *o) {
  printf("[%s %5.1fs] %s %s (pos %.1f alvo %.1f tocando %d estado %d)\n", quem, t, ok ? "ok  " : "FALHA", o,
         pos, juntos_teste_alvo(), tocando, juntos_teste_estado());
  if (!ok) falhas++;
}

int main(int argc, char **argv) {
  struct sockaddr_in a;
  Uint32 inicio, antes;
  int marcos = 0;
  quem = argc > 1 ? argv[1] : "host";
  host = !strcmp(quem, "host");
  SDL_Init(SDL_INIT_TIMER);
  sock = socket(AF_INET, SOCK_STREAM, 0);
  memset(&a, 0, sizeof a);
  a.sin_family = AF_INET;
  a.sin_port = htons((unsigned short)(argc > 2 ? atoi(argv[2]) : 7788));
  inet_pton(AF_INET, "127.0.0.1", &a.sin_addr);
  if (connect(sock, (struct sockaddr *)&a, sizeof a) != 0) { perror("connect"); return 2; }
  dprintf(sock, "{\"papel\":\"%s\"}\n", quem);
  fcntl(sock, F_SETFL, O_NONBLOCK);
  (void)sair;

  juntos_iniciar();
  // Como no app: o player abre o titulo, e so depois a sala existe.
  juntos_player_abriu("tt7660850:3:4", "The Bear", "");
  juntos_teste_sala(host ? "nuvio:aaa:2" : "nuvio:aaa", host);
  juntos_teste_saida(mandar);
  // O anfitriao ja estava tocando quando a sala abriu; o convidado abre a
  // fonte dele (1,5 s carregando) do zero.
  if (host) { pos = 100; tocando = 1; }
  else { pos = 0; tocando = 0; carregaAte = SDL_GetTicks() + 1500; }

  inicio = antes = SDL_GetTicks();
  for (;;) {
    Uint32 agora = SDL_GetTicks();
    double t = (agora - inicio) / 1000.0, dt = (agora - antes) / 1000.0;
    int carregando, acao;
    antes = agora;
    if (t > 62.0) break;
    receber();
    carregando = carregaAte && (int)(agora - carregaAte) < 0;
    if (!carregando) carregaAte = 0;
    // Como o player: a velocidade que a sala pede (deriva pequena) vale aqui.
    if (!carregando && tocando) pos += dt * (juntos_velocidade() ? juntos_velocidade() : 100) / 100.0;

    // ---- o roteiro: a PESSOA mexendo no controle ----
    if (host && marcos == 0 && t >= 8) { marcos++; tocando = 0; juntos_local_pausa(1, pos); }
    if (host && marcos == 1 && t >= 11) { marcos++; tocando = 1; juntos_local_pausa(0, pos); }
    if (host && marcos == 2 && t >= 14) { marcos++; pos = 600; carregaAte = agora + 800; juntos_local_busca(600); }
    // O convidado trava no buffer por 6 s (o servidor espera 3 s, depois pausa
    // todos). Aos 50 s: quem entrou no meio ou foi levado por um seek "alcanca"
    // por 30 s (logica.js, estavelMs) e nesse meio a sala nao espera por ele.
    if (!host && marcos == 0 && t >= 50) { marcos++; carregaAte = agora + 6000; }
    // Reacao da TV: o anfitriao manda palmas; chega nas duas (o servidor ecoa a todos).
    { static int reagiu; if (host && !reagiu && t >= 30) reagiu = juntos_reagir("palmas"); }

    acao = juntos_player_quadro(pos, 3000, tocando, carregaAte != 0, 0, &alvo);
    juntos_aplicando(1);
    if (acao == JT_TOCAR) tocando = 1;
    else if (acao == JT_PAUSAR) tocando = 0;
    else if (acao == JT_BUSCAR) { pos = alvo; carregaAte = agora + 800; }
    juntos_aplicando(0);

    // ---- o que se espera ver, nas duas TVs ----
    { static int feito[16];
#define MARCO(i, quando, cond, texto) if (!feito[i] && t >= (quando)) { feito[i] = 1; conferir(t, (cond), texto); }
      double erro = fabs(pos - juntos_teste_alvo());
      MARCO(0, 6, juntos_teste_estado() == JT_TOCANDO && tocando && erro < 1.0, "tocando juntos no relogio da sala");
      MARCO(1, 10, juntos_teste_estado() == JT_PAUSADO && !tocando && erro < 1.0, "pausa do anfitriao chegou a todos");
      MARCO(2, 13, juntos_teste_estado() == JT_TOCANDO && tocando, "play do anfitriao chegou a todos");
      MARCO(3, 20, tocando && pos > 600 && erro < 1.0, "seek para 600 s seguido por todos");
      { char de[96], k[16]; Uint32 idade;
        MARCO(7, 31.5, juntos_reacao(0, de, sizeof de, k, sizeof k, &idade) && !strcmp(k, "palmas") &&
                       !strcmp(de, "nuvio:aaa:2"), "reacao da TV do anfitriao chegou (palmas)"); }
      MARCO(4, 48, tocando && erro < 0.3, "estaveis antes do buffer: deriva fechada pela velocidade");
      if (host) {
        char n[64]; int s = 0, tot = 0;
        MARCO(5, 54.5, juntos_teste_estado() == JT_ESPERANDO && !tocando &&
                       juntos_esperando(n, sizeof n, &s, &tot) && !strcmp(n, "Henrique") && tot == 20,
              "convidado no buffer: a sala espera por ele (Waiting for Henrique)");
      }
      MARCO(6, 60, juntos_teste_estado() == JT_TOCANDO && tocando && erro < 1.5, "buffer acabou: todos tocando de novo");
    }
    SDL_Delay(40);
  }
  printf("[%s] %s (%d falha(s))\n", quem, falhas ? "FALHOU" : "ok", falhas);
  return falhas ? 1 : 0;
}
