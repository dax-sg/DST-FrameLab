-- Private diagnostic mod, loaded on a client only. Not installed with FrameLab.
local ctx=...
local G=GLOBAL
if not ctx or not ctx.has_luajit or not ctx.is_client or G.rawget(G,"WORLDGEN_MAIN") then return end
local root=G.CWD:gsub("\\","/"):gsub("/+$",""):match("^(.*)/[dD][aA][tT][aA]$")
local function gettimer(name)
    if root and G.package and G.package.loadlib then
        return G.package.loadlib(root.."/mods/FLProbe130/sampleclock.dll",name)
    end
end
local take=gettimer("count_sample")
local flush=gettimer("finish_samples")

G.rawset(G,"QATake",take)
G.rawset(G,"QAFlush",flush)
local jit=require("jit")
G.rawset(G,"QAStatus",function()return jit.status() end)
