-- Interpret a checked, read-only snapshot for Metroid Zero Mission.
return function(v, emulator_state)
    local map = v.mode == 5
    if not map and (v.mode ~= 4 or v.submode ~= 2) then
        return "WAITING", nil
    end
    local function count(current, maximum, limit)
        return current >= 0 and current <= maximum and maximum <= limit
    end
    if
        v.max_energy <= 0
        or not count(v.energy, v.max_energy, 2099)
        or not count(v.missiles, v.max_missiles, 999)
        or not count(v.power_bombs, v.max_power_bombs, 255)
        or v.minutes < 0
        or v.minutes >= 60
        or v.seconds < 0
        or v.seconds >= 60
        or v.area < 0
        or v.area > 6
        or not count(v.supers, v.max_supers, 255)
    then
        return "WAITING", nil
    end
    if emulator_state == "PAUSED" then
        return "PAUSED", v
    end
    if map then
        return "MAP", v
    end
    return "LIVE", v
end
