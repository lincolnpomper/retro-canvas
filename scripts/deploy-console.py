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
        rom='/storage/roms/snes/Super Metroid (Japan, USA) (En,Ja).sfc',saves=[]),
    'metroid-fusion':dict(profile='metroid-fusion',package='metroid-fusion',title='Metroid Fusion',core='mgba',ext='gba',
        rom='/storage/roms/gba/Metroid - Fusion (U)(GBANow).zip',saves=['/storage/roms/saves/retroarch/gba/Metroid - Fusion (U)(GBANow).srm']),
    'mario-world':dict(profile='super-mario-world',package='super-mario-world',title='Super Mario World',core='snes9x',ext='sfc',
        rom='/storage/roms/snes/Super Mario World (U).smc',saves=['/storage/roms/saves/retroarch/snes/Super Mario World (U).srm']),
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


def bundle(output,binary,game):
    info=GAMES[game]
    system = 'gba' if info['ext'] == 'gba' else 'snes'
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
    parser.add_argument('--game',required=True,choices=GAMES)
    parser.add_argument('--rom',help='ROM path ON THE CONSOLE; extracted file or ZIP containing the matching ROM')
    parser.add_argument('--save',help='Optional existing save path ON THE CONSOLE; always copied into a new test session')
    parser.add_argument('--binary',type=Path,help='Use an already-built Linux ARM64 executable instead of building')
    parser.add_argument('--image',default='retro-canvas-build:lua54-ubuntu24.04',help='Docker build image; default can be built automatically')
    args=parser.parse_args()
    if not re.fullmatch(r'[A-Za-z0-9_@.:-]+',args.host) or args.host.startswith('-'):parser.error('Invalid SSH host')
    for tool in ('ssh','scp'):
        if not shutil.which(tool):parser.error('Install OpenSSH Client: missing '+tool)
    # No shell=True: Windows paths, spaces and remote paths stay argument values.
    ssh=['ssh','-o','BatchMode=yes','-o','ConnectTimeout=10',args.host]
    run(ssh+['true'])
    binary=args.binary.resolve() if args.binary else build(args.image)
    check_arm64(binary)
    identifier=uuid.uuid4().hex
    staging='/storage/.cache/retro-canvas-deploy-'+identifier
    info=GAMES[args.game]
    with tempfile.TemporaryDirectory(prefix='companion-deploy-') as folder:
        folder=Path(folder);archive=folder/'payload.tar.gz';bundle(archive,binary,args.game)
        config=dict(game=args.game,title=info['title'],profile=info['profile'],ext=info['ext'],
                    core='/usr/lib/libretro/'+info['core']+'_libretro.so',rom=args.rom or info['rom'],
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
