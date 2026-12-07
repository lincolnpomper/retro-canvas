# Memory catalog — US profiles

Data documented in public sources. Fusion was read during gameplay and map screens in RetroArch on Mac. FE8 has selected-unit HP observations. Zero Mission reached the live state during a Windows gameplay session, with position and game time changing.
Addresses are on the GBA bus, not RetroAchievements offsets.

## Fire Emblem The Sacred Stones

ROM: `BE8E`, revision 0; SHA1 `c25b145e37456171ada4b0d440bf88a19f4d509f`, CRC32 `a47246ae`.

Source: https://github.com/FireEmblemUniverse/fireemblem8u — revision `04d1edb163d14bd10777a065697e1a9f17be65f2`.

Active unit pointer: `0x03004e50` (`gActiveUnit`).
Experimental profile: the active unit may remain referenced after deselection. A selected allied unit and its hidden/action state are required; lifecycle behavior still needs validation.
It is not necessarily the unit under the cursor.

| Unit field | Offset | Bytes |
|---|---:|---:|
| level | `+0x08` | 1 |
| exp | `+0x09` | 1 |
| index | `+0x0b` | 1 |
| state | `+0x0c` | 4 |
| x | `+0x10` | 1 |
| y | `+0x11` | 1 |
| max_hp | `+0x12` | 1 |
| hp | `+0x13` | 1 |
| power | `+0x14` | 1 |
| skill | `+0x15` | 1 |
| speed | `+0x16` | 1 |
| defense | `+0x17` | 1 |
| resistance | `+0x18` | 1 |
| luck | `+0x19` | 1 |
| status | `+0x30` | 1 |

Items: five u16 values from `+0x1e` to `+0x26`; low byte = ID, high byte = raw uses.
Status: low nibble = condition, high nibble = duration. Unit/class identity comes from byte `+4` of the ROM structures pointed to by `+0`/`+4` in the unit.
Names, icons, and interpretation of unbreakable items still require ROM tables; do not present raw uses as a universal durability rule.

Additional fields in `include/types.h`, `struct PlaySt`: gold `+0x08`, chapter `+0x0e`, faction `+0x0f`, turn u16 `+0x10`, cursor `+0x12/+0x13`, weather `+0x15`.
The PlaySt base address has not been verified; these fields are candidates and are NOT read by the profile.

## Metroid Fusion

ROM: `AMTE`, revision 0; SHA1 `ca33f4348c2c05dd330d37b97e2c5a69531dfe87`, CRC32 `6c75479c`.

Source: https://github.com/biosp4rk/mf-zm-info — revision `2a0bc87ab1dcc1d61adb9c5f3ac7329ddb42939c`.

Gameplay: mode 1, submode 2; map: mode 3.

| Field | Address | Bytes | Symbol |
|---|---|---:|---|
| mode | `0x03000bde` | 2 | `gMainGameMode` |
| submode | `0x03000be0` | 2 | `gSubGameMode1` |
| area | `0x0300002c` | 1 | `gCurrentArea` |
| room | `0x0300002d` | 1 | `gCurrentRoom` |
| energy | `0x03001310` | 2 | `gEquipment.currentEnergy` |
| max_energy | `0x03001312` | 2 | `gEquipment.maxEnergy` |
| missiles | `0x03001314` | 2 | `gEquipment.currentMissiles` |
| max_missiles | `0x03001316` | 2 | `gEquipment.maxMissiles` |
| power_bombs | `0x03001318` | 1 | `gEquipment.currentPowerBombs` |
| max_power_bombs | `0x03001319` | 1 | `gEquipment.maxPowerBombs` |
| x | `0x0300125a` | 2 | `gSamusData.xPosition` |
| y | `0x0300125c` | 2 | `gSamusData.yPosition` |
| hours | `0x03000138` | 1 | `gInGameTimer.hours` |
| minutes | `0x03000139` | 1 | `gInGameTimer.minutes` |
| seconds | `0x0300013a` | 1 | `gInGameTimer.seconds` |
| beamStatus | `0x0300131a` | 1 | `gEquipment.beamStatus` |
| weaponsStatus | `0x0300131b` | 1 | `gEquipment.weaponsStatus` |
| suitMiscStatus | `0x0300131c` | 1 | `gEquipment.suitMiscStatus` |
| securityHatchLevel | `0x0300131d` | 1 | `gEquipment.securityHatchLevel` |
| downloadedMaps | `0x0300131e` | 1 | `gEquipment.downloadedMaps` |
| event | `0x03000b87` | 1 | `gEventCounter` |

Coordinates are internal game units, not panel pixels. Equipment and map flags are still shown in hexadecimal.

## Metroid Zero Mission

ROM: `BMXE`, revision 0; SHA1 `5de8536afe1f0078ee6fe1089f890e8c7aa0a6e8`, CRC32 `5c61a844`.

Source: https://github.com/biosp4rk/mf-zm-info — revision `2a0bc87ab1dcc1d61adb9c5f3ac7329ddb42939c`.

Gameplay: mode 4, submode 2; map: mode 5.

| Field | Address | Bytes | Symbol |
|---|---|---:|---|
| mode | `0x03000c70` | 2 | `gMainGameMode` |
| submode | `0x03000c72` | 2 | `gSubGameMode1` |
| area | `0x03000054` | 1 | `gCurrentArea` |
| room | `0x03000055` | 1 | `gCurrentRoom` |
| energy | `0x03001536` | 2 | `gEquipment.currentEnergy` |
| max_energy | `0x03001530` | 2 | `gEquipment.maxEnergy` |
| missiles | `0x03001538` | 2 | `gEquipment.currentMissiles` |
| max_missiles | `0x03001532` | 2 | `gEquipment.maxMissiles` |
| power_bombs | `0x0300153b` | 1 | `gEquipment.currentPowerBombs` |
| max_power_bombs | `0x03001535` | 1 | `gEquipment.maxPowerBombs` |
| x | `0x030013e6` | 2 | `gSamusData.xPosition` |
| y | `0x030013e8` | 2 | `gSamusData.yPosition` |
| hours | `0x03000150` | 1 | `gInGameTimer.hours` |
| minutes | `0x03000151` | 1 | `gInGameTimer.minutes` |
| seconds | `0x03000152` | 1 | `gInGameTimer.seconds` |
| supers | `0x0300153a` | 1 | `gEquipment.currentSuperMissiles` |
| max_supers | `0x03001534` | 1 | `gEquipment.maxSuperMissiles` |
| beams | `0x0300153c` | 1 | `gEquipment.beamBombs` |
| active_beams | `0x0300153d` | 1 | `gEquipment.beamBombsActivation` |
| suit | `0x0300153e` | 1 | `gEquipment.suitMisc` |
| active_suit | `0x0300153f` | 1 | `gEquipment.suitMiscActivation` |
| maps | `0x03001540` | 1 | `gEquipment.downloadedMapStatus` |
| difficulty | `0x0300002c` | 1 | `gDifficulty` |

Coordinates are internal game units, not panel pixels. Equipment and map flags are still shown in hexadecimal.

## Consistency limits

UDP does not provide an atomic snapshot. Metroid compares mode/submode/area/room before and after; FE8 compares the unit pointer and identity. Changes to these guards invalidate the sample.
Counters and other fields can still change between requests; matching guards do not prove atomicity. No partial sample is published after a failure.
CRC and header identify the running ROM; the launcher also requires SHA1 when selecting a profile. CRC alone is not cryptographic proof.
