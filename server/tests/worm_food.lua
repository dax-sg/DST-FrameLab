-- Run the actual EatFoodAction taken from the target game's scripts.zip.
-- Candidates are returned in engine order, never sorted by GUID or distance.
local items,queries,tests={},0,0
TUNING={WORM_EATING_COOLDOWN=4,WORM_FOOD_DIST=23}
ACTIONS={EAT=1,PICKUP=2,PICK=3,HARVEST=4}
BufferedAction=function(inst,target,action) return {inst=inst,target=target,action=action} end
local allow=true
TheSim.FindEntities=function(_,x,y,z,dist,must,cant,oneof)
    assert(allow and x==9 and y==0 and z==4 and dist==23 and must==nil)
    assert(#cant==2 and cant[1]=="INLIMBO" and cant[2]=="outofreach")
    assert(#oneof==7 and oneof[6]=="pickable" and oneof[7]=="harvestable")
    queries=queries+1
    return items
end
local bag,full,busy,cooldown
local worm={prefab="worm",sg={HasStateTag=function(_,tag)assert(tag=="busy") return busy end},
    Transform={GetWorldPosition=function()return 9,0,4 end},components={
        inventory={FindItem=function(_,fn)if bag and fn(bag) then return bag end end,
            IsFull=function()return full end},
        eater={TimeSinceLastEating=function()return cooldown end,CanEat=function(_,v)return v.edible end}
    }}
local function food(id)
    local item={GUID=id,age=9,edible=true,ground=true,prefab="meat"}
    item.components={inventoryitem={canbepickedup=true,IsHeld=function()return item.held end}}
    function item:GetTimeAlive()return self.age end
    function item:IsOnValidGround()return self.ground end
    return item
end
local a,b=food(15),food(3)
local young,held,water,locked,inedible=food(4),food(8),food(11),food(18),food(12)
young.age=8
held.held=true
water.ground=false
locked.components.inventoryitem.canbepickedup=false
inedible.edible=false
local function pickable(name,yes)
    return {prefab=name,GetTimeAlive=function()return 19 end,
        components={pickable={caninteractwith=yes,CanBePicked=function()return true end}}}
end
local bush,self,dead=pickable("berrybush",true),pickable("worm",true),pickable("grass",false)
local crop={prefab="crop",GetTimeAlive=function()return 3 end,
    components={crop={IsReadyForHarvest=function()return true end}}}
local function check(action,target)
    local n=queries
    local result=FL7Worm(worm)
    assert(queries==n+(allow and 1 or 0))
    if action then
        assert(result and result.inst==worm and result.target==target and result.action==action)
    else assert(result==nil) end
    tests=tests+1
end
items={crop,bush,young,held,water,locked,inedible,a,b}
check(ACTIONS.PICKUP,a)
items[8],items[9]=b,a
check(ACTIONS.PICKUP,b)
items={crop,dead,self,held,bush}
check(ACTIONS.PICK,bush)
items={dead,self,water,crop}
check(ACTIONS.HARVEST,crop)
items={young,held,water,locked,inedible}
check()
items={a,b}
allow=false
bag=b
check(ACTIONS.EAT,b)
busy=true
check()
busy=false
cooldown=3
check()
cooldown=nil
bag=inedible
full=true
check()
allow=true
full=false
cooldown=4
check(ACTIONS.PICKUP,a)
-- Repeated orders exercise both VM modes and hot loops with the same set.
for n=1,128 do
    items[1],items[2]=items[2],items[1]
    check(ACTIONS.PICKUP,items[1])
end
print("Worm stock food decisions",tests,"ordered queries",queries,"jit",jit.status())
