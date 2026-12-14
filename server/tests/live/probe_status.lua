-- Read only the current compiler status in the LuaJIT2 plugin environment.
local ctx = ...
local G=GLOBAL
if not ctx or not ctx.has_luajit or ctx.is_client or G.rawget(G,"WORLDGEN_MAIN") then return end
local status=require("jit").status
G.rawset(G,"Spider1000JitActive", function() return status() and true or false end)
