-- Interpret a checked, read-only snapshot for Metroid Fusion.
return function(v, emulator_state)
    local map = v.mode == 3
    if not map and (v.mode ~= 1 or v.submode ~= 2) then
        return "WAITING", nil
    end
    local function count(current, maximum, limit)
        return current >= 0 and current <= maximum and maximum <= limit
    end
    if
        v.max_energy <= 0
        or not count(v.energy, v.max_energy, 2099)
        or not count(v.missiles, v.max_missiles, 255)
        or not count(v.power_bombs, v.max_power_bombs, 255)
        or v.minutes < 0
        or v.minutes >= 60
        or v.seconds < 0
        or v.seconds >= 60
        or v.area < 0
        or v.area > 6
    then
        return "WAITING", nil
    end
    -- The game can retain ammunition before the ability is downloaded.
    v.power_bombs_unlocked = (v.weaponsStatus & 0x20) ~= 0 and 1 or 0
    if emulator_state == "PAUSED" then
        return "PAUSED", v
    end
    if map then
        return "MAP", v
    end
    return "LIVE", v
end
