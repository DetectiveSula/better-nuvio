#!/usr/bin/env python3
"""Integrate validated optimisations into an isolated Samsung Debug source tree.

The input is the frozen bootstrap source, with the repaired s90_auto.c copied
in. Production/shared checkouts are refused. No packaging or TV operations.
"""
from pathlib import Path
import difflib
import sys

root = Path(sys.argv[1]).resolve()
assert root.is_dir() and not any((p / '.git').exists() for p in (root, *root.parents))
patch = []
pending = []

def edit(name, pairs):
    path = root / name
    before = path.read_text()
    after = before
    for pair in pairs:
        old, new = pair[:2]
        count = pair[2] if len(pair)>2 else 1
        assert after.count(old) == count, (name, old[:100], after.count(old))
        after = after.replace(old, new)
    patch.extend(difflib.unified_diff(before.splitlines(True), after.splitlines(True),
                                    fromfile='a/' + name, tofile='b/' + name))
    pending.append((path,after))

edit('src/gfx.h', [
('void gfx_mini_comecar(GfxMini *m, float x0, float y0, float esc);', '''void gfx_mini_comecar(GfxMini *m, float x0, float y0, float esc);
/* Only if the first operation is an unconditional full-target opaque clear. */
void gfx_mini_comecar_opaco(GfxMini *m, float x0, float y0, float esc);
/* Conservative reuse guard: default SDR state, no transforms/nested targets. */
int gfx_composicao_estavel(void);''')])
edit('src/gfx.c', [
('void gfx_mini_comecar(GfxMini *m, float x0, float y0, float esc) {', '''int gfx_composicao_estavel(void) {
  return !miniAtiva && !snapAtivo && !giroOn && !gfxTr.on && escAtiva == 1.0f &&
         gfx_opacidade_grupo == 1.0f && gfx_osd_mult == 1.0f && gfx_hdr_ui == 1.0f &&
         gfx_hdr_output == 0 && !efeitosLeves && !efeitosMinimos && !gfx_modos_desligados;
}
static void miniComecar(GfxMini *m, float x0, float y0, float esc, int limpar) {'''),
('  S90_VOID("gfx.c:glClear",glClear(GL_COLOR_BUFFER_BIT));\n  // A miniatura e uma tela REAL',
 '  if (limpar) S90_VOID("gfx.c:glClear",glClear(GL_COLOR_BUFFER_BIT));\n  // A miniatura e uma tela REAL'),
('void gfx_mini_terminar(void) {', '''void gfx_mini_comecar(GfxMini *m, float x0, float y0, float esc) { miniComecar(m,x0,y0,esc,1); }
void gfx_mini_comecar_opaco(GfxMini *m, float x0, float y0, float esc) { miniComecar(m,x0,y0,esc,0); }
void gfx_mini_terminar(void) {''')])
edit('src/psestilos.c', [
('    gfx_mini_comecar(&parBaixa, 0.0f, 0.0f, (float)PAR_BAIXA_W / NV_TELA_W);', '''    /* The first layer operation clears the entire target opaque black. In
     * default state this supersedes the transparent mini clear exactly. */
    if (gfx_composicao_estavel())
      gfx_mini_comecar_opaco(&parBaixa, 0.0f, 0.0f, (float)PAR_BAIXA_W / NV_TELA_W);
    else
      gfx_mini_comecar(&parBaixa, 0.0f, 0.0f, (float)PAR_BAIXA_W / NV_TELA_W);''')])

