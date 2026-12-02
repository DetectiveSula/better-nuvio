# Local macOS renderer/regression builder. Separate TV objects prevent mode mixing.
import pathlib,subprocess,concurrent.futures,sys,os,shlex
os.chdir(pathlib.Path(__file__).resolve().parent.parent)
obj=pathlib.Path(os.getenv('REFINE_OBJ','/tmp/nuvio-refine-objects')); obj.mkdir(exist_ok=True)
flags=['-O1','-g','-Isrc','-I/opt/homebrew/include','-I/opt/homebrew/include/SDL2','-Wno-deprecated-declarations','-Wno-macro-redefined']
flags+=shlex.split(os.getenv('REFINE_FLAGS',''))
sources=[p for p in list(pathlib.Path('src').glob('*.c'))+list(pathlib.Path('src/dts').glob('*.c')) if p.name!='main.c']
newest=max(p.stat().st_mtime for p in pathlib.Path('src').rglob('*') if p.suffix in ('.h','.inc'))
def build(p):
 o=obj/(str(p).replace('/','_')+'.o')
 if os.getenv('REFINE_FORCE') or not o.exists() or max(p.stat().st_mtime,newest)>o.stat().st_mtime: subprocess.run(['cc',*flags,'-c',str(p),'-o',str(o)],check=True,stdout=subprocess.DEVNULL)
 return str(o)
with concurrent.futures.ThreadPoolExecutor(max_workers=6) as pool: objects=list(pool.map(build,sources))
for test in sys.argv[1:]:
 out=os.getenv('REFINE_PREFIX','/tmp/nuvio-refine-')+pathlib.Path(test).stem
 excluded=['src_detail.c.o'] if test.endswith('detalhe_glass_shot.c') else ['src_busca.c.o'] if test.endswith('busca_titulo.c') else ['src_tex_cache.c.o'] if pathlib.Path(test).stem in ['texfila','texbruto','tv_logo_retention'] else ['src_text.c.o'] if pathlib.Path(test).stem == 'tv_readability' else []
 subprocess.run(['cc',*flags,test,*[o for o in objects if pathlib.Path(o).name not in excluded],'-o',out,'-L/opt/homebrew/lib','-lSDL2','-lSDL2_image','-lSDL2_ttf','-lz','-framework','OpenGL'],check=True)
 print(out,flush=True)
