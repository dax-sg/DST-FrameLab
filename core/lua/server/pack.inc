    -- Only a cooperating dedicated loader returns a third value. Register
    -- the backup before the native entry, including portable-only boots.
    if G.type(finish)=="function" then
        local function release()
            if not finish then return end
            local ok,done=G.pcall(finish)
            if ok and done then finish=nil end
        end
        local ok,accepted=G.pcall(AddSimPostInit,release)
        if ok and accepted~=false then finish_pack=release else release() end
    end
