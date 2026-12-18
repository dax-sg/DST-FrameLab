-- Identity is independent from permission to load binary chunks. Avoid
-- invoking a mod's __index or string.dump when identifying this VM.
local j=rawget(_G,"jit")
if type(j)=="table" then
    local version=rawget(j,"version")
    if type(version)=="string" and version:sub(1,6)=="LuaJIT" and
       type(rawget(j,"status"))=="function" then return "1" end
end
return "0"
