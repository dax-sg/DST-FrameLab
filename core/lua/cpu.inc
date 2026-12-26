-- BEGIN CPU SPLIT. The default path does not subscribe to any events or poll.
local cpu_state="off"
local stop_cpu,resume_cpu
local function install_cpu_split()
    local client=ctx.is_client==true
    local getter=G.rawget(owner,"GetModConfigData")
    if G.type(getter)~="function" then return end
    local ok,option=G.pcall(getter,"CpuSplit",client)
    if not ok or option~=1 then return end
    local names={
        [0]="idle",[1]="waiting",[2]="active",[-1]="unsupported",[-2]="restricted",
        [-3]="external",[-4]="system_error",[-5]="busy",[-6]="unavailable",[-7]="restore_failed",
    }
    local function state(n)
        local nextstate=names[n] or "unavailable"
        if nextstate~=cpu_state then
            cpu_state=nextstate
            print("[FrameLab] cpu_split="..nextstate)
        end
    end
    if G.type(AddSimPostInit)~="function" or q(942)~=1 then state(-6) return end
    local active,binding
    local function release(s)
        if not s or active~=s then return end
        local task=s.task
        active,s.task,s.ticket=nil,nil,nil
        state(q(941))
        if task then G.pcall(function() task:Cancel() end) end
    end
    stop_cpu=function(world)
        if active and active.world==world then
            local s=active
            release(s)
            return s
        end
    end
    local function poll(s)
        if active~=s or G.rawget(G,"TheWorld")~=s.world then release(s) return end
        local net=G.rawget(G,"TheNet")
        local session=net and net:GetSessionIdentifier()
        if G.type(session)~="string" or #session<8 or #session>128 then return q(941) end
        if client then
            local p=G.rawget(G,"ThePlayer")
            if s.awake and p and p:IsValid() and G.type(p.userid)=="string" and #p.userid>0 then
                return q(940,session,p.userid)
            end
        else
            local all=G.rawget(G,"AllPlayers")
            if all and #all>0 and #all<=128 then
                local users={}
                for _,p in G.ipairs(all) do
                    if p:IsValid() and G.type(p.userid)=="string" and #p.userid>0 then
                        users[#users+1]=p.userid
                    end
                end
                if #users>0 then return q(940,session,G.unpack(users)) end
            end
        end
        return q(941)
    end
    local function tick(s)
        if active~=s then return end
        local success,n=G.pcall(poll,s)
        if active~=s then return end
        if not success or G.type(n)~="number" or n<0 then
            release(s)
            if cpu_state~="restore_failed" then state(success and n or -6) end
        else
            state(n)
        end
    end
    -- Reusing the listener after a rollback must not revive its old timer.
    local function schedule(s)
        local ticket={}
        active,s.ticket=s,ticket
        local ok,task=G.pcall(s.world.DoStaticPeriodicTask,s.world,1,function()
            if s.ticket==ticket then tick(s) end
        end,0)
        if s.ticket~=ticket then
            if ok and task then G.pcall(function() task:Cancel() end) end
        elseif ok and task then
            s.task=task
        else
            release(s)
            if cpu_state~="restore_failed" then state(-6) end
        end
    end
    resume_cpu=function(s)
        if s and not active and not s.removed and s.world==G.TheWorld then schedule(s) end
    end
    state(0)
    local registered=AddSimPostInit(function()
        local w=G.rawget(G,"TheWorld")
        if binding or (active and active.world==w) then return end
        release(active)
        if not w or (client and w.ismastersim) or (not client and not w.ismastersim) then return end
        if G.type(w.DoStaticPeriodicTask)~="function" or G.type(w.ListenForEvent)~="function" then state(-6) return end
        local s={world=w,awake=true}
        -- A mod may decline or throw after adding the listener. Remove just
        -- our own callbacks, and never start a timer for a retired world.
        local slots={}
        local function listen(event,fn)
            slots[event]=fn
            local ok,accepted=G.pcall(function() return w:ListenForEvent(event,fn) end)
            return ok and accepted~=false and not s.removed and G.rawget(G,"TheWorld")==w
        end
        binding=true
        local ready=listen("onremove",function() s.removed=true release(s) end)
        if ready and client then
            ready=listen("playeractivated",function(_,p)
                if active==s and p==G.rawget(G,"ThePlayer") then s.awake=true tick(s) end
            end) and listen("playerdeactivated",function(_,p)
                if active==s and (not G.rawget(G,"ThePlayer") or p==G.rawget(G,"ThePlayer")) then
                    s.awake=false
                    state(q(941))
                end
            end)
        elseif ready then
            ready=listen("ms_playerleft",function()
                if active==s then tick(s) end
            end)
        end
        if not ready then
            s.removed=true
            for event,fn in G.pairs(slots) do
                G.pcall(function() w:RemoveEventCallback(event,fn) end)
            end
            binding=false
            state(-6)
            return
        end
        binding=false
        schedule(s)
    end)
    if registered==false then state(-6) end
end
install_cpu_split()
if cpu_state=="off" then print("[FrameLab] cpu_split=off") end
-- END CPU SPLIT
