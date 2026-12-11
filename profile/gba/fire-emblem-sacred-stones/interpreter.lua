-- Only show a selected allied unit while its action is in progress.
-- A non-null active pointer can remain after selection ends.
return function(v, emulator_state)
    if
        v.index < 1
        or v.index > 62
        or v.character_data < 0x08000000
        or v.character_data >= 0x0a000000
        or v.class_data < 0x08000000
        or v.class_data >= 0x0a000000
        or (v.state & 1) == 0
        or (v.state & 12) ~= 0
        or v.level < 1
        or v.level > 20
        or v.max_hp < 1
        or v.max_hp > 120
        or v.hp < 0
        or v.hp > v.max_hp
        or (v.exp > 100 and v.exp ~= 255)
    then
        return "WAITING", nil
    end
    local function valid_stat(n)
        return n >= 0 and n <= 127
    end
    if
        not valid_stat(v.power)
        or not valid_stat(v.skill)
        or not valid_stat(v.speed)
        or not valid_stat(v.defense)
        or not valid_stat(v.resistance)
        or not valid_stat(v.luck)
    then
        return "WAITING", nil
    end
    if v.exp == 255 then
        v.exp = "--"
    end
    if emulator_state == "PAUSED" then
        return "PAUSED", v
    end
    return "LIVE", v
end
