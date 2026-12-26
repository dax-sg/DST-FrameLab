-- ClearScreens 一个界面的 OnDestroy 出错时，这个界面还留在栈顶，去掉再继续
local function clear_screens()
    for _ = 0, #TheFrontEnd.screenstack do
        if guarded("ClearScreens", TheFrontEnd.ClearScreens, TheFrontEnd) then
            return
        end
        table.remove(TheFrontEnd.screenstack)
    end
end

-- TheSim:CreateEntity() 先注册 { Entity = 原生 userdata }，Lua 的 CreateEntity() 再用
-- EntityScript 覆盖它。mod 直接调原生接口时可能留下占位表，没有小写 entity 和 IsValid/Remove。
local function is_entity_script(ent)
    return type(ent) == "table" and ent.entity ~= nil
end

local function remove_native_placeholders(world_guid)
    local removed = 0
    for guid, ent in pairs(Ents) do
        if type(guid) == "number" and guid > world_guid and type(ent) == "table" and ent.entity == nil then
            local native = rawget(ent, "Entity")
            if type(native) == "userdata" and (not native:IsValid() or guarded("native entity", native.Retire, native)) then
                -- 没有 EntityScript 的回调，也没增加过 NumEnts，不能走 OnRemoveEntity。
                Ents[guid] = nil
                removed = removed + 1
            end
        end
    end
    return removed
end

local migration, finish_request
-- Any host callback may end migration synchronously. Never finish removing
-- a replacement scene, or finish a second request from an old call stack.
local function owns_scene(request, world)
    if migration ~= request then return false end
    if TheWorld == world then return true end
    finish_request(request, "world_changed")
    return false
end

local function teardown_entities()
    local request, world = migration, TheWorld
    save_rpc_functions()
    guarded("DeactivateWorld", DeactivateWorld)
    if not owns_scene(request, world) then return end
    if ThePlayer ~= nil then
        remove_entity(ThePlayer)
        if not owns_scene(request, world) then return end
    end
    clear_screens()
    if not owns_scene(request, world) then return end

    -- 世界加载之后创建的实体才属于这个世界。更早的（前端音效等）属于 VM，要留着；UI 控件也留着。
    local keep = { [world] = true }
    if world.minimap then keep[world.minimap] = true end
    if TheFocalPoint then keep[TheFocalPoint] = true end
    local to_remove,used = {},0
    for guid, ent in pairs(Ents) do
        if type(guid) == "number" and guid > world.GUID and is_entity_script(ent) and not keep[ent] and ent.widget == nil then
            to_remove[used+1],to_remove[used+2]=guid,ent
            used=used+2
        end
    end
    for i=1,used,2 do
        local guid,ent=to_remove[i],to_remove[i+1]
        to_remove[i],to_remove[i+1]=nil,nil
        -- 父实体或其他实体的回调可能已经删了它，先查注册表，避免再访问失效的 Lua 对象。
        if Ents[guid] == ent and ent:IsValid() then
            remove_entity(ent)
            if not owns_scene(request, world) then return end
        end
    end
    -- 世界期间创建、没挂到界面上的控件（比如 mod 缓存的列表项）原版随 VM 销毁，这里手动清掉。
    local orphan_widgets = {}
    for guid, ent in pairs(Ents) do
        if type(guid) == "number" and guid > world.GUID and is_entity_script(ent) and ent.widget ~= nil and ent.widget.parent == nil then
            table.insert(orphan_widgets, { guid = guid, ent = ent, widget = ent.widget })
        end
    end
    for _, entry in ipairs(orphan_widgets) do
        local ent, widget = entry.ent, entry.widget
        if Ents[entry.guid] == ent and ent:IsValid() then
            local ok = guarded("orphan widget", widget.Kill, widget)
            if not owns_scene(request, world) then return end
            if not ok and Ents[entry.guid] == ent and ent:IsValid() then
                remove_entity(ent)
                if not owns_scene(request, world) then return end
            end
        end
    end
    -- 正常实体的回调可能仍引用这些原生对象，等 Lua 清理全部结束再退役。
    -- 占位表也必须去掉：新世界的 PopulateWorld 会遍历 Ents 并访问 components。
    local native_removed = remove_native_placeholders(world.GUID)
    if not owns_scene(request, world) then return end
    TheSim:StopAllSounds()
    log("removed entities", used/2, "orphan widgets", #orphan_widgets, "native placeholders", native_removed, "left", GetTableSize(Ents))
end

