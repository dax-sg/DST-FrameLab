-- Run from the client directory. Verify both packaged roles with no native
-- engine, no I/O or network hooks and an independent world reader.
local checks=0
local function test(x,msg) assert(x,msg) checks=checks+1 end
for _,client in ipairs({true,false}) do
    local root=client and "localmod/FrameLabClient/" or "../server/localmod/FrameLab/"
    for _,scenario in ipairs({"missing","unknown","rejected","no-loader","peer","no-reader","query-error","query-shape","query-profile","query-retry","public"}) do
        local g=setmetatable({print=function() end,ShardIndex={}}, {__index=_G})
        local read,loader,refused=0,0,0
        local ctx={is_client=client,mod_env={},import=function(name)
            test(name=="framelab_world.lua","world entry")
            if scenario=="no-reader" then error("optional module missing") end
            return function(mode,role)
                test(mode==2 and role==client,"save settings")
                read=read+1
                g.FrameLabSaveStatus=function() return {state="ready"} end
            end
        end}
        local pkg={loadlib=function(_,sym)
            if sym=="luaopen_framelab_loading" then
                if scenario=="no-loader" then return nil end
                return function()
                    loader=loader+1
                    if scenario=="public" then return "join=1 jump=0 layout=public-lua" end
                    return "join=1 jump=0"
                end
            end
            test(sym=="luaopen_framelab_dst","engine entry")
            if scenario=="missing" then return nil,"missing" end
            return function()
                if scenario=="rejected" then return -9 end
                if scenario:match("^query%-") then
                    return function(k)
                        if scenario=="query-error" then error("stale native interface") end
                        if k==932 then
                            if scenario=="query-shape" then return {} end
                            return client and 11500 or 11200
                        end
                        if scenario=="query-profile" and k==936 then return 0/0 end
                        if scenario=="query-retry" and k==938 then return "old" end
                        return 0
                    end
                end
                return nil
            end
        end}
        local open=setfenv(assert(loadfile(root.."framelab_runtime.lua")),{GLOBAL=g})(ctx)
        local function decline()refused=refused+1 end
        local compat={save_mode=2,external=scenario=="peer"}
        if client then open(pkg,"test.dll",decline,1,0,0,0,0,0,compat)
        else open(pkg,"test.dll",decline,1,0,compat) end
        test(g.FrameLabSnapshot==nil,"no active engine")
        test(read==(scenario=="no-reader" and 0 or 1),"independent world reader")
        test(loader==((scenario=="peer" or scenario=="no-loader") and 0 or 1),"owner isolation")
        test(refused==(scenario=="rejected" and 1 or 0),"decline notification")
        local status=g.FrameLabLoadingStatus()
        test(status==(scenario=="peer" and "standalone-present" or scenario=="no-loader" and
            "unavailable" or scenario=="public" and "join=1 jump=0 layout=public-lua" or "join=1 jump=0"),"independent loader")
        do
            local c=g.FrameLabCompatibility()
            test(c.loading==status and c.save_state==(scenario=="no-reader" and "unavailable" or "ready"),"diagnostic state")
            if scenario:match("^query%-") then
                test(c.reason_code=="native-interface" and g.FrameLabModuleMetric==nil and
                    g.FrameLabMetricBatch==nil and g.FrameLabResourceBatch==nil,"no half-published metrics")
            elseif scenario=="public" then
                test(c.reason_code=="game-layout","unknown executable")
            end
            if scenario=="rejected" then
                test(c.native_code==-9 and c.reason_code=="native-rejected" and c.reason:find("-9",1,true),"native rejection")
                c.native_code=0
                test(g.FrameLabCompatibility().native_code==-9,"diagnostic copy")
            end
            test(not c.native and c.game_build==0 and c.version==(client and "1.15.0" or "1.12.0"),
                "portable diagnostic")
        end
    end
end
print("Fallback and independent loader checks", checks)
