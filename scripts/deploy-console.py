#!/usr/bin/env python3
"""Build Linux ARM64 and install a separate game-specific test Port over SSH."""
import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import tarfile
import tempfile
import uuid
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
GAMES={
    'super-metroid':dict(profile='super-metroid',package='super-metroid',title='Super Metroid',core='snes9x',ext='sfc',
        saves=[]),
    'metroid-fusion':dict(profile='metroid-fusion',package='metroid-fusion',title='Metroid Fusion',core='mgba',ext='gba',
        saves=['/storage/roms/saves/retroarch/gba/Metroid - Fusion (U)(GBANow).srm']),
    'mario-world':dict(profile='super-mario-world',package='super-mario-world',title='Super Mario World',core='snes9x',ext='sfc',
        saves=['/storage/roms/saves/retroarch/snes/Super Mario World (U).srm']),
}


def run(args,**kwargs):
    return subprocess.run([str(a) for a in args],check=True,**kwargs)


def check_arm64(binary):
    header=binary.read_bytes()[:20]
    if len(header)!=20 or header[:6]!=b'\x7fELF\x02\x01' or int.from_bytes(header[18:20],'little')!=183:
        raise ValueError('Expected a Linux ARM64 ELF executable, not a Mac/Windows binary')


def build(image):
    if not shutil.which('docker'):raise ValueError('Install and start Docker Desktop (Linux containers) to build; alternatively use --binary FILE')
    if subprocess.run(['docker','image','inspect',image],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL).returncode:
        run(['docker','build','--platform','linux/arm64','-t',image,ROOT/'tools/rocknix'])
    container=None
    with tempfile.TemporaryDirectory(prefix='companion-build-') as folder:
        source=Path(folder)/'source';source.mkdir()
        shutil.copy2(ROOT/'CMakeLists.txt',source)
        for name in ('src','third_party'):shutil.copytree(ROOT/name,source/name)
        try:
            command='set -eu\ncmake -S /companion-source -B /companion-build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DLUA_LIBRARY=/usr/lib/aarch64-linux-gnu/liblua5.4.a\ncmake --build /companion-build --target retro-canvas -j4'
            container=subprocess.check_output(['docker','create','--platform','linux/arm64','--network','none','--entrypoint','sh',image,'-c',command],text=True).strip()
            run(['docker','cp',str(source),container+':/companion-source'])
            run(['docker','start','-a',container])
            output=ROOT/'build/rocknix';output.mkdir(parents=True,exist_ok=True)
            run(['docker','cp',container+':/companion-build/retro-canvas',str(output/'retro-canvas')])
        finally:
            if container:subprocess.run(['docker','rm','-f',container],stdout=subprocess.DEVNULL)
    return ROOT/'build/rocknix/retro-canvas'


def resolve_game(game):
    # Keep the original Mario shorthand while using profile IDs for discovery.
    profile_id = 'super-mario-world' if game == 'mario-world' else game
    if not re.fullmatch(r'[a-z0-9]+(?:-[a-z0-9]+)*', profile_id):
        raise ValueError('Invalid game ID; use lowercase letters, numbers and hyphens')
    matches = [system for system in ('gba', 'snes')
               if (ROOT/'profiles'/system/(profile_id+'.json')).is_file()
               or (ROOT/'assets'/system/profile_id).is_dir()]
    if not matches:
        raise ValueError(f'Game {game!r} not found in profiles/ or assets/')
    if len(matches) != 1:
        raise ValueError(f'Game {game!r} exists in multiple systems: {", ".join(matches)}')
    system = matches[0]
    profile_path = ROOT/'profiles'/system/(profile_id+'.json')
    assets = ROOT/'assets'/system/profile_id
    required = [profile_path, assets/'layout.json', assets/'components.json',
                ROOT/'assets/shared/font.png', ROOT/'scripts/internal/test-console.sh',
                ROOT/'tools/rocknix/install-test-port.py']
    missing = [p for p in required if not p.is_file()]
    profile = {}
    if profile_path.is_file():
        profile = json.loads(profile_path.read_text(encoding='utf-8'))
        interpreter = profile.get('interpreter')
        if interpreter:
            if not isinstance(interpreter, str) or Path(interpreter).name != interpreter or not interpreter.endswith('.lua'):
                raise ValueError('Invalid interpreter filename')
            path = profile_path.parent/interpreter
            if not path.is_file(): missing.append(path)
    components_path = assets/'components.json'
    if components_path.is_file():
        components = json.loads(components_path.read_text(encoding='utf-8')).get('components', {})
        for component in components.values():
            for key in ('file', 'empty_file'):
                name = component.get(key)
                if name:
                    path = assets/name
                    if not path.is_file(): missing.append(path)
    if missing:
        raise ValueError('Missing required files for '+game+':\n'+'\n'.join('  '+str(p) for p in dict.fromkeys(missing)))
    if profile.get('id') != profile_id or not profile.get('sha1'):
        raise ValueError(f'Invalid profile {profile_path}: expected matching id and SHA-1')
    title = profile.get('title', profile_id)
    if not isinstance(title, str) or not title or '/' in title or '\n' in title or '\r' in title:
        raise ValueError('Invalid game title in profile')
    defaults = GAMES.get(game, GAMES.get(profile_id, {}))
    return dict(system=system, profile=profile_id, package=profile_id, title=title,
                ext='gba' if system == 'gba' else 'sfc', core='mgba' if system == 'gba' else 'snes9x',
                saves=defaults.get('saves', []))


