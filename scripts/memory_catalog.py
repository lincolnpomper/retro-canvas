#!/usr/bin/env python3
"""Render the reviewed profile catalog with provenance and validation status."""
import json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
lines=['# Memory catalog — US profiles','',
       'Data documented in public sources. Fusion was read during gameplay and map screens in RetroArch on Mac. FE8 has an initial selected-unit HP observation; other fields and transitions need validation. Zero Mission gameplay validation is pending.',
       'Addresses are on the GBA bus, not RetroAchievements offsets.','']
for path in sorted((ROOT/'profile').glob('*/*/profile.json')):
 p=json.loads(path.read_text())
 if p.get('design_only') is True:
  continue  # A Workshop-only scaffold does not describe a ROM or memory.
 if p.get('system') == 'snes':
  continue  # SNES profiles are described in docs/MEMORY_SOURCES.md.
 profile_id = p['id']
 if profile_id not in {'gba-metroid-fusion', 'gba-metroid-zero-mission', 'gba-fire-emblem-sacred-stones'}:
  raise ValueError(f'No memory catalog format configured for {profile_id} ({path})')
 lines += [f"## {p['title']}",'',f"ROM: `{p['code']}`, revision {p['revision']}; SHA1 `{p['sha1']}`, CRC32 `{p['crc32']}`.",'',
    f"Source: {p['source']['url']} — revision `{p['source']['revision']}`.",'']
 if profile_id in {'gba-metroid-fusion', 'gba-metroid-zero-mission'}:
  lines += [f"Gameplay: mode {p['gameplay_mode']}, submode {p['gameplay_submode']}; map: mode {p['map_mode']}.",'',
            '| Field | Address | Bytes | Symbol |','|---|---|---:|---|']
  for name,spec in p['fields'].items():lines.append(f"| {name} | `{spec['address']}` | {spec['size']} | `{spec['symbol']}` |")
  lines += ['', 'Coordinates are internal game units, not panel pixels. Equipment and map flags are still shown in hexadecimal.','']
 else:
  lines += [f"Active unit pointer: `{p['active_unit_pointer']}` (`gActiveUnit`).",
    'Experimental profile: the active unit may remain referenced after deselection. A selected allied unit and its hidden/action state are required; lifecycle behavior still needs validation.',
    'It is not necessarily the unit under the cursor.','',
    '| Unit field | Offset | Bytes |','|---|---:|---:|']
  for name,spec in p['unit_fields'].items():lines.append(f"| {name} | `+0x{spec['offset']:02x}` | {spec['size']} |")
  lines += ['', 'Items: five u16 values from `+0x1e` to `+0x26`; low byte = ID, high byte = raw uses.',
    'Status: low nibble = condition, high nibble = duration. Unit/class identity comes from byte `+4` of the ROM structures pointed to by `+0`/`+4` in the unit.',
    'Names, icons, and interpretation of unbreakable items still require ROM tables; do not present raw uses as a universal durability rule.', '',
    'Additional fields in `include/types.h`, `struct PlaySt`: gold `+0x08`, chapter `+0x0e`, faction `+0x0f`, turn u16 `+0x10`, cursor `+0x12/+0x13`, weather `+0x15`.',
    'The PlaySt base address has not been verified; these fields are candidates and are NOT read by the profile.', '']
lines += ['## Consistency limits','',
 'UDP does not provide an atomic snapshot. Metroid compares mode/submode/area/room before and after; FE8 compares the unit pointer and identity. Changes to these guards invalidate the sample.',
 'Counters and other fields can still change between requests; matching guards do not prove atomicity. No partial sample is published after a failure.',
 'CRC and header identify the running ROM; the launcher also requires SHA1 when selecting a profile. CRC alone is not cryptographic proof.', '']
(ROOT/'docs/MEMORY_CATALOG.md').write_text('\n'.join(lines))
