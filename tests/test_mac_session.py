from pathlib import Path
import os, shutil, subprocess, tempfile, time, signal
source=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as d:
 root=Path(d); (root/'scripts').mkdir(); (root/'build/native').mkdir(parents=True); (root/'bin').mkdir()
 shutil.copy(source/'scripts/dev-local.sh',root/'scripts/dev-local.sh')
 def script(path,content):
  path.write_text('#!/bin/bash\n'+content+'\n');path.chmod(0o755)
 script(root/'bin/pgrep','exit 1')
 script(root/'bin/shasum','if [ "$2" = 1 ]; then echo "ca33f4348c2c05dd330d37b97e2c5a69531dfe87  $3"; else echo "hash  $3"; fi')
 script(root/'retroarch','echo progress > "$(dirname "$2")/game.srm"; trap "exit 0" TERM; while :; do sleep 0.1; done')
 script(root/'build/native/retro-canvas','sleep "${FAKE_WAIT:-0.3}"; exit "${FAKE_STATUS:-0}"')
 (root/'game.gba').write_text('rom');(root/'core').write_text('core');(root/'save.srm').write_text('original')
 env={**os.environ,'PATH':str(root/'bin')+':'+os.environ['PATH'],'RETROARCH':str(root/'retroarch'),'RETROARCH_CORE':str(root/'core')}
 def run(args=(), status=0, extra=None):
  p=subprocess.run(['bash','scripts/dev-local.sh','game.gba','--save','save.srm',*args],cwd=root,env={**env,**(extra or {})},capture_output=True,text=True,timeout=10)
  assert p.returncode==status,(p.returncode,p.stdout,p.stderr)
  return p.stdout+p.stderr
 def sessions():return list((root/'local/runs/sessions').iterdir())
 o=run();assert not sessions() and 'Session cleaned' in o
 o=run(['--keep-session']);assert len(sessions())==1 and 'Session preserved' in o;shutil.rmtree(sessions()[0])
 o=run(['--export-save','export.srm']);assert (root/'export.srm').read_text().strip()=='progress' and not sessions()
 o=run(['--export-save','export.srm'],status=1);assert len(sessions())==1 and (root/'export.srm').read_text().strip()=='progress';shutil.rmtree(sessions()[0])
 o=run(status=7,extra={'FAKE_STATUS':'7'});assert len(sessions())==1 and 'Session preserved' in o;shutil.rmtree(sessions()[0])
 p=subprocess.Popen(['bash','scripts/dev-local.sh','game.gba','--save','save.srm'],cwd=root,env={**env,'FAKE_WAIT':'1'},stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
 time.sleep(.5);p.send_signal(signal.SIGTERM);out,_=p.communicate(timeout=5);assert p.returncode==143 and len(sessions())==1,(p.returncode,out)
 assert (root/'save.srm').read_text()=='original'
 print('PASS: success cleanup, keep, save export, overwrite refusal, failure and interruption preserve sessions')
