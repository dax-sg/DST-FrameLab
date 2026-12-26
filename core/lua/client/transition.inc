-- FastJump can be installed later than this mod's entry, at the end of main.
-- Drop world-owned work before retirement. AddSimPostInit will attach it to the
-- next world. VM-wide JIT options and prefab wrappers stay installed once.
if fast_jump then
    local bound,retired
    local function discard()
        local row=retired
        retired=nil
        if row and row.removed then row.world:RemoveEventCallback("onremove",row.removed) end
        return row
    end
    local function leave(world)
        if not world or world~=G.TheWorld or world.ismastersim or (retired and retired.world==world) then return end
        discard()
        local row={world=world,player=G.ThePlayer,sample=sampling and sampling.seconds,
            mesh=mesh_world==world,r3=r3_world==world}
        retired=row
        if G.type(world.ListenForEvent)=="function" and G.type(world.RemoveEventCallback)=="function" then
            row.removed=function() if retired==row then retired=nil end end
            world:ListenForEvent("onremove",row.removed)
        end
        prev=nil
        stop_sample(sampling)
        r3_leave(world,true)
        if stop_bloom then stop_bloom(world) end
        if stop_cpu then row.cpu=stop_cpu(world) end
        if mesh_world==world then
            local task=mesh_task
            mesh_world,mesh_task,mesh_active=nil,nil,false
            q(740)
            if task then task:Cancel() end
        end
    end
    local function entered()
        discard()
        prev=nil
        r3_attach()
    end
    local function rollback()
        prev=nil
        local row=discard()
        if not row then
            if not r3_world and r3_ready() then q(949) end
            return
        end
        local world=row.world
        if world~=G.TheWorld or world.ismastersim or G.type(world.IsValid)~="function"
            or not world:IsValid() then
            if row.r3 and not r3_world then q(949) end
            return
        end
        if row.r3 then r3_attach() end
        if row.mesh then mesh_install() end
        if resume_cpu then resume_cpu(row.cpu) end
        if resume_bloom then resume_bloom() end
        -- Start a fresh window. Never mix measurements across a leave.
        if row.sample and not sampling and row.player==G.ThePlayer and row.player
            and row.player:IsValid() and row.player.HUD then sample(row.sample) end
    end
    local function bind_jump()
        local api=G.rawget(G,"DSTFastJump")
        if G.type(api)~="table" or G.type(api.Register)~="function" then return false end
        if bound==api then return true end
        local ok,registered=G.pcall(api.Register,"framelab.windows.client",{
            BeforeLeave=leave,AfterEnter=entered,Fallback=rollback,
        })
        if ok and registered then bound=api return true end
        return false
    end
    if not bind_jump() and G.type(AddSimPostInit)=="function" then AddSimPostInit(bind_jump) end
end
end
