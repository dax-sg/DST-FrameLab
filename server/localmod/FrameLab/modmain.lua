-- Native entry is owned by DontStarveLuaJIT2. Standard DST loads this mod normally.
local G = GLOBAL
AddSimPostInit(function()
    if G.TheWorld and G.TheWorld.ismastersim and not G.rawget(G, "FrameLabSnapshot") then
        G.print("[FrameLab] 未启用。请检查 Windows 版本、LuaJIT2 和本模组的启动日志。")
    end
end)
