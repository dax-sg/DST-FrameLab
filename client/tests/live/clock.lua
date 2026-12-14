-- Private diagnostic mod, loaded on a client only. Not installed with FrameLab.
local ctx=...
local G=GLOBAL
if not ctx or not ctx.has_luajit or not ctx.is_client or G.rawget(G,"WORLDGEN_MAIN") then return end
local base=G.CWD:gsub("\\","/"):gsub("/+$",""):match("^(.*)/[dD][aA][tT][aA]$")
if not base then return end
local t=G.package.loadlib(base.."/mods/FLProbe130/clock.dll","fl_client_qpc")
if G.type(t)=="function" then G.rawset(G,"QAClock",t) end
local jit=require("jit")
G.rawset(G,"QAStatus",function()return jit.status() end)
