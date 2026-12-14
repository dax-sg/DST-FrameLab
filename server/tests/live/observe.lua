-- This measurement library exists only in the isolated test mod.
local cwd=G.rawget(G,"CWD")
if type(cwd)~="string" or not pkg or type(pkg.loadlib)~="function" then TEST.Invalid("timer unavailable") return end
local home=cwd:gsub("\\","/"):gsub("/+$",""):match("^(.*)/[dD][aA][tT][aA]$")
if not home then TEST.Invalid("no timer folder") return end
local fn=home.."/mods/Spider1000Trial/observer.dll"
local begin_reading,eb=pkg.loadlib(fn,"luaopen_spider_timer_begin")
local end_reading,ee=pkg.loadlib(fn,"luaopen_spider_timer_end")
if type(begin_reading)~="function" or type(end_reading)~="function" then TEST.Invalid(eb or ee or "unknown timer") return end
