// Stage H Family Watching — Option D: avatar and name (top left), status pill
// (top right), title, "S2 E5 · 22m left" line, progress bar and a play/check
// icon over the bottom veil. Everything reads the FamCartao kept by
// familia_app.c, never the CatItem progress (the item stays neutral, so the
// details page under the current profile never sees another profile's state).
#include "familia_ui.h"
#include "familia.h"
#include "ajustes.h"
#include "badges.h"
#include "continuar.h"
#include "layout.h"
#include "text.h"
#include "tex_cache.h"
#include "svdesenho.h"
#include "juntosui.h"
#include "idioma.h"
#include <SDL2/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

int familia_perfil_do_item(const CatItem *ci) {
  if (!ci || strncmp(ci->socialSlug, "familia:", 8)) return 0;
  return atoi(ci->socialSlug + 8);
}

static void corDoPerfil(const char *hex, float *r, float *g, float *b) {
  unsigned v = 0x3B4252;
  if (hex && hex[0] == '#' && strlen(hex) >= 7) v = (unsigned)strtoul(hex + 1, NULL, 16) & 0xFFFFFF;
  *r = ((v >> 16) & 255) / 255.0f; *g = ((v >> 8) & 255) / 255.0f; *b = (v & 255) / 255.0f;
}

void familia_desenhar_cartao(const CatItem *ci, GfxRect r, float raio, float foco) {
  FamCartao c;
  char pilula[64], linha[96];
  int perfil = familia_perfil_do_item(ci);
  int estilo = ajustes_amigos_estilo();
  // Portrait/presence layouts keep TV-readable type rather than shrinking
  // every label with their narrower artwork.
  float esc = r.w / familia_estilo_largura(estilo);
  float pad = NV_CW_PAD * esc, largura = r.w - pad * 2;
  float legivel = txt_tv_ampliacao_ativa() ? 1.17f : 1.0f;
  // TV-SIZED LABELS (owner, 06/12/2026: "quite small on tv"): the name, the
  // status pill and the detail line are 26 px (were 21 / 21 / 23), the avatar
  // and the pill grow with them.
  float pilH = 38.0f * legivel, pilPad = 12.0f * legivel;
  if (!ci) return;
  if (!perfil || !familia_cartao_do_perfil(perfil, &c)) memset(&c, 0, sizeof c);
  gfx_veu_base(r, raio, NV_CW_VEU_F, NV_CW_VEU_A);

  familia_rotulos(c.perfil ? &c : NULL, (long long)time(NULL) * 1000LL,
                  pilula, sizeof pilula, linha, sizeof linha);
  if (c.aoVivo) snprintf(pilula, sizeof pilula, "%s", i18n("Assistindo agora"));
  TxtLinha lPil = pilula[0] && estilo != 3 && estilo != 5
      ? txt_linha_corta(TXT_DET_META_GEN, pilula, 238, 240, 244, 255, fmaxf(1, largura * 0.6f - pilPad * 2))
      : (TxtLinha){ 0 };
  float statusW = lPil.w > 0 ? (float)lPil.w + pilPad * 2 : 0;

  // Top left: who. A dark chip keeps the name legible over any artwork.
  if (c.perfil) {
    float d = 34.0f * esc * legivel, chipPad = 6.0f * esc * legivel;
    TxtLinha nome = txt_linha_corta(TXT_DET_META_GEN, c.nome, 245, 246, 248, 255, fmaxf(1, largura - statusW - 10 * esc - d - chipPad * 3));
    GfxRect chip = { r.x + pad, r.y + pad, d + chipPad * 3 + nome.w, d + chipPad * 2 };
    GfxRect disco = { chip.x + chipPad, chip.y + chipPad, d, d };
    GLuint foto = c.avatar[0] ? tex_obter_card(c.avatar, d * 2) : 0;
    float cr, cg, cb;
    badge_fundo_info(chip, 1.0f);
    corDoPerfil(c.cor, &cr, &cg, &cb);
    gfx_rect(disco, 0, GFX_DISCO, 0, 0, 0, 0, cr, cg, cb, 1);
    if (foto) {
      gfx_tex_aspect_atual = tex_aspecto(c.avatar);
      gfx_rect(disco, foto, GFX_AVATAR, 0, 0, 0, 0, 1, 1, 1, 1);
      gfx_tex_aspect_atual = 0;
    } else if (c.nome[0]) {
      char ini[8]; size_t z = 1;
      while (z < 4 && (c.nome[z] & 0xc0) == 0x80) z++;
      memcpy(ini, c.nome, z); ini[z] = 0;
      TxtLinha l = txt_linha(TXT_DET_META_GEN, ini, 250, 250, 252, 255);
      txt_desenhar(l, disco.x + (d - l.w) * 0.5f, disco.y + (d - l.h) * 0.5f);
    }
    txt_desenhar(nome, disco.x + d + chipPad, chip.y + (chip.h - nome.h) * 0.5f);
    // AO VIVO (Watch Together): o anel verde pulsando no rosto, o mesmo sinal
    // da fileira de amigos (svd_ponto_vivo: so alfa, 2 s por ciclo).
    if (c.aoVivo) {
      float p = ajustes_animacoes_reduzidas() ? 1.0f
              : 0.725f + 0.275f * cosf((float)(SDL_GetTicks() % 2000u) / 2000.0f * 6.2831853f);
      gfx_anel_fora(disco, 0.5f, 1.5f * esc, 2.5f * esc, SVD_VIVO_R, SVD_VIVO_G, SVD_VIVO_B, p);
    }
  }

  if (foco > 0.5f) juntosui_cartao_foco(r);   // a ilha do Join ancora aqui
  // EM FOCO E AO VIVO: o Join toma o lugar do selo (mockup 06a, aprovado em
  // 28/11/2026). OK no cartao abre "Entrar com <nome> / Abrir titulo".
  if (c.aoVivo && foco > 0.5f) {
    const char *rot = i18n("Juntar-se");
    int tinta = ajustes_tinta_foco();
    TxtLinha t = txt_linha(TXT_HERO_META, rot, tinta, tinta, tinta, 255);
    float h = 44.0f * esc, ic = 24.0f * esc, w = (float)t.w + ic + 52.0f * esc;
    GfxRect pr = { r.x + r.w - pad - w + 6.0f * esc, r.y + pad - 4.0f * esc, w, h };
    gfx_cor((GfxRect){ pr.x - 2, pr.y - 2, pr.w + 4, pr.h + 4 }, 0.5f, 0.07f, 0.07f, 0.08f, 1.0f);
    if (ajustes_vidro()) gfx_vidro_pilula_cheia(pr, 0.5f, 1.0f, 1.0f);
    else { float ar, ag, ab; ajustes_acento(&ar, &ag, &ab); gfx_cor(pr, 0.5f, ar, ag, ab, 1.0f); }
    gfx_icone((GfxRect){ pr.x + 22.0f * esc, pr.y + (h - ic) * 0.5f, ic, ic }, "pl_users",
              tinta / 255.0f, tinta / 255.0f, tinta / 255.0f, 1.0f);
    txt_desenhar(t, pr.x + 22.0f * esc + ic + 10.0f * esc, pr.y + (h - t.h) * 0.5f);
    pilula[0] = 0;
    statusW = 0;
  }
  // Top right: what kind of activity.
  if (pilula[0] && statusW > 0) {
    float chipH = 34.0f * esc * legivel + 12.0f * esc * legivel;   // the name chip's height
    GfxRect pr = { r.x + r.w - pad - statusW, r.y + pad + (chipH - pilH) * 0.5f, statusW, pilH };
    badge_fundo_info(pr, 1.0f);
    txt_desenhar(lPil, pr.x + pilPad, pr.y + (pilH - lPil.h) * 0.5f);
  }

  // Bottom: icon, title, detail line, progress.
  float ic = 34.0f * esc;
  float livre = largura - ic - 14.0f * esc;
  float base = r.y + r.h - (c.estado == FAM_EM_CURSO ? 26.0f : 18.0f) * esc;
  if (linha[0] && estilo != 5) {
    TxtLinha l = txt_linha_corta(TXT_SINOPSE_26, linha, 222, 226, 234, 255, livre);
    base -= l.h;
    txt_desenhar_alpha(l, r.x + pad, base, 1);
    base -= 4.0f * esc;
  }
  TxtLinha titulo = txt_linha_corta(TXT_CW_TITULO, ci->titulo, 247, 248, 250, 255, livre);
  base -= titulo.h;
  txt_desenhar_alpha(titulo, r.x + pad, base, 1);
  if (c.estado) {
    GfxRect ri = { r.x + r.w - pad - ic, r.y + r.h - (c.estado == FAM_EM_CURSO ? 26.0f : 18.0f) * esc - ic,
                   ic, ic };
    gfx_icone(ri, c.estado == FAM_EM_CURSO ? "aj_circle-play" : "aj_circle-check",
              0.97f, 0.97f, 0.98f, 0.95f);
  }
  if (c.estado == FAM_EM_CURSO && estilo != 5) {
    float h = NV_CW_BAR_H * esc, cheio = largura * (c.pct > 100 ? 1.0f : c.pct / 100.0f);
    GfxRect trilho = { r.x + pad, r.y + r.h - NV_CW_BAR_BOTTOM * esc - h, largura, h };
    if (cheio < h) cheio = h;
    gfx_cor(trilho, 0.5f, 1, 1, 1, 0.22f);
    gfx_cor((GfxRect){ trilho.x, trilho.y, cheio, h }, 0.5f, 0.96f, 0.965f, 0.98f, 0.98f);
  }
}
