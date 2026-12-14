    -- Separate controlled test only. Refresh an existing idle timer without
    -- waking a sleeping machine, adding power or setting a combat target.
    if tag~="finish" then
        local seen=0
        for _,inst in ipairs(ctx._sj_s1504_catapults) do
            local t=inst.components.timer
            if t and t:TimerExists("active_time") then
                seen=seen+1
                t:SetTimeLeft("active_time",90)
            end
        end
        TEST.Equal(tag.." active timers present",seen,38)
    end
