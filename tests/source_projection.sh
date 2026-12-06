#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d /tmp/nuvio-source-projection.XXXXXX);trap 'rm -rf "$work"' EXIT
python3 - "$work/test.c" <<'PY'
from pathlib import Path
import sys
s=Path('src/streams.c').read_text();a=s.index('static void montarLimpo(');b=s.index('static int duplicadosFechado(',a)
prefix=r'''
#include "source_duplicate.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static int canalFolha,filtro,nOrdem,n,folhaAuto;
static unsigned listaGeracao=1,dupGeneration;
static Stream *lista;static int *ordem,*dupRoot,*dupCount,*dupRows,*dupSlots;
static int dupCap,dupSlotCap,dupExpanded=-1;static float alturaTotal;static int secN[8];
static int allocations,failAt;
static void *allocation(size_t bytes){allocations++;return failAt==allocations?NULL:malloc(bytes);}
static int comparisons;
static int compare(const Stream *a,const Stream *b){comparisons++;return source_duplicate_same(a,b);}
#define malloc allocation
#define source_duplicate_same compare
static void porLinha(int i,float *y,int automatic){(void)automatic;ordem[nOrdem++]=i;*y+=140;}
static float medirDicaTorrents(void){return 0;}
static int addonOrder;
static int ordemDoAddon(void){return addonOrder;}
static int ajustes_fonte_ordem_addon(void){return 0;}
'''
suffix=r'''
#undef malloc
#undef source_duplicate_same
static void reset(int count){nOrdem=count;for(int k=0;k<count;k++)ordem[k]=k;}
int main(void){
 n=1024;lista=calloc(n,sizeof *lista);ordem=calloc(n,sizeof *ordem);assert(lista&&ordem);
 for(int k=0;k<n;k++){lista[k].fileIdx=-1;snprintf(lista[k].url,sizeof lista[k].url,"https://fixture.invalid/video/%d",k/4);}
 folhaAuto=7;reset(n);montarLimpo(0);assert(nOrdem==256&&ordem[0]==7&&dupCount[7]==4);assert(comparisons<16*n);
 addonOrder=1;reset(n);montarLimpo(0);assert(nOrdem==256&&ordem[0]==0);addonOrder=0;
 int previous=allocations;reset(n);montarLimpo(0);assert(allocations==previous);
 dupExpanded=7;reset(n);montarLimpo(0);assert(nOrdem==259&&ordem[0]==7&&ordem[1]==4&&ordem[2]==5&&ordem[3]==6);
 listaGeracao++;reset(n);montarLimpo(0);assert(dupExpanded==-1&&nOrdem==256);
 // Metadata differences never disappear, despite an equal playable URL.
 snprintf(lista[0].audioIdiomas,sizeof lista[0].audioIdiomas,"fr");reset(n);montarLimpo(0);assert(nOrdem==257);
 // Reallocation failure retains all source rows and clears obsolete group maps.
 dupCap=1;failAt=allocations+2;reset(n);montarLimpo(0);assert(nOrdem==n&&!dupRoot&&!dupCount&&!dupRows&&!dupSlots);
 failAt=0;reset(n);montarLimpo(0);assert(nOrdem==257);
 for(int k=0;k<n;k++){lista[k].url[0]=0;lista[k].fileIdx=-1;}comparisons=0;
 reset(n);montarLimpo(0);assert(nOrdem==n&&comparisons==0);
 free(dupRoot);free(dupCount);free(dupRows);free(dupSlots);free(ordem);free(lista);
 puts("PASS actual Sources projection ASan/UBSan: 1024 sources, verified groups, recommendation pinning, stable expansion, generation reset, track differences, cached allocation and OOM recovery");
}
'''
Path(sys.argv[1]).write_text(prefix+s[a:b]+suffix)
PY
cc -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -Isrc -I/opt/homebrew/include "$work/test.c" -o "$work/test"
"$work/test"