text = (root / 'src/text.c').read_text()
deletions = [line for line in text.splitlines() if 'gfx_tex_esquecer(cache[' in line]
pairs = [
('#include <stdlib.h>', '#include <stdlib.h>\n#include <math.h>'),
('static Entrada cache[MAX_LINHAS];', '''static Entrada cache[MAX_LINHAS];
static unsigned long bordaRevisao;
static void bordaCacheLimpar(void);'''),
('static void limparCacheTexto(void) {', 'static void limparCacheTexto(void) {\n  bordaCacheLimpar();'),
('static GfxMini bordaMini;', '''static GfxMini bordaMini;
/* Four retained outline masks, at most 2 MiB total. The original scratch
 * path remains for transforms, unusual state, allocation/memory pressure. */
#define BORDA_CACHE_N 4
#define BORDA_CACHE_BYTES (2u * 1024u * 1024u)
static struct {
  GfxMini mini;
  TxtLinha linha;
  float key[4];
  unsigned long revisao, uso;
  int valido;
} bordaCache[BORDA_CACHE_N];
static unsigned long bordaUso;
static struct { GLuint tex; float x,y; unsigned long quadro; unsigned repeticoes; } bordaVisto[BORDA_CACHE_N];
static int bordaEstavel(GLuint tex, float x, float y) {
  int slot=-1, velho=0;
  for (int i=0;i<BORDA_CACHE_N;i++) {
    if (bordaVisto[i].tex==tex) {slot=i; break;}
    if (bordaVisto[i].quadro<bordaVisto[velho].quadro) velho=i;
  }
  if(slot<0)slot=velho;
  int igual=bordaVisto[slot].tex==tex && bordaVisto[slot].x==x && bordaVisto[slot].y==y;
  if (!igual || (bordaVisto[slot].quadro!=quadroTxt && bordaVisto[slot].quadro!=quadroTxt-1))
    bordaVisto[slot].repeticoes=1;
  else if (bordaVisto[slot].quadro!=quadroTxt && bordaVisto[slot].repeticoes<2)
    bordaVisto[slot].repeticoes++;
  bordaVisto[slot].tex=tex;bordaVisto[slot].x=x;bordaVisto[slot].y=y;bordaVisto[slot].quadro=quadroTxt;
  return bordaVisto[slot].repeticoes>=2;
}
static void bordaCacheLimpar(void) {
  memset(bordaVisto,0,sizeof bordaVisto);
  for (int i=0;i<BORDA_CACHE_N;i++) {
    gfx_mini_liberar(&bordaCache[i].mini);
    bordaCache[i].valido=0;
  }
}'''),
('  const float m = 4.f;  // margem para a estampa de +-2 e o canto AA', '''  /* Fractional/moving phases keep the original path instead of churning
   * retained targets. Exact layout pixels and animations remain unchanged. */
  if (!gfx_composicao_estavel() || floorf(x)!=x || floorf(y)!=y) { txtBordaSemCache(b,x,y,borda,alpha); return; }
  if (!bordaEstavel(b.tex,x,y)) { txtBordaSemCache(b,x,y,borda,alpha); return; }
  camadaAtualizar();
  const float m = 4.f;  // margem para a estampa de +-2 e o canto AA'''),
('  if (esc <= 0.0f || mw < 4 || mh < 4 || !gfx_mini_alvo(&bordaMini, mw, mh)) {', '''  GfxMini *alvo = &bordaMini;
  int slot = -1, reutilizar = 0;
  float key[4] = {x,y,esc,ESC_T};
#ifndef NV_BORDA_CACHE_DESLIGADO
  if (mw >= 4 && mh >= 4 && gfx_composicao_estavel()) {
    /* Cache only owned immutable text; caller-created textures retain the
     * original path. Revision changes before any cached GLuint is deleted. */
    int proprio = 0;
    for (int i=0;i<MAX_LINHAS;i++)
      if (cache[i].ocupado && cache[i].linha.tex == b.tex) { proprio=1; break; }
    if (proprio) {
      unsigned long oldest = ~0ul;
      size_t bytes = 0;
      for (int i=0;i<BORDA_CACHE_N;i++) {
        bytes += (size_t)bordaCache[i].mini.w * bordaCache[i].mini.h * 4;
        if (bordaCache[i].valido && bordaCache[i].revisao == bordaRevisao &&
            !memcmp(&bordaCache[i].linha,&b,sizeof b) && !memcmp(bordaCache[i].key,key,sizeof key)) {
          slot=i; reutilizar=1; break;
        }
        if (bordaCache[i].uso < oldest) { oldest=bordaCache[i].uso; slot=i; }
      }
      if (slot>=0 && !reutilizar && bytes - (size_t)bordaCache[slot].mini.w*bordaCache[slot].mini.h*4 +
          (size_t)mw*mh*4 > BORDA_CACHE_BYTES) slot=-1;
      if (slot>=0) alvo=&bordaCache[slot].mini;
    }
  }
#endif
  if (slot>=0 && !reutilizar) bordaCache[slot].valido=0;
  if (esc <= 0.0f || mw < 4 || mh < 4 || (!reutilizar && !gfx_mini_alvo(alvo, mw, mh))) {'''),
('  gfx_mini_comecar(&bordaMini, x - m, y - m, esc);\n  for (i = 0; i < 8; i++) txt_desenhar_alpha(b, x + dir[i][0] * 2.f, y + dir[i][1] * 2.f, 1.0f);\n  gfx_mini_terminar();\n  gfx_mini_desenhar(&bordaMini,', '''  if (!reutilizar) {
    gfx_mini_comecar(alvo, x - m, y - m, esc);
    for (i = 0; i < 8; i++) txt_desenhar_alpha(b, x + dir[i][0] * 2.f, y + dir[i][1] * 2.f, 1.0f);
    gfx_mini_terminar();
    if (slot>=0) {
      bordaCache[slot].linha=b; memcpy(bordaCache[slot].key,key,sizeof key);
      bordaCache[slot].revisao=bordaRevisao; bordaCache[slot].valido=1;
    }
  }
  if (slot>=0) bordaCache[slot].uso=++bordaUso;
  gfx_mini_desenhar(alvo,''')]