def bundle(output,binary,game):
    info=resolve_game(game)
    system = info['system']
    with tarfile.open(output,'w:gz') as archive:
        archive.add(binary,arcname='bin/retro-canvas')
        archive.add(ROOT/'assets'/system/info['package'],arcname='assets/'+system+'/'+info['package'])
        archive.add(ROOT/'assets/shared',arcname='assets/shared')
        archive.add(ROOT/'profiles'/system/(info['profile']+'.json'),arcname='profiles/'+system+'/'+info['profile']+'.json')
        profile=json.loads((ROOT/'profiles'/system/(info['profile']+'.json')).read_text())
        if 'interpreter' in profile:
            name=profile['interpreter']
            if Path(name).name != name or not name.endswith('.lua'):
                raise ValueError('Invalid interpreter filename')
            archive.add(ROOT/'profiles'/system/name,arcname='profiles/'+system+'/'+name)
        import io
        script=(ROOT/'scripts/internal/test-console.sh').read_text(encoding='utf-8').encode('utf-8')
        member=tarfile.TarInfo('scripts/test-console.sh');member.size=len(script);member.mode=0o755
        archive.addfile(member,io.BytesIO(script))
        index=json.dumps(dict(version=1,default=system+'/'+info['package']+'/layout.json',profiles={info['profile']:system+'/'+info['package']+'/layout.json'})).encode()
        member=tarfile.TarInfo('assets/index.json');member.size=len(index);member.mode=0o644
        archive.addfile(member,io.BytesIO(index))


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--host',required=True,help='SSH alias or user@hostname already configured in OpenSSH')
    parser.add_argument('--game',required=True,help='Game profile ID, e.g. metroid-zero-mission')
    parser.add_argument('--rom',required=True,help='ROM path ON THE CONSOLE; extracted file or ZIP containing the matching ROM')
    parser.add_argument('--save',help='Optional existing save path ON THE CONSOLE; always copied into a new test session')
    parser.add_argument('--binary',type=Path,help='Use an already-built Linux ARM64 executable instead of building')
    parser.add_argument('--image',default='retro-canvas-build:lua54-ubuntu24.04',help='Docker build image; default can be built automatically')
    args=parser.parse_args()
    if not re.fullmatch(r'[A-Za-z0-9_@.:-]+',args.host) or args.host.startswith('-'):parser.error('Invalid SSH host')
    info=resolve_game(args.game)
    for tool in ('ssh','scp'):
        if not shutil.which(tool):parser.error('Install OpenSSH Client: missing '+tool)
    # No shell=True: Windows paths, spaces and remote paths stay argument values.
    ssh=['ssh','-o','BatchMode=yes','-o','ConnectTimeout=10',args.host]
    run(ssh+['true'])
    binary=args.binary.resolve() if args.binary else build(args.image)
    check_arm64(binary)
    identifier=uuid.uuid4().hex
    staging='/storage/.cache/retro-canvas-deploy-'+identifier
    with tempfile.TemporaryDirectory(prefix='companion-deploy-') as folder:
        folder=Path(folder);archive=folder/'payload.tar.gz';bundle(archive,binary,args.game)
        config=dict(game=args.game,title=info['title'],profile=info['profile'],ext=info['ext'],
                    core='/usr/lib/libretro/'+info['core']+'_libretro.so',rom=args.rom,
                    save=args.save,save_candidates=info['saves'],version=identifier,
                    archive_sha256=hashlib.sha256(archive.read_bytes()).hexdigest())
        (folder/'request.json').write_text(json.dumps(config),encoding='utf-8')
        run(ssh+['mkdir -p '+staging])
        try:
            for source,name in [(archive,'payload.tar.gz'),(folder/'request.json','request.json'),(ROOT/'tools/rocknix/install-test-port.py','install.py')]:
                run(['scp','-q',str(source.resolve()),args.host+':'+staging+'/'+name])
            run(ssh+['python3 '+staging+'/install.py '+staging])
        finally:
            run(ssh+['rm -rf '+staging])


if __name__=='__main__':
    try:main()
    except (ValueError,OSError,subprocess.CalledProcessError) as error:
        raise SystemExit('Deploy failed: '+str(error))
