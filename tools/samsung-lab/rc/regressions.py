#!/usr/bin/env python3
"""Offline functional matrix. Only fixture scripts, never device commands."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import json,os,subprocess,sys,time
tree,output=map(Path,sys.argv[1:3]);output.mkdir(parents=True,exist_ok=True)
tests=['progresso','syncprog','prog_lote','bnaccount','tpk_account_poll','gif','gifwebp','gifcolecao',
       'tex_memory','tex_resize_integer','tpk_lifecycle','tpk-responsive','tpk-trailer-audio','tpk-vod-end',
       'tpk_aspecto','synccolecoes','sync_resumo_corrida','settings_sync_auto','tex_nonblocking','tpk_player_cadence']
def run(name):
 path=tree/'tests'/(name+'.sh');assert path.exists(),path
 log=output/(name+'.log');start=time.monotonic()
 env=dict(os.environ,GIT_DIR=str(Path.cwd()/'.git'),SANITIZE='1',PYTHONPYCACHEPREFIX='/tmp/nuvio-samsung-pycache',DOTNET_CLI_TELEMETRY_OPTOUT='1')
 with log.open('w') as stream:
  try:
   p=subprocess.run(['bash',str(path)],cwd=tree,env=env,stdout=stream,stderr=subprocess.STDOUT,timeout=360)
   result={'test':name,'exit_code':p.returncode,'seconds':round(time.monotonic()-start,3),'log':str(log)}
  except subprocess.TimeoutExpired:result={'test':name,'exit_code':124,'seconds':360,'log':str(log)}
 os.chmod(log,0o600);print(json.dumps(result),flush=True);return result
with ThreadPoolExecutor(max_workers=2) as pool:results=list(pool.map(run,tests))
(output/'results.json').write_text(json.dumps(results,indent=2)+'\n')
sys.exit(any(r['exit_code'] for r in results))
