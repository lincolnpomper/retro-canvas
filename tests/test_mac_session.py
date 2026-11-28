from pathlib import Path
import json, os, re, shutil, subprocess, tempfile, time, signal
source=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as d:
 root=Path(d); (root/'scripts/internal').mkdir(parents=True); (root/'build/native').mkdir(parents=True); (root/'bin').mkdir()
 shutil.copy(source/'scripts/run-game-macos.sh',root/'scripts/run-game-macos.sh')
 settings=(source/'scripts/internal/settings.py').read_text().replace("path = path or Path.home() / 'Library/Application Support/Retro Canvas/settings.json'",f'path = path or Path({str(root / "settings.json")!r})')
 (root/'scripts/internal/settings.py').write_text(settings)
 def script(path,content):
  path.write_text('#!/bin/bash\n'+content+'\n');path.chmod(0o755)
 script(root/'scripts/build-macos.sh',"[ \"$1\" = --app-only ] || exit 1; echo built >> build-check.log")
 script(root/'bin/pgrep','exit 1')
 script(root/'bin/shasum','if [ "$2" = 1 ]; then echo "${FAKE_ROM_SHA:-ca33f4348c2c05dd330d37b97e2c5a69531dfe87}  $3"; else echo "hash  $3"; fi')
 script(root/'retroarch','mkdir -p "$(dirname "$2")/Snes9x"; if [ "${FAKE_CORE_CONTENT:-0}" = 1 ]; then echo state > "$(dirname "$2")/Snes9x/game.state"; fi; echo progress > "${5%.*}.srm"; trap "exit 0" TERM; while :; do sleep 0.1; done')
 script(root/'build/native/retro-canvas','printf "%s\\n" "$@" > companion-args.log; sleep "${FAKE_WAIT:-0.3}"; exit "${FAKE_STATUS:-0}"')
 (root/'game.gba').write_text('rom');(root/'cores').mkdir();(root/'cores/mgba_libretro.dylib').write_text('core');(root/'cores/snes9x_libretro.dylib').write_text('core');(root/'save.srm').write_text('original')
 (root/'settings.json').write_text(json.dumps({'workspace':str(root), 'retroarch':str(root/'retroarch'), 'retroarch_cores':str(root/'cores'), 'test_sessions':str(root/'session data')}))
 env={**os.environ,'PATH':str(root/'bin')+':'+os.environ['PATH']}
 help_result=subprocess.run(['bash','scripts/run-game-macos.sh','--help'],cwd=root,env=env,capture_output=True,text=True,timeout=5)
 assert help_result.returncode==0 and '--save FILE' in help_result.stdout and 'Examples:' in help_result.stdout
 def run(args=(), status=0, extra=None):
  p=subprocess.run(['bash','scripts/run-game-macos.sh','game.gba','--save','save.srm',*args],cwd=root,env={**env,**(extra or {})},capture_output=True,text=True,timeout=10)
  assert p.returncode==status,(p.returncode,p.stdout,p.stderr)
  return p.stdout+p.stderr
 def sessions():return sorted((root/'session data').glob('session-*'))
 o=run();assert len(sessions())==1 and 'Session preserved' in o
 assert (root/'build-check.log').read_text().strip()=='built'
 session=sessions()[0];assert re.fullmatch(r'session-\d{8}-\d{6}-\d{6}-[a-z0-9_]{8}',session.name),session
 assert (session/'gba-metroid-fusion.gba').read_text()=='rom' and (session/'gba-metroid-fusion.srm').read_text().strip()=='progress'
 assert not (session/'Snes9x').exists() and (session/'captures').is_dir()
 cfg=(session/'retroarch.cfg').read_text();assert f'screenshot_directory = "{session}/captures"' in cfg and 'sort_savestates_enable = "false"' in cfg
 assert 'video_gpu_screenshot = "true"' in cfg
 assert 'aspect_ratio_index = "21"' in cfg and 'video_scale_integer = "true"' in cfg
 shutil.rmtree(session)
 (root/'my layout.json').write_text('{"profile":"gba-metroid-fusion"}')
 run(['--layout','my layout.json'])
 session=sessions()[0]
 assert (session/'layout-path.txt').read_text().strip()==str((root/'my layout.json').resolve())
 assert '--layout\n'+str((root/'my layout.json').resolve())+'\n' in (root/'companion-args.log').read_text()
 shutil.rmtree(session)
 (root/'my layout.json').write_text('{"profile":"snes-super-metroid"}')
 o=run(['--layout','my layout.json'],status=1)
 assert 'Layout profile does not match' in o and not sessions()
 o=run(extra={'FAKE_ROM_SHA':'c25b145e37456171ada4b0d440bf88a19f4d509f'})
 session=sessions()[0]
 assert (session/'profile-id.txt').read_text().strip()=='gba-fire-emblem-sacred-stones'
 assert 'not all fields and transitions are validated' in o
 shutil.rmtree(session)
 o=run(extra={'FAKE_ROM_SHA':'da957f0d63d14cb441d215462904c4fa8519c613'})
 session=sessions()[0];cfg=(session/'retroarch.cfg').read_text()
 assert 'aspect_ratio_index = "0"' in cfg and 'video_scale_integer = "false"' in cfg
 assert (session/'game-geometry.txt').read_text().strip()=='299 224 1'
 shutil.rmtree(session)
 o=run(['--expected-profile','snes-super-metroid'],status=1)
 assert 'does not match the selected game' in o and not sessions()
 o=run(['--expected-profile','gba-metroid-fusion'])
 assert len(sessions())==1
 shutil.rmtree(sessions()[0])
 o=run(extra={'FAKE_CORE_CONTENT':'1'});assert (sessions()[0]/'Snes9x/game.state').read_text().strip()=='state';shutil.rmtree(sessions()[0])
 o=run(['--discard-session']);assert not sessions() and 'Session cleaned' in o
 o=run(['--discard-session','--export-save','export.srm']);assert (root/'export.srm').read_text().strip()=='progress' and not sessions()
 o=run(['--discard-session','--export-save','export.srm'],status=1);assert len(sessions())==1 and (root/'export.srm').read_text().strip()=='progress';shutil.rmtree(sessions()[0])
 o=run(['--discard-session'],status=7,extra={'FAKE_STATUS':'7'});assert len(sessions())==1 and 'Session preserved' in o;shutil.rmtree(sessions()[0])
 p=subprocess.Popen(['bash','scripts/run-game-macos.sh','game.gba','--save','save.srm','--discard-session'],cwd=root,env={**env,'FAKE_WAIT':'1'},stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
 time.sleep(.5);p.send_signal(signal.SIGTERM);out,_=p.communicate(timeout=5);assert p.returncode==143 and len(sessions())==1,(p.returncode,out)
 assert (root/'save.srm').read_text()=='original'
 print('PASS: preserved sessions, discard, save export, overwrite refusal, failure and interruption')
