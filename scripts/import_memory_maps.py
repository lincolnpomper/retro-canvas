#!/usr/bin/env python3
"""Import a small, reviewed subset of pinned upstream memory maps; no inferred addresses."""
import argparse
import json
from pathlib import Path
import subprocess

ROOT=Path(__file__).resolve().parents[1]
SOURCE = None

def revision(path):
    return subprocess.check_output(['git','-C',str(path),'rev-parse','HEAD'],text=True).strip()

def build(game, identity):
    ram={x['name']:x for x in json.loads((SOURCE/f'json/{game}/ram.json').read_text())}
    structs={x['name']:x for x in json.loads((SOURCE/f'json/{game}/structs.json').read_text())}
    fields={}
    def add(key,symbol,member=None):
        entry=ram[symbol]; addr=entry['addr']
        addr=addr['U'] if isinstance(addr,dict) else addr
        typ=entry['type']; loc=entry.get('loc')
        if member:
            struct=structs[typ.removeprefix('struct ')]
            var=next(x for x in struct['vars'] if x['name']==member)
            addr+=var['offset']; typ=var['type']; loc=struct.get('loc')
        size={'u8':1,'s8':1,'boolu8':1,'u16':2,'s16':2,'u32':4}.get(typ)
        if not size:
            # Width of these enums is recorded in the upstream typedef database.
            types=json.loads((SOURCE/f'json/{game}/typedefs.json').read_text())
            typedef=next(x for x in types if x['name']==typ)
            size={'u8':1,'s8':1,'u16':2,'s16':2,'u32':4}[typedef['type']]
        fields[key]={'address':f'0x{addr:08x}','size':size,'signed':typ.startswith('s'),
                     'symbol':symbol+('.'+member if member else ''),'source_location':loc,
                     'validation':f"documented; runtime observations tracked separately in profile/gba/{identity['id'].removeprefix('gba-')}/validation.md"}
    for key,symbol in [('mode','gMainGameMode'),('submode','gSubGameMode1'),('area','gCurrentArea'),('room','gCurrentRoom')]: add(key,symbol)
    for key,member in [('energy','currentEnergy'),('max_energy','maxEnergy'),('missiles','currentMissiles'),('max_missiles','maxMissiles'),('power_bombs','currentPowerBombs'),('max_power_bombs','maxPowerBombs')]: add(key,'gEquipment',member)
    for key,member in [('x','xPosition'),('y','yPosition')]: add(key,'gSamusData',member)
    for member in ('hours','minutes','seconds'): add(member,'gInGameTimer',member)
    if game=='mf':
        for member in ('beamStatus','weaponsStatus','suitMiscStatus','securityHatchLevel','downloadedMaps'): add(member,'gEquipment',member)
        add('event','gEventCounter')
    else:
        for key,member in [('supers','currentSuperMissiles'),('max_supers','maxSuperMissiles'),('beams','beamBombs'),('active_beams','beamBombsActivation'),('suit','suitMisc'),('active_suit','suitMiscActivation'),('maps','downloadedMapStatus')]: add(key,'gEquipment',member)
        add('difficulty','gDifficulty')
    enums=json.loads((SOURCE/f'json/{game}/enums.json').read_text())
    relevant=[x for x in enums if x['name'] in ('GameMode','GameMode_','SubGameMode','SubGameMode_','Area','Area_','BeamBombFlags_','SuitMiscFlags_')]
    return dict(identity,gameplay_mode=1 if game=='mf' else 4,gameplay_submode=2,map_mode=3 if game=='mf' else 5,source={'url':'https://github.com/biosp4rk/mf-zm-info','revision':revision(SOURCE)},fields=fields,enums=relevant)

if __name__=='__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', required=True, type=Path, help='Path to a local mf-zm-info Git checkout')
    args = parser.parse_args()
    SOURCE = args.source.expanduser().resolve()
    if not (SOURCE / 'json').is_dir():
        parser.error('Source must be an mf-zm-info checkout containing json/')
    identities={
      'mf':dict(id='gba-metroid-fusion',title='Metroid Fusion',initials='MF',code='AMTE',revision=0,sha1='ca33f4348c2c05dd330d37b97e2c5a69531dfe87',crc32='6c75479c'),
      'zm':dict(id='gba-metroid-zero-mission',title='Metroid Zero Mission',initials='ZM',code='BMXE',revision=0,sha1='5de8536afe1f0078ee6fe1089f890e8c7aa0a6e8',crc32='5c61a844'),
    }
    for game,identity in identities.items():
        profile=build(game,identity)
        (ROOT/'profile'/'gba'/identity['id'].removeprefix('gba-')/'profile.json').write_text(json.dumps(profile,indent=2)+'\n')
