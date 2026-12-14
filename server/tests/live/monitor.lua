-- Exercise the live server console and measure configuration actually applied.
local snap=G.rawget(G,"FrameLabSnapshot")
local show=G.rawget(G,"c_framelab")
if G.type(snap)~="function" or G.type(show)~="function" then return TEST.Invalid("missing console command") end
local before=snap()
TEST.Metric("option_tag_index",before[61])
TEST.Metric("option_trace_cache",before[60])
TEST.Metric("trace_cache_live",before.trace_cache and 1 or 0)
TEST.Check("server and native ABI",before[0]==1 and before[16]==0 and before[36]==before[48] and before[36]==1)
TEST.Check("JIT status",before.jit and (before[60]==1)==before.trace_cache)
TEST.Check("physics mode",before[58]==0 and before[7]==0)
show()
local finish=TEST.Done
TEST.Done=function()
    local last=snap()
    TEST.Check("no extra cap",last[58]==0 and last[7]==0 and last[4]-before[4]==last[5]-before[5])
    TEST.Check("query flags respected",last[61]==1 or (last[63]==0 and last[65]==0 and last[67]==0))
    TEST.Check("ABI retained",before[36]==last[36] and last[36]==last[48])
    show()
    finish()
end
