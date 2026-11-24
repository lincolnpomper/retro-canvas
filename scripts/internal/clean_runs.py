#!/usr/bin/env python3
"""Clean disposable runs, preserving session saves and compressed evidence locally."""
import argparse
import hashlib
import io
import json
import shutil
import subprocess
import tarfile
from datetime import datetime
from pathlib import Path
from zoneinfo import ZoneInfo

ROOT = Path(__file__).resolve().parents[2]
ROM_EXTENSIONS = {'.gba', '.gb', '.gbc', '.sfc', '.smc', '.nds', '.n64', '.z64', '.rom'}
WORK_DIRS = {'components-work', 'continuation-20261121', 'png-assets-work', 'sm-input', 'sm-probe'}


def digest(path, algorithm='sha256'):
    h = hashlib.new(algorithm)
    with path.open('rb') as stream:
        for data in iter(lambda: stream.read(1024 * 1024), b''):
            h.update(data)
    return h.hexdigest()


def candidates(root):
    runs = root / 'local/runs'
    result = []
    if not runs.exists():
        return result
    sessions = runs / 'sessions'
    if sessions.is_dir():
        result += [p for p in sessions.iterdir() if p.is_dir() and not p.is_symlink()]
    for p in runs.iterdir():
        if p.is_dir() and not p.is_symlink() and (p.name in WORK_DIRS or p.name.startswith(('native-', 'fusion-', 'retroarch-', 'layout-'))):
            result.append(p)
    return sorted(result)


def clean(root, apply=False):
    targets = candidates(root)
    files = sorted({p for target in targets for p in target.rglob('*') if p.is_file() and not p.is_symlink()})
    total = sum(p.stat().st_size for p in files)
    print(f'{len(targets)} test directories, {len(files)} files, {total / 1024 / 1024:.1f} MiB.')
    if not apply:
        for p in targets:
            print('  ' + str(p.relative_to(root)))
        print('Preview only. Use --apply to archive evidence, preserve saves and clean.')
        return None
    if not targets:
        print('Nothing to clean.')
        return None
    known_roms = {json.loads(p.read_text()).get('sha1') for p in (root / 'profiles').glob('*/*.json')}
    now = datetime.now(ZoneInfo('America/Sao_Paulo'))
    stamp = now.strftime('%Y%m%d-%H%M%S-%f')
    destination = root / 'local/archive'
    destination.mkdir(parents=True, exist_ok=True)
    archive = destination / f'test-runs-{stamp}.tar.gz'
    recovered = root / 'local/recovered-saves'
    recovered.mkdir(parents=True, exist_ok=True)
    kept, omitted, saves = [], [], []
    for p in files:
        rel = p.relative_to(root)
        entry = dict(path=str(rel), bytes=p.stat().st_size)
        if any(part in {'venv', '.venv', '__pycache__'} for part in p.relative_to(root / 'local/runs').parts) or p.suffix == '.pyc':
            omitted.append({**entry, 'reason': 'recreatable Python environment/cache'})
            continue
        if p.suffix.lower() in ROM_EXTENSIONS and digest(p, 'sha1') in known_roms:
            omitted.append({**entry, 'reason': 'ROM copy matches an existing profile; original library/test ROM retained'})
            continue
        entry['sha256'] = digest(p)
        kept.append((p, entry))
        if p.suffix.lower() in {'.srm', '.sav', '.dsv'} or '.state' in p.name.lower():
            # Keep a directly usable copy as well as the copy inside the archive.
            name = '__'.join(p.relative_to(root / 'local/runs').parts)
            target = recovered / name
            if target.exists():
                if digest(target) != entry['sha256']:
                    target = recovered / (stamp + '__' + name)
            if not target.exists():
                shutil.copy2(p, target)
            assert digest(target) == entry['sha256']
            saves.append({**entry, 'recovered_path': str(target.relative_to(root)),
                          'modified_at': datetime.fromtimestamp(p.stat().st_mtime, now.tzinfo).isoformat()})
    record = dict(created_at=now.isoformat(), archive=str(archive.relative_to(root)),
                  cleaned_directories=[str(p.relative_to(root)) for p in targets],
                  files=[entry for _, entry in kept], omitted=omitted, recovered_saves=saves)
    data = (json.dumps(record, indent=2, ensure_ascii=False) + '\n').encode()
    with tarfile.open(archive, 'x:gz') as tar:
        for p, entry in kept:
            tar.add(p, arcname=entry['path'], recursive=False)
        info = tarfile.TarInfo('CLEANUP-MANIFEST.json')
        info.size = len(data)
        tar.addfile(info, io.BytesIO(data))
    # Verify every archived byte before removing any session directory.
    with tarfile.open(archive, 'r:gz') as tar:
        for _, entry in kept:
            stream = tar.extractfile(entry['path'])
            h = hashlib.sha256()
            for block in iter(lambda: stream.read(1024 * 1024), b''):
                h.update(block)
            assert h.hexdigest() == entry['sha256'], entry['path']
    record['archive_sha256'] = digest(archive)
    manifest = archive.with_suffix('').with_suffix('.manifest.json')
    manifest.write_text(json.dumps(record, indent=2, ensure_ascii=False) + '\n')
    (recovered / f'recovery-{stamp}.json').write_text(json.dumps(saves, indent=2, ensure_ascii=False) + '\n')
    for target in targets:
        shutil.rmtree(target)
    pointer = root / 'local/runs/latest-session.txt'
    if pointer.exists() and not Path(pointer.read_text().strip()).is_dir():
        pointer.unlink()
    ds_store = root / 'local/runs/.DS_Store'
    if ds_store.exists():
        ds_store.unlink()
    (root / 'local/runs/sessions').mkdir(exist_ok=True)
    print(f'Preserved {len(saves)} save/state files in local/recovered-saves/.')
    print(f'Verified archive: {archive.relative_to(root)} ({archive.stat().st_size / 1024 / 1024:.1f} MiB)')
    print('Session directories cleaned; permanent data retained in local/.')
    return record


def assert_idle():
    ps = subprocess.run(['ps', '-axo', 'pid=,comm='], check=True, capture_output=True, text=True)
    active = []
    for line in ps.stdout.splitlines():
        parts = line.strip().split(None, 1)
        if len(parts) == 2 and Path(parts[1]).name in {'RetroArch', 'retroarch', 'retro-canvas'}:
            active.append(line.strip())
    if active:
        raise SystemExit('Close the running game/companion before cleaning:\n' + '\n'.join(active))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--apply', action='store_true', help='perform cleanup after backup verification (default: preview)')
    args = parser.parse_args()
    if args.apply:
        assert_idle()
    clean(ROOT, args.apply)


if __name__ == '__main__':
    main()
