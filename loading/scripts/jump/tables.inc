-- TUNING 里的表不一定属于 TUNING。EditedAnims 把自己的 mod 环境放在 TUNING.EDITED_ANIM.env，
-- 环境里的 GLOBAL 就是 _G：顺着拷贝会把整个全局表（21 个 mod 时 25 万张表）都放进快照，
-- 恢复时再按下标写回，快照后增删过元素的数组（比如制作栏分类）就整体错位，ModManager 的回调也被换回旧函数。
-- 所以只拷贝 TUNING 自己的数据：全局表、其他全局变量和模块指向的表、mod 环境、带元表的对象只记引用。
local function foreign_tables()
    local foreign = { [_G] = true }
    for _, v in next, _G do
        if type(v) == "table" and v ~= TUNING then
            foreign[v] = true
        end
    end
    for _, v in next, package.loaded do
        if type(v) == "table" then
            foreign[v] = true
        end
    end
    for _, env in ipairs(ModManager.mods) do
        foreign[env] = true
    end
    return foreign
end

local function copy_data_table(t, seen, foreign, copies)
    local copy = {}
    seen[t] = copy
    copies[copy] = t  -- restore the original object, including shared and cyclic references
    for k, v in next, t do
        if type(v) == "table" and not foreign[v] and debug.getmetatable(v) == nil then
            copy[k] = seen[v] or copy_data_table(v, seen, foreign, copies)
        else
            copy[k] = v
        end
    end
    return copy
end

-- Record only keys introduced by a world init. Late edits and one-shot
-- GamePostInit registrations must survive a round trip. No foreign table
-- is traversed, even if it replaces a nested table from the snapshot.
local function extra_fields()
    local out = {}
    for copy, t in next, snapshot.tuning_copies do
        for k in next, t do
            if rawget(copy, k) == nil then
                local keys = out[copy] or {}
                out[copy], keys[k] = keys, true
            end
        end
    end
    return out
end

local preserved_fields
local function keep_vm_fields(before)
    if not before or not preserved_fields then return end
    for copy, keys in next, extra_fields() do
        for k in next, keys do
            if not before[copy] or not before[copy][k] then
                local kept = preserved_fields[copy] or {}
                preserved_fields[copy], kept[k] = kept, true
            end
        end
    end
end

local function world_fields(before)
    local added = extra_fields()
    for copy, keys in next, before do
        if added[copy] then
            for k in next, keys do added[copy][k] = nil end
        end
    end
    return added
end

local function restore_data_table(t, copy, copies, seen, added)
    if seen[copy] then return end
    seen[copy] = true
    if t ~= copies[copy] then error("TUNING identity changed", 0) end
    local keys = added and added[copy]
    if keys then
        for k in next, keys do rawset(t, k, nil) end
    end
    for k, v in next, copy do
        local original = copies[v]
        if original then
            rawset(t, k, original)
            restore_data_table(original, v, copies, seen, added)
        else
            rawset(t, k, v)
        end
    end
end

