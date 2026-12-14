local function flmemory(phase,collect)
 local root=G.CWD:gsub("\\","/"):gsub("/+$",""):match("^(.*)/[dD][aA][tT][aA]$") 
 local probe
 if root and G.package and G.package.loadlib then
     probe=G.package.loadlib(root.."/mods/FLProbe130/memprobe.dll","count_memory")
 end
 local gc=G.rawget(G,"collectgarbage")
 local before=gc and gc("count") or -1
 local start=G.TheSim:GetRealTime()
 if gc and collect then gc("collect") end
 local ms=(G.TheSim:GetRealTime()-start)
 local last=gc and gc("count") or -1
 if probe then probe() end
 G.print("[FLMEM]",phase,before,last,ms,G.type(probe))
end
