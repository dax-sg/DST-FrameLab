-- Only executed in a fresh isolated lua51DS.dll state by verify_saves.py.
local jump,constants,mods,assets,upgrade=...
local function noop() end
print=noop
function defaults()
    return {current_world_asset="forest",last_world_asset="forest",last_asset_set="BACKEND",current_asset_set="BACKEND",
        last_world_specialevent="winters_feast",current_world_specialevent="winters_feast"}
end
Settings=defaults()
external={left=true}
TUNING={}
TheNet.GetServerListing=function()return {} end
EventProcessor={}; TheInput={}
scheduler=setmetatable({},{ExecutePeriodic=noop})
staticScheduler={}
function staticScheduler:ExecuteInTime(_,fn)
    timer={fn=fn,Cancel=function(self)self.cancelled=true end}
    return timer
end
function TheSim:GetPersistentString(file,cb) if sync then cb(false,nil) else pending=cb end end
ModManager={mods={},enabledmods={"fixture"},failedmods={},RegisterPrefabs=noop}
function ModManager:SetPostEnv() TUNING.registered=1;TUNING.other.permanent=true end
function ModManager:RemoveBadMod(name) self.failedmods[#self.failedmods+1]=name end
function ModManager:DisplayBadMods() end
function ModInfoname(s) return s end
resets,removed,clears,received=0,0,0,0
function LoadMapFile() resets=resets+1 end
function OnNetworkDisconnect() end
function GetStaticTick() return 40 end
function InGamePlay()return inGamePlay end
function MetaClass() end
package.loaded.metaclass={}
ModWrangler=ModManager
local mod={modname="fixture",postinitfns={SimPostInit={function() if failmod then error("intentional failure") end end}}}
function ModManager:GetMod() return mod end
function TheSim:LoadPrefabs(names) ops[#ops+1]="load "..names[1] end
function TheSim:UnloadPrefabs(names) ops[#ops+1]="unload "..names[1] end
ops={}
LoadAccessibleKlumpFiles=noop;ShowLoading=noop;KeepAlive=noop;RegisterAllDLC=noop
PREFABFILES={};AllRecipes={}
EntityScript={}
function world()
    return {components={},replica={_={}},prefab="world",Remove=function()removed=removed+1 end}
end
TheWorld=world()
TheCamera={SetDefault=noop,Snap=noop,SetOnUpdateFn=noop}
TheSim.HandleAllSnowSymbols=noop
EmitterManager={}
Ents={}
package.loaded.equipslotutil={}
package.loaded.worldtiledefs={}
package.loaded.savefileupgrades={upgrades={}}
KnownModIndex={GetModsToLoad=function()return {"fixture"} end}
arg={}
assert(loadstring(constants,"@scripts/constants.lua"))()
assert(loadstring(mods,"@scripts/mods.lua"))()
stock_assets=assert(loadstring(assets.."\nreturn LoadAssets","@scripts/gamelogic.lua"))()
stock_upgrade=assert(loadstring(upgrade.."\nreturn UpgradeSaveFile","@scripts/gamelogic.lua"))()
assert(install(1,true))
local function ok()return "ok"end
local function roads(mode)
    if (mode=="check" and badcheck) or (mode==nil and badcleanup) then return end
    return "empty"
end
return assert(loadstring(jump,"@fastjump.lua"))(ok,roads,ok,function()clears=clears+1 end)
