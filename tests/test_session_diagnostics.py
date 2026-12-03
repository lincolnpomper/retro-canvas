import json
import socket
import subprocess
import sys

executable, workspace = sys.argv[1:]
with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as port_guard:
    port_guard.bind(('127.0.0.1', 0))
    port = port_guard.getsockname()[1]
    result = subprocess.run(
        [executable, '--headless', '--samples', '3', '--port', str(port),
         '--assets-dir', workspace + '/profile', '--profile-dir', workspace + '/profile',
         '--initial-profile', 'snes-super-mario-world'],
        capture_output=True, text=True, timeout=15, check=True,
    )
samples = [json.loads(line) for line in result.stdout.splitlines()]
assert len(samples) == 3 and all(sample['state'] == 'DISCONNECTED' for sample in samples)
assert result.stderr.count('Session state: DISCONNECTED') == 1, result.stderr
assert 'RetroArch' in result.stderr, result.stderr
print('Session diagnostic is logged once for repeated disconnects')
