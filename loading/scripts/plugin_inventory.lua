-- 由原生插件在 VM 就绪或 main.lua 完成后调用；参数只包含本次实际加载的插件。
local inventory = ...
if type(inventory) ~= "string" or inventory == "" then
    return
end

local state = rawget(_G, "DST_PLUGIN_INVENTORY")
if state == nil then
    state = { classes = setmetatable({}, { __mode = "k" }) }
    rawset(_G, "DST_PLUGIN_INVENTORY", state)

    local menu_modules = {
        ["screens/redux/mainscreen"] = true,
        ["screens/redux/multiplayermainscreen"] = true,
    }
    local menu_names = { MainScreen = true, MultiplayerMainScreen = true }

    function state.flush_log()
        -- debugprint 的 consolelogger 还依赖稍后 util.lua 才定义的 string.split。
        if not state.log_ready or type(string.split) ~= "function"
            or state.logged_inventory == state.inventory then return end
        for line in (state.inventory .. "\n"):gmatch("([^\n]*)\n") do
            print("[DstPlugins] " .. line)
        end
        state.logged_inventory = state.inventory
    end

    local function hook_logger()
        local add = rawget(_G, "AddPrintLogger")
        if not state.logger_hooked and type(add) == "function" then
            -- debugprint 返回后，main.lua 才注册 TheSim:LuaPrint；注册后再写正式客户端日志。
            rawset(_G, "AddPrintLogger", function(...)
                add(...)
                state.log_ready = true
                state.flush_log()
            end)
            state.logger_hooked = true
        end
    end

    local function dedicated()
        local net = rawget(_G, "TheNet")
        return net ~= nil and type(net.IsDedicated) == "function" and net:IsDedicated()
    end

    -- 列表挂在菜单下面，和游戏右下角的版本号一样跟着菜单显隐：切到别的界面时游戏会隐藏菜单，
    -- 控制台和弹窗压在菜单上面时菜单仍然显示，列表也照常显示。
    function state.ensure(screen)
        if dedicated() or type(screen) ~= "table" or not menu_names[screen.name] then
            return
        end
        local root = rawget(screen, "_dst_plugin_inventory")
        if root == nil then
            -- 此时菜单已构造完成；不要在 VM 初建、main.lua 尚未执行时加载界面模块。
            local Widget = require("widgets/widget")
            local Text = require("widgets/text")
            root = screen:AddChild(Widget("InstalledPlugins"))
            root:SetHAnchor(ANCHOR_RIGHT)
            root:SetVAnchor(ANCHOR_TOP)
            root:SetScaleMode(SCALEMODE_PROPORTIONAL)
            root:SetPosition(-10, -12)
            root:SetClickable(false)
            root.text = root:AddChild(Text(BODYTEXTFONT, 18))
            root.text:SetHAlign(ANCHOR_RIGHT)
            root.text:SetVAlign(ANCHOR_TOP)
            root.text:SetClickable(false)
            rawset(screen, "_dst_plugin_inventory", root)
        end
        local display_text = state.inventory:gsub("^已安装插件：\n", "", 1)
        local _, breaks = display_text:gsub("\n", "")
        local height = (breaks + 1) * 24 + 8
        root.text:SetRegionSize(260, height)
        root.text:SetPosition(-130, -height / 2)
        root.text:SetString(display_text)
    end

    function state.hook_class(name, class)
        if not menu_modules[name] or type(class) ~= "table" or state.classes[class] then
            return
        end
        state.classes[class] = true
        local constructor = class._ctor
        class._ctor = function(self, ...)
            constructor(self, ...)
            state.ensure(self)
        end
        local activate = class.OnBecomeActive
        class.OnBecomeActive = function(self, ...)
            if activate ~= nil then activate(self, ...) end
            state.ensure(self)
        end
    end

    function state.install()
        local current_require = rawget(_G, "require")
        if not state.require_hooked and type(current_require) == "function" then
            rawset(_G, "require", function(name, ...)
                local result = current_require(name, ...)
                state.hook_class(name, result)
                if name == "debugprint" then hook_logger() end
                state.flush_log()
                return result
            end)
            state.require_hooked = true
        end
        local package = rawget(_G, "package")
        if package ~= nil and type(package.loaded) == "table" then
            for name in pairs(menu_modules) do
                state.hook_class(name, package.loaded[name])
            end
        end
        local frontend = rawget(_G, "TheFrontEnd")
        if frontend ~= nil and type(frontend.screenstack) == "table" then
            for _, screen in ipairs(frontend.screenstack) do
                state.ensure(screen)
            end
        end
    end
end

state.inventory = inventory
-- late 入口在 main.lua 完成后执行，游戏的日志接收器已经注册。
if not state.logger_hooked and type(rawget(_G, "AddPrintLogger")) == "function" then
    state.log_ready = true
end
state.flush_log()
state.install()
