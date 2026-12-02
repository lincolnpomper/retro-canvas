#!/usr/bin/env python3
"""Console-side deployment transaction. Called only by deploy-console.py."""
import hashlib,json,os,re,shlex,shutil,subprocess,sys,tarfile,zipfile
from pathlib import Path


def check_rom(path,expected):
    if path.suffix.lower()=='.zip':
        with zipfile.ZipFile(path) as archive:
            matches=[i for i in archive.infolist() if not i.is_dir() and Path(i.filename).suffix.lower() in ('.gba','.sfc','.smc') and i.file_size<=16*1024*1024 and hashlib.sha1(archive.read(i)).hexdigest()==expected]
        if len(matches)!=1:raise ValueError('ZIP must contain exactly one ROM matching this profile')
    elif hashlib.sha1(path.read_bytes()).hexdigest()!=expected:raise ValueError('ROM SHA1 does not match this profile')


def select_save(request,destination):
    save=request['save']
    if request.get('local_save',False):
        if save is not None:raise ValueError('Conflicting save sources')
        save=str(destination/'test-input/initial.srm')
    if save is None:save=next((p for p in request['save_candidates'] if Path(p).is_file()),None)
    if save is not None and not Path(save).is_file():raise ValueError('Save not found: '+save)
    return save


def install(staging):
    request=json.loads((staging/'request.json').read_text())
    if os.uname().machine!='aarch64':raise ValueError('This test deployment requires Linux ARM64')
    game=request['game'];version=request['version']
    if not isinstance(game,str) or not re.fullmatch(r'[a-z0-9]+(?:-[a-z0-9]+)*',game) or not re.fullmatch('[a-f0-9]{32}',version):raise ValueError('Invalid deployment identifier')
    if request['ext'] not in ('gba','sfc') or request['profile'] != game or not game.startswith(('gba-' if request['ext']=='gba' else 'snes-')):raise ValueError('Invalid profile or system')
    if not isinstance(request['title'],str) or not request['title'] or '/' in request['title']:raise ValueError('Invalid game title')
    if any('\n' in str(v) or '\r' in str(v) for v in request.values()):raise ValueError('Paths cannot contain line breaks')
    archive=staging/'payload.tar.gz'
    if hashlib.sha256(archive.read_bytes()).hexdigest()!=request['archive_sha256']:raise ValueError('Payload checksum mismatch')
    base=Path('/storage/retro-canvas-native')/game
    destination=base/'versions'/version
    destination.mkdir(parents=True,exist_ok=False)
    activated=False
    committed=False
    try:
        with tarfile.open(archive) as tar:
            members=tar.getmembers()
            for member in members:
                p=Path(member.name)
                if p.is_absolute() or '..' in p.parts or not (member.isfile() or member.isdir()):raise ValueError('Unsafe package entry')
            tar.extractall(destination,members=members)
        binary=destination/'bin/retro-canvas';binary.chmod(0o755)
        launcher=destination/'scripts/test-console.sh';launcher.chmod(0o755)
        profile=json.loads((destination/'profile'/('gba' if request['ext']=='gba' else 'snes')/request['profile'].split('-',1)[1]/'profile.json').read_text())
        check_rom(Path(request['rom']),profile['sha1'])
        if not Path(request['core']).is_file():raise ValueError('Core not installed: '+request['core'])
        save=select_save(request,destination)
        request['save']=save
        (destination/'launch.json').write_text(json.dumps(request,indent=2)+'\n')
        layout=next((destination/'profile').glob('*/*/layout.json'))
        subprocess.run([str(binary),'--assets-dir',str(destination/'profile'),'--validate-layout',str(layout)],check=True,cwd=destination)
        current=base/'current'
        if current.exists() and not current.is_symlink():raise ValueError('Refusing to replace a non-symlink current directory')
        port=Path('/storage/roms/ports')/('Retro Canvas - '+request['title']+'.sh')
        marker='# retro-canvas managed test Port'
        if port.exists() and marker not in port.read_text():raise ValueError('Port already exists and is not managed by this deploy')
        command='#!/bin/bash\n'+marker+'\nexec '+shlex.quote(str(current/'scripts/test-console.sh'))+' --launch-config '+shlex.quote(str(current/'launch.json'))+' "$@"\n'
        previous=os.readlink(current) if current.is_symlink() else None
        backup=base/('port-before-'+version+'.sh')
        if port.exists():shutil.copy2(port,backup)
        (destination/'deployment.json').write_text(json.dumps(dict(previous=previous,port=str(port)),indent=2)+'\n')
        link=base/('current-'+version);link.symlink_to(destination)
        temporary=port.with_name(port.name+'.'+version+'.tmp');temporary.write_text(command);temporary.chmod(0o755)
        os.replace(link,current);activated=True
        os.replace(temporary,port)
        committed=True
        print('Installed:',port)
        print('Payload:',destination)
        print('Save source:',save or '(new game; no existing save)')
        print('Refresh the game list in EmulationStation to see the new Port.')
        print('This is an isolated test Port. Normal game launchers remain unchanged.')
    except Exception:
        if activated and not committed:
            if previous is None:current.unlink()
            else:
                rollback=base/('rollback-'+version);rollback.symlink_to(previous);os.replace(rollback,current)
        if not committed:shutil.rmtree(destination)
        raise


if __name__=='__main__':
    try:install(Path(sys.argv[1]))
    except Exception as error:raise SystemExit('Install failed: '+str(error))
