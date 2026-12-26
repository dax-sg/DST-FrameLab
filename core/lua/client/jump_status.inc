    -- The process may have retained a different setting across ReloadSim.
    -- Bind cleanup to the actual installed owner in that case.
    if G.type(status)=="string" and status:find("jump=",1,true) then
        fast_jump=status:find("jump=1",1,true)~=nil
    else
        fast_jump=jump==1 and status~="standalone-present" and status~="disabled"
    end
