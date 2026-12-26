--------------------------------------------------------------------------
local function capture_gamelogic(on_files_loaded)
    local on_purchase = get_upvalue(on_files_loaded, "OnUpdatePurchaseStateComplete")
    local do_reset = get_upvalue(on_purchase, "DoResetAction")
    local do_load_world_file = get_upvalue(do_reset, "DoLoadWorldFile")
    local do_init_game, index = get_upvalue(do_load_world_file, "DoInitGame")
    internals.UpgradeSaveFile = get_upvalue(do_load_world_file, "UpgradeSaveFile")
    internals.DoInitGame = do_init_game
    if type(do_init_game) ~= "function" or type(internals.UpgradeSaveFile) ~= "function" then
        log("failed to capture gamelogic internals, falling back to vanilla")
        internals.DoInitGame = nil
        return
    end
    -- 原版路径加载第一个世界时先记快照。upvalue 是共享的，换一次对所有闭包都生效。
    debug.setupvalue(do_load_world_file, index, function(...)
        take_snapshot()
        run_world_init(do_init_game, ...)
    end)
end

-- 蘑菇慕斯的 T 键控制台每次建界面都重算物品列表：全部 prefab 乘以十几个列表的线性查找，
-- 21 个 mod 时约 14 秒，占恢复玩家的绝大部分。结果在同一个 VM 里不变，只算一次。
local function cache_tmip_item_lists(item_list_control)
    local orig_init=type(item_list_control)=="table" and rawget(item_list_control,"Init")
    if type(orig_init)~="function" then return false end
    local lists
    local function remember(self,...)
        local list=rawget(self,"list")
        if select("#",...)==0 and type(list)=="table" then lists=list end
        return ...
    end
    item_list_control.Init=function(self,...)
        if type(self)~="table" or select("#",...)~=0 then return orig_init(self,...) end
        if lists==nil then return remember(self,orig_init(self)) end
        self.list=lists
    end
    return true
end

local orig_require = require
local shardindex_hooked = false
local tmip_hooked = false
local function inspect_module(name,...)
    if name == "TMIP/itemlistcontrol" and not tmip_hooked then
        tmip_hooked = cache_tmip_item_lists(...)
    end
    if name == "shardindex" and not shardindex_hooked then
        local shard=rawget(_G,"ShardIndex")
        local orig_load=type(shard)=="table" and rawget(shard,"Load")
        if type(orig_load)=="function" then
            shardindex_hooked=true
            shard.Load=function(self,callback,...)
                if type(callback)=="function" and internals.DoInitGame==nil then
                    capture_gamelogic(callback)
                end
                return orig_load(self,callback,...)
            end
        end
    end
    return ...
end
rawset(_G, "require", function(name,...)
    if (name=="TMIP/itemlistcontrol" and not tmip_hooked) or (name=="shardindex" and not shardindex_hooked) then
        return inspect_module(name,orig_require(name,...))
    end
    return orig_require(name,...)
end)

