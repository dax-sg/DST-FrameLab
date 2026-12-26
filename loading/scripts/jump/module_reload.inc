local orig_LoadMapFile = LoadMapFile

-- 只有目标世界和当前 VM 的内容完全相同才能复用；否则走原版流程重建 VM（这时旧世界随 VM 一起销毁）。


-- 已知依赖全新 VM 的 mod 的目录名。启用了其中任何一个就走原版流程。
local INCOMPATIBLE_MODS = {}

-- 这些模块把实体存在局部变量里反复用，为了省调用不问它们还在不在：世界还在，它们就还在。
-- 插件拆了世界，模块却留着，再用就在 C 层崩溃（True Range+ 的 Transform:SetPosition）。
-- 原版每个世界都是新 VM，模块也是新的，所以这里也重新加载一遍。
local MODULES_TO_RELOAD = {
    ["workshop-3819645697"] = { "true_range/lines" }, -- True Range+
}

uses_incompatible_mod = function()
    for _, name in ipairs(ModManager.enabledmods) do
        if INCOMPATIBLE_MODS[name] then
            return name
        end
        -- 模块改了名就没法重新加载了，不能接着用旧的
        for _, module in ipairs(MODULES_TO_RELOAD[name] or {}) do
            if package.loaded[module] == nil then
                return name
            end
        end
    end
    return nil
end

-- 重新运行模块，结果放回原来的表：别的文件拿着的是这张表。新函数里引用的是新表，同一个局部变量
-- 的上值是共享的，改掉就都指向原来的表了。别人设进去的字段（比如 Lines.opacity）新模块没有，留着。
local function reload_module(name)
    local old = package.loaded[name]
    package.loaded[name] = nil
    local ok, fresh = pcall(require, name)
    package.loaded[name] = old
    if not ok or type(fresh) ~= "table" then
        log("cannot reload module", name, fresh)
        return false
    end
    for _, fn in pairs(fresh) do
        if type(fn) == "function" then
            local i = 1
            local upvalue_name, value = debug.getupvalue(fn, i)
            while upvalue_name ~= nil do
                if value == fresh then
                    debug.setupvalue(fn, i, old)
                end
                i = i + 1
                upvalue_name, value = debug.getupvalue(fn, i)
            end
        end
    end
    local recorded = snapshot.funcs[old]
    for k, v in pairs(fresh) do
        old[k] = v
        -- 下一次恢复快照时不能把旧函数放回来
        if recorded ~= nil and type(v) == "function" then
            recorded[k] = v
        end
    end
    return true
end

-- 返回没能重新加载的 mod 的名字
local function reload_stateful_modules()
    for _, name in ipairs(ModManager.enabledmods) do
        for _, module in ipairs(MODULES_TO_RELOAD[name] or {}) do
            if not reload_module(module) then
                return name
            end
        end
    end
    return nil
end

