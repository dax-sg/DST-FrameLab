-- A controlled animation-only load. Check that native decisions recover after
-- hiding a symbol, then swapping one, changing build and applying a tint.
local sim=G.TheSim
local snap=G.rawget(G,"FrameLabSnapshot")
local mobs={}
local x,y,z=inst.Transform:GetWorldPosition()
for i=0,95 do
    local e=G.CreateEntity()
    e.entity:AddTransform()
    e.entity:AddAnimState()
    e.entity:SetCanSleep(false)
    e.persists=false
    e.Transform:SetFourFaced()
    e.Transform:SetPosition(x+(i%12-5.5)*.95,0,z+(G.math.floor(i/12)-3.5)*.95)
    e.Transform:SetRotation((i%4)*90)
    e.AnimState:SetBank("spider")
    e.AnimState:SetBuild("spider_build")
    e.AnimState:PlayAnimation("walk_loop",true)
    mobs[i+1]=e
end
local cases={
    {"base",function(a)end},
    {"hide",function(a)a:HideSymbol("leg")end},
    {"show",function(a)a:ShowSymbol("leg")end},
    {"swap",function(a)a:OverrideSymbol("face","spider_build","happy_face")end},
    {"clear",function(a)a:ClearOverrideSymbol("face")end},
    {"tint",function(a)a:SetMultColour(.37,.71,.33,.85)end},
    {"warrior",function(a)a:SetMultColour(1,1,1,1) a:SetBuild("spider_warrior_build")end},
    {"restore",function(a)a:SetBuild("spider_build")end},
}
local i,n,first=0,0,nil
local cmp={}
local function phase()
    i=i+1
    n=0
    first=nil
    if i>#cases then
        inst:StopWallUpdatingComponent(cmp)
        for _,e in G.ipairs(mobs) do e:Remove() end
        report("STABLE")
        status("GAME_DONE")
        inst:DoStaticTaskInTime(.3,function() sim:Quit() end)
        return
    end
    for _,e in G.ipairs(mobs) do cases[i][2](e.AnimState) end
end
function cmp:OnWallUpdate()
    n=n+1
    if i==0 then
        if n>=95 then phase() end
        return
    end
    if n==6 then first=snap() return end
    if n==43 then
        local last=snap()
        local valid=0
        for _,e in G.ipairs(mobs) do
            if e.entity:IsVisible() and e.AnimState:IsCurrentAnimation("walk_loop") and
                e.AnimState:GetBuild()==(i==7 and "spider_warrior_build" or "spider_build") then valid=valid+1 end
        end
        print("[CL13]","symbols",cases[i][1],valid,n-6,last[75]-first[75],last[76]-first[76],last[77]-first[77],last[7]-first[7],last[47])
        phase()
    end
end
G.TheCamera:SetDistance(38)
inst:StartWallUpdatingComponent(cmp)
