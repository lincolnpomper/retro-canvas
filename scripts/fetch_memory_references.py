#!/usr/bin/env python3
"""Download pinned reference files, or verify the offline copies (no ROMs)."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
from pathlib import Path
import time
from urllib.request import Request, urlopen
from urllib.parse import quote



def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--directory', required=True, type=Path, help='Private reference directory containing sources.json')
    parser.add_argument('--verify', action='store_true', help='Verify local files without network access')
    args = parser.parse_args()
    root = args.directory.expanduser().resolve()
    manifest_path = root / 'sources.json'
    manifest = json.loads(manifest_path.read_text())
    jobs = [(source, entry) for source in manifest['sources'] for entry in source['files']]

    def process(job):
        source, entry = job
        target = root / source['directory'] / entry['path']
        expected = entry.get('sha256')
        if args.verify:
            if not expected:
                raise ValueError(f'Missing checksum: {target}')
            data = target.read_bytes()
        else:
            repo = source['repository'].removeprefix('https://github.com/')
            url = f"https://raw.githubusercontent.com/{repo}/{source['revision']}/{quote(entry['path'])}"
            for attempt in range(3):
                try:
                    with urlopen(Request(url, headers={'User-Agent': 'retro-canvas-memory-references'}), timeout=45) as response:
                        data = response.read()
                    break
                except Exception:
                    if attempt == 2:
                        raise
                    time.sleep(attempt + 1)
        digest = hashlib.sha256(data).hexdigest()
        if expected and expected != digest:
            raise ValueError(f'Checksum mismatch: {target}')
        if not args.verify:
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(data)
        return entry, digest, len(data)

    with ThreadPoolExecutor(max_workers=8) as pool:
        results = list(pool.map(process, jobs))
    if not args.verify:
        for entry, digest, size in results:
            entry.update(sha256=digest, bytes=size)
        manifest_path.write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + '\n')
    print(f"{'Verified' if args.verify else 'Downloaded'} {len(results)} files from "
          f"{len({s['repository'] for s in manifest['sources']})} repositories "
          f"({sum(r[2] for r in results):,} bytes).")


if __name__ == '__main__':
    main()
