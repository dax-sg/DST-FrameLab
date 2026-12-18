-- Minimal simulation of DontStarveLuaJIT2's per-package Lua reader.
-- Use setfenv as for an ordinary loadfile() chunk.
return function(path)
    local root = assert(path:match("^(.-)plugin_main%.lua$"))
    return function(ctx)
        local env = getfenv(1)
        function ctx.import(name)
            assert(name == "plugin_main.lua" or name == "framelab_runtime.lua")
            return setfenv(assert(loadfile(root..name)), env)(ctx)
        end
        return ctx.import("plugin_main.lua")
    end
end
