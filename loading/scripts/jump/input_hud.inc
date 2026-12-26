-- TheInput 的事件处理器：世界和 HUD 注册的回调都闭包着旧实体，换世界时恢复到世界加载前的状态。
local INPUT_PROCESSORS = { "onkey", "onkeyup", "onkeydown", "onmousebutton", "position", "oncontrol", "ontextinput", "ongesture" }

local function copy_input_handlers(owners)
    local input=rawget(_G,"TheInput")
    if type(input)~="table" then return end
    local copy = {}
    for _, name in ipairs(INPUT_PROCESSORS) do
        local processor = rawget(input,name)
        if processor ~= nil then
            local src=type(processor)=="table" and rawget(processor,"events")
            if type(src)~="table" then return end
            if owners then owners[name]=processor end
            local events = {}
            for event, handlers in next,src do
                if type(handlers)~="table" then return end
                local set = {}
                for handler, v in pairs(handlers) do
                    set[handler] = v
                end
                events[event] = set
            end
            copy[name] = events
        end
    end
    return copy
end

-- Some input mods replace a processor during GamePostInit. Never transplant
-- old closures into a replacement. Incompatible layouts require a fresh VM.
local function owns_input()
    local input=rawget(_G,"TheInput")
    if type(input)~="table" or not snapshot or not snapshot.input then return false end
    for _,name in ipairs(INPUT_PROCESSORS) do
        local processor=rawget(input,name)
        if not rawequal(processor,snapshot.input_owners[name])
           or (processor~=nil and type(rawget(processor,"events"))~="table") then return false end
    end
    return true
end

local function restore_input_handlers(copy)
    if not owns_input() then error("input owner changed",0) end
    for name, events in pairs(copy) do
        local fresh = {}
        for event, handlers in pairs(events) do
            local set = {}
            for handler, v in pairs(handlers) do
                set[handler] = v
            end
            fresh[event] = set
        end
        TheInput[name].events = fresh
    end
end

-- metaclass.lua 的 metatable_refs 是弱键表，但值强引用元表，元表又引用键（Lua 5.1 没有 ephemeron），
-- 所以 MetaClass 对象（典型是制作栏的排序器，连带整棵制作栏控件）永远不会被回收。
-- 原版每个 VM 只建一两次 HUD，看不出来；复用 VM 后每跳漏一份。
-- 表里的条目不能删（终结器运行时要用元表，删了会崩），只能切断循环：清空引用了已销毁控件的对象的内部数据。
require("metaclass")
local metaclass_refs = get_upvalue(MetaClass, "metatable_refs") or {}

local function references_dead_widget(data)
    for _, v in next, data do
        if type(v) == "table" then
            local inst = rawget(v, "inst")
            if type(inst) == "table" and inst.entity ~= nil and not inst.entity:IsValid() then
                return true
            end
        end
    end
    return false
end

local function release_metaclass_objects()
    local released = 0
    for _, mt in pairs(metaclass_refs) do
        if type(mt._) == "table" and references_dead_widget(mt._) then
            mt._ = {}
            released = released + 1
        end
    end
    return released
end

--------------------------------------------------------------------------
-- 旧界面的内存。控件之间通过 parent、children 和字段连成一棵树，只要有一个控件被留住（mod 的全局表、
-- 类的 upvalue、定时任务……路径有很多条），整棵树都释放不了，21 个 mod 时每跳约 116 MB。
-- 原版靠销毁 VM 回收。逐条切断路径不现实，这里清空已销毁控件的内容，被留住的只剩一个空壳。
-- 空壳吸收之后的所有调用，mod 留下的回调碰到它也不会报错。
--------------------------------------------------------------------------
local dead_widget_mt = {}
local dead_stub = setmetatable({}, dead_widget_mt)
local function no_parent() return nil end
dead_widget_mt.__index = function(_, key)
    -- 这两个返回空：沿着父控件往上找的循环才能结束。
    if key == "parent" then
        return nil
    elseif key == "GetParent" then
        return no_parent
    end
    return dead_stub
end
dead_widget_mt.__newindex = function() end
dead_widget_mt.__call = function() return dead_stub end
dead_widget_mt.__concat = function() return "" end
dead_widget_mt.__tostring = function() return "dead widget" end
dead_widget_mt.__unm = function() return 0 end
for _, op in ipairs({ "__add", "__sub", "__mul", "__div", "__mod", "__pow" }) do
    dead_widget_mt[op] = function() return 0 end
end

-- Widget:Kill clears inst.widget before removing the entity. Only retire
-- objects owned by this HUD at capture time, never arbitrary mod tables.
local function collect_widgets(root)
    local widgets,owners={root},{[root]=false}
    local i=1
    while i<=#widgets do
        local widget=widgets[i]
        i=i+1
        local inst=rawget(widget,"inst")
        if type(inst)=="table" and rawequal(rawget(inst,"widget"),widget) then owners[widget]=inst end
        local children=rawget(widget,"children")
        if type(children)=="table" then
            for _,child in next,children do
                if type(child)=="table" and owners[child]==nil then
                    owners[child]=false
                    widgets[#widgets+1]=child
                end
            end
        end
    end
    return widgets,owners
end

local function hollow_widget(widget,inst)
    if not rawequal(rawget(widget,"inst"),inst) or rawget(inst,"widget")~=nil then return end
    local entity=rawget(inst,"entity")
    if not entity or entity:IsValid()~=false then return end
    -- Even IsValid can be a mod callback. Check ownership once more before
    -- touching fields. A protected metatable must leave the object intact.
    if not rawequal(rawget(widget,"inst"),inst) or rawget(inst,"widget")~=nil
        or not rawequal(rawget(inst,"entity"),entity) then return end
    setmetatable(widget,dead_widget_mt)
    for key in next,widget do
        if key~="inst" then rawset(widget,key,nil) end
    end
    return true
end

local function retire_later(widgets,owners,...)
    local armed=false
    local function retire()
        if not armed then return end
        armed=false
        local batch,refs=widgets,owners
        widgets,owners=nil,nil
        local hollowed=0
        for _,widget in ipairs(batch) do
            local inst=refs[widget]
            if inst then
                local ok,done=pcall(hollow_widget,widget,inst)
                if ok and done then hollowed=hollowed+1 end
            end
        end
        log("hollowed old HUD widgets",hollowed,"of",#batch)
    end
    -- FrontEnd still references the HUD this frame. Declined and inline
    -- tasks must not clear it while OnDestroy is returning.
    local ok,task=pcall(function() return staticScheduler:ExecuteInTime(0,retire) end)
    if ok and task then armed=true else widgets,owners=nil,nil end
    return ...
end

local hud_hooked=false
local function hook_player_hud()
    if hud_hooked then return end
    local PlayerHud=require("screens/playerhud")
    local orig_destroy=type(PlayerHud)=="table" and rawget(PlayerHud,"OnDestroy")
    if type(orig_destroy)~="function" then return end
    hud_hooked=true
    PlayerHud.OnDestroy=function(self,...)
        if type(self)~="table" then return orig_destroy(self,...) end
        local widgets,owners=collect_widgets(self)
        return retire_later(widgets,owners,orig_destroy(self,...))
    end
end

