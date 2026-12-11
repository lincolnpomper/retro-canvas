-- Interpret the supplied read-only snapshot. State 1 is shrinking after damage,
-- states 2, 3 and 4 are mushroom, cape and flower growth; state 9 is death.
return function(v, emulator_state)
    if
        v.mode ~= 20
        or v.intro ~= 0
        or (
            v.player_state ~= 0
            and v.player_state ~= 1
            and v.player_state ~= 2
            and v.player_state ~= 3
            and v.player_state ~= 4
            and v.player_state ~= 9
        )
    then
        return "WAITING", nil
    end
    if
        v.character > 1
        or v.pause > 1
        or v.lives_raw > 98
        or v.coins > 99
        or v.powerup > 3
        or v.item_box > 4
        or v.timer_hundreds > 9
        or v.timer_tens > 9
        or v.timer_ones > 9
    then
        return "WAITING", nil
    end
    v.lives = v.lives_raw + 1
    v.time = 100 * v.timer_hundreds + 10 * v.timer_tens + v.timer_ones
    local score_units
    if v.character == 0 then
        score_units = v.mario_score_lo + 65536 * v.mario_score_hi
    else
        score_units = v.luigi_score_lo + 65536 * v.luigi_score_hi
    end
    if score_units > 999999 then
        return "WAITING", nil
    end
    -- The game stores the score in units of ten points.
    v.score = score_units * 10
    if emulator_state == "PAUSED" or v.pause == 1 then
        return "PAUSED", v
    end
    return "LIVE", v
end
