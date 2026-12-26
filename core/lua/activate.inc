G.rawset(G,"FrameLabCompatibility",compatibility)
-- JIT status is diagnostic only. An optional module can be hidden or
-- replaced even when the host has already bound its VM successfully.
local have_jit,status_fn=G.pcall(function() return require("jit").status end)
local function jit_status()
    if have_jit and G.type(status_fn)=="function" then
        local ok,value=G.pcall(status_fn)
        if ok and G.type(value)=="boolean" then return value end
    end
    return nil
end
local fmt = G.string.format
print(fmt("[FrameLab] profile=%d state=%d client=%d runtime=%d jit=%s features=%d sites=%d physics_mode=%d v=@VERSION@ mod=1 revision=%d",
    game_build,q(0),q(16),q(36),G.tostring(jit_status()),q(14),q(15),q(58),revision))
if q(0) ~= 1 then return end
if (game_build==768736 or game_build==768999) and loading_ok and not compat.external and G.type(loading_status)=="string"
    and loading_status:find("join=1",1,true) then
    local ok=G.pcall(function()
        ctx.import("framelab_startup.lua")(game_build,q,profile,AddSimPostInit)
    end)
    if not ok then G.print("[FrameLabStartup] unavailable, using stock initialization") end
@SHARD@
end
-- Hook only the stock world callbacks. The mod must remain usable if
-- a different game build, package reader or script wrapper hides them.
local function save_status()
    local get=G.rawget(G,"FrameLabSaveStatus")
    if G.type(get)=="function" then
        local ok,result=G.pcall(get)
        if ok and G.type(result)=="table" then return result end
    end
    return {state="unavailable",mode=compat.save_mode}
end
