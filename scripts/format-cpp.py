#!/usr/bin/env python3
"""Format project C++ sources, or check formatting with --check."""
import argparse
import shutil
import subprocess
from pathlib import Path

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--check', action='store_true', help='report files needing formatting')
args = parser.parse_args()
formatter = shutil.which('clang-format')
if not formatter:
    parser.error('clang-format is required; install clang-format 19 and add it to PATH')
files = sorted(p for p in (root / 'src').rglob('*') if p.suffix in ('.cpp', '.hpp'))
command = [formatter, '--dry-run', '--Werror'] if args.check else [formatter, '-i']
subprocess.run(command + [str(path) for path in files], check=True, cwd=root)
print(f'{"Checked" if args.check else "Formatted"} {len(files)} C++ files.')
