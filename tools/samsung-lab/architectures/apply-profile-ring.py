#!/usr/bin/env python3
"""Apply a separate, opt-in presentation experiment to a disposable source tree.

Never edits a Git checkout. The installed/stable source and default behaviour
are unchanged. Extra two 1280x720 RGBA targets cost ~7.03 MiB before driver costs.
This is bounded resource renaming, not a guarantee that GPU work has completed.
"""
from pathlib import Path
import difflib
import sys

root = Path(sys.argv[1]).resolve()
assert root.is_dir() and not any((p / '.git').exists() for p in (root, *root.parents))
patch = []

def edit(name, substitutions):
    path = root / name
    before = path.read_text()
    after = before
    for old, new in substitutions:
        assert after.count(old) == 1, (name, old[:80])
        after = after.replace(old, new)
    patch.extend(difflib.unified_diff(before.splitlines(True), after.splitlines(True),
                                    fromfile='a/' + name, tofile='b/' + name))
    path.write_text(after)

edit('src/gfx.h', [('void gfx_vidro_fora_do_hash(int ligado);',
'''void gfx_vidro_fora_do_hash(int ligado);
/* Lab-only scope: physical texture dependency stays real; only backdrop hash
 * identity uses a stable logical source. Caller still invalidates content. */
void gfx_lab_vidro_identidade(GLuint physical, GLuint logical);''')])
edit('src/gfx.c', [
('static int vidroForaHash;', '''static int vidroForaHash;
static GLuint labVidroPhysical, labVidroLogical;
void gfx_lab_vidro_identidade(GLuint physical, GLuint logical) {
  labVidroPhysical = physical; labVidroLogical = logical;
}'''),
('int e[9] = { (int)modo, (int)tex, recorteAtivo,',
 'int e[9] = { (int)modo, (int)(tex && tex == labVidroPhysical ? labVidroLogical : tex), recorteAtivo,')])
edit('src/psestilos.c', [
('static GfxMini parBaixa;', '''static GfxMini parBaixa;
#ifdef NV_LAB_PROFILE_RING
/* Experimental opt-in build only. Never change dimensions, shaders or time.
 * Allocation failure sticks to the original target until process restart. */
static GfxMini parExtras[2];
static unsigned parNext;
static int parRingFailed;
static GfxMini *parAlvo(void) {
  if (!parRingFailed) {
    for (int i=0;i<2;i++) if (!gfx_mini_alvo(&parExtras[i], PAR_BAIXA_W, PAR_BAIXA_H)) {
      parRingFailed=1;
      for (int k=0;k<2;k++) gfx_mini_liberar(&parExtras[k]);
      return &parBaixa;
    }
    unsigned slot=parNext++%3;
    return slot ? &parExtras[slot-1] : &parBaixa;
  }
  return &parBaixa;
}
#else
static GfxMini *parAlvo(void) { return &parBaixa; }
#endif'''),
('    unsigned a = parAssinatura(c, alfa);',
 '    GfxMini *alvo = parAlvo();\n    unsigned a = parAssinatura(c, alfa);'),
('gfx_mini_comecar(&parBaixa, 0.0f,', 'gfx_mini_comecar(alvo, 0.0f,'),
('    gfx_mini_desenhar(&parBaixa, (GfxRect){ 0, 0, NV_TELA_W, NV_TELA_H }, 0.0f, 1.0f);',
'''    gfx_lab_vidro_identidade(alvo->tex, parBaixa.tex);
    gfx_mini_desenhar(alvo, (GfxRect){ 0, 0, NV_TELA_W, NV_TELA_H }, 0.0f, 1.0f);
    gfx_lab_vidro_identidade(0, 0);''')])
print(''.join(patch), end='')
