-- Optional, bounded measurement of wall-update intervals, never a GPU-present counter.
-- Attach only during the sampling window. Avoid per-frame diagnostic work otherwise.
local sampling
local function stop_sample(cmp)
    if not cmp or cmp.stopped then return end
    cmp.stopped=true
    if sampling==cmp then sampling=nil end
    local player=cmp.player
    if cmp.removed then player:RemoveEventCallback("onremove",cmp.removed) end
    player:StopWallUpdatingComponent(cmp)
end
local function sample(seconds)
    local player=G.ThePlayer
    if not player or not player:IsValid() or not player.HUD or not G.TheWorld or G.TheWorld.ismastersim then
        print("[FrameLab] 进入世界后再启动本地采样。")
        return
    end
    if sampling and sampling.player==player then print("[FrameLab] 本地采样正在运行。") return end
    seconds=G.tonumber(seconds) or 10
    if not (seconds>=2 and seconds<=60) then print("[FrameLab] 采样时长为 2 到 60 秒。") return end
    stop_sample(sampling)
    local data={}
    local cmp={player=player,seconds=seconds}
    sampling=cmp
    local start,prev_ms
    local n,slow=0,0
    function cmp:OnWallUpdate(dt)
        if cmp.stopped then return end
        local now=q(1)
        if player~=G.ThePlayer or not player:IsValid() or sampling~=cmp then
            return stop_sample(cmp)
        end
        if not start then start=now prev_ms=now return end
        local ms=now-prev_ms
        prev_ms=now
        n=n+1
        data[n]=ms
        if ms>50 then slow=slow+1 end
        if now-start>=seconds*1000 or n>=65536 then
            stop_sample(cmp)
            G.table.sort(data)
            print(fmt("[FrameLab] WallUpdate n=%d sec=%.3f client_hz=%.2f p99_ms=%.2f max_ms=%.2f gt50=%d",
                n,(now-start)/1000,1000*n/G.math.max(now-start,.0001),data[G.math.ceil(n*.99)],data[n],slow))
        end
    end
    if G.type(player.ListenForEvent)=="function" and G.type(player.RemoveEventCallback)=="function" then
        cmp.removed=function() stop_sample(cmp) end
        player:ListenForEvent("onremove",cmp.removed)
    end
    player:StartWallUpdatingComponent(cmp)
    print(fmt("[FrameLab] 开始 %.1f 秒客户端更新采样。",seconds))
end
G.rawset(G,"FrameLabSnapshot",snapshot)
G.rawset(G,"c_framelab",report)
G.rawset(G,"c_framelab_sample",sample)
