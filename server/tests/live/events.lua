local jit=require('jit')
local util=require('jit.util')
local events={}
local function event(what) events[what]=(events[what] or 0)+1 end
local function report(n)
    if n==1 then jit.attach(event) end
    local t=0
    for i=1,32768 do if util.traceinfo(i) then t=t+1 end end
    G.print('[JINFO]',n,t,G.collectgarbage and G.collectgarbage('count') or '-')
    if n==0 then jit.attach(event,'trace') else for k,v in G.pairs(events) do G.print('[JTRACE]',k,v) end end
end
G.rawset(G,'MyLabReport',report)