for line in dict.fromkeys(deletions):
    old='\n'+line+'\n'
    pairs.append((old, '\n'+line[:len(line)-len(line.lstrip())]+'bordaRevisao++;\n'+line+'\n',text.count(old)))
head='void txt_desenhar_borda(TxtLinha b, float x, float y, int borda, float alpha) {'
start=text.index(head)
end=text.index('\nvoid txt_desenhar_tom(',start)
reference=text[start:end].replace('void txt_desenhar_borda(', 'static void txtBordaSemCache(')
pairs.append((head,reference+'\n\n'+head))
edit('src/text.c', pairs)

edit('src/cachearte.c', [
(' pthread_mutex_lock(&s_idx_mtx);NvEnt *entry=*idx_achar(base_name(path));',
 ' if(pthread_mutex_trylock(&s_idx_mtx))return -1;NvEnt *entry=*idx_achar(base_name(path));')])
edit('src/tex_cache.c', [
('  if(s90_feature(S90_FILE_INDEX) && cachearte_nativo_indice_pronto()) {\n    if(s90_cache_file(local)>0) return local;\n  } else {', '''  if(s90_feature(S90_FILE_INDEX)) {
    int known=s90_cache_file(local);
    /* Startup or a busy index is pending, never a synchronous disk fallback
     * or a missing-file signal. Existing decode/download workers fill it. */
    if(known<0) {
      /* Keep normal worker demand alive during startup/lock contention, but
       * do not mistake an unknown index for an evicted GIF. */
      pedidoArquivo=tetoDoHeroi();
      tex_obter_limite(url,128,0,0);
      pedidoArquivo=0;
      return NULL;
    }
    if(known>0)return local;
  } else {''')])
edit('src/home.c', [
('          if(gcFoco.anima<=0) { motivo=gcFoco.motivoArq;',
 '          if(gcFoco.anima<0) motivo=GC_ARQ_AINDA;\n          else if(gcFoco.anima==0) { motivo=gcFoco.motivoArq;')])
edit('src/s90_lab.c', [
('static atomic_uint config=8,serial=0,saved=0,holdUntil=0;', '''/* Quality-preserving work admission defaults for this isolated Debug core.
 * Existing runtime controls retain the exact original path as fallback. */
static atomic_uint config=8|1|2|4,serial=0,saved=0,holdUntil=0;''')])
for path,after in pending:
    path.write_text(after)
print(''.join(patch), end='')
