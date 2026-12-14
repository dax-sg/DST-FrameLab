local forms={
    {"spider","spider_build","walk_loop","atk","body"},
    {"spider","spider_warrior_build","warrior_atk","walk_loop","body"},
    {"bee","bee_build","walk_loop","atk","body"},
    {"bee","bee_angry_build","idle_angry","walk_loop","body"},
    {"frog","frog","idle","atk","frogfoot"},
    {"butterfly","butterfly_basic","idle","idle_flight_loop","butterfly_leg"},
    {"bat","bat_basic","fly_loop","atk","bat_foot"},
    {"smallbird","smallbird_basic","walk_loop","atk","beak"},
    {"penguin","penguin_build","idle_loop","atk","beak"},
    {"hound","hound_ocean","run_loop","atk","hound_body"},
    {"pigman","pig_build","walk_loop","idle_happy","pig_arm"},
}
local compare=G.rawget(G,"QACompare")
local i=0
local x,y,z=inst.Transform:GetWorldPosition()
local current
local function after(t,fn) inst:DoStaticTaskInTime(t,fn) end
local function test()
    if current then compare(0) current:Remove() current=nil end
    i=i+1
    if i>3*#forms then
        after(.6,function()
            compare()
            report("STABLE")
            status("GAME_DONE")
            after(.5,function() G.TheSim:Quit() end)
        end)
        return
    end
    local f=forms[(i-1)%#forms+1]
    local phase=G.math.floor((i-1)/#forms)
    local clip=f[phase==1 and 4 or 3]
    local obj=G.CreateEntity()
    current=obj
    obj.entity:AddTransform()
    obj.entity:AddAnimState()
    obj.entity:SetCanSleep(false)
    obj.Transform:SetPosition(x+2.25,0,z-.75)
    obj.Transform:SetFourFaced()
    obj.Transform:SetRotation(({22,178,95})[phase+1])
    if phase==2 then
        obj.Transform:SetScale(.82,.82,.82)
        obj.AnimState:SetMultColour(.53,.88,.72,.76)
    end
    local a=obj.AnimState
    a:SetBank(f[1])
    a:SetBuild(f[2])
    a:PlayAnimation(clip,true)
    obj.persists=false
    print("[CL13]","pose",i,f[2],G.tostring(a:GetBuild()),G.tostring(a:IsCurrentAnimation(clip)),clip,phase)
    after(.2,function() compare(i) end)
    after(1.33,test)
end
G.TheCamera:SetDistance(30)
after(2,test)
