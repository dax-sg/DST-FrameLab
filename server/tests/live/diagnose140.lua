local snap=G.rawget(G,"FrameLabSnapshot")
local initial
local function read_stats(n)
    local j=G.rawget(G,"MyLabReport")
    if j then local ok,err=G.pcall(j,n) if not ok then G.print("[JFAIL]",err) end end
    if snap then
        local t=snap()
        if n==0 then initial=t return end
        TEST.Metric("fl_initial_pending_ms",initial[28])
        TEST.Metric("fl_final_pending_ms",t[28])
        if t[61] then
            TEST.Metric("fl_tag_index",t[61])
            TEST.Metric("fl_trace_cache",t.trace_cache and 1 or 0)
        end
        for _,id in ipairs({1,2,3,4,5,6,7,8,17,18,20,21,22,23,26,27,29,30,33,34,35,37,38,39,40,41,46,47,49,50,51}) do TEST.Metric("fl_"..id,t[id]-initial[id]) end
        for _,id in ipairs({14,15,36,42,43,44,45,48,58,59}) do TEST.Metric("fl_"..id,t[id]) end
        for id=62,67 do if t[id] and initial[id] then TEST.Metric("fl_"..id,t[id]-initial[id]) end end
        for id=68,80 do if t[id] and initial[id] then TEST.Metric("fl_"..id,t[id]-initial[id]) end end
        TEST.Check("no missing physics",t[58]==0 and t[7]==0 and t[4]-initial[4]==t[5]-initial[5])
    end
end