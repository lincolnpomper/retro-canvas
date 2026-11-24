-- Interpret a checked, read-only snapshot for Super Metroid.
return function(v, emulator_state)
    local map = v.mode == 15
    if not map and (v.mode ~= 8) then return "WAITING", nil end
    local function count(current, maximum, limit)
        return current >= 0 and current <= maximum and maximum <= limit
    end
    if v.max_energy <= 0 or not count(v.energy, v.max_energy, 1499) or
       not count(v.missiles, v.max_missiles, 230) or
       not count(v.power_bombs, v.max_power_bombs, 50) or
       v.minutes < 0 or v.minutes >= 60 or v.seconds < 0 or v.seconds >= 60 or
       v.area < 0 or v.area > 6 or
       not count(v.supers, v.max_supers, 50) or
       not count(v.reserve_energy, v.max_reserve_energy, 400) then
        return "WAITING", nil
    end
    if emulator_state == "PAUSED" then return "PAUSED", v end
    if map then return "MAP", v end
    return "LIVE", v
end
