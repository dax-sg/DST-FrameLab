do
 local p=AllPlayers[1]
 if p then
 local x,y,z=p.Transform:GetWorldPosition()
 p.components.health:SetInvincible(true)
 local seen={}
 for i=0,639 do
 local k=i%10
 local name=k==8 and "treasurechest" or k==9 and "firepit" or "spider"
 local s=SpawnPrefab(name)
 s.persists=false
 s.entity:SetCanSleep(false)
 local a,b=(i%32-15.5)*.72,(math.floor(i/32)-9.5)*.66
 s.Transform:SetPosition(x+(a+b)*.70710678,0,z+(a-b)*.70710678)
 if name=="spider" then
 s:StopBrain()
 s.Physics:Stop()
 s.Physics:SetActive(false)
 s.AnimState:PlayAnimation("idle",true)
 elseif name=="firepit" and s.components.burnable and not s.components.burnable:IsBurning() then
 s.components.burnable:Ignite()
 end
 seen[#seen+1]=s
 end
 print("[S13] ready",#seen,GetTick())
 TheWorld:DoPeriodicTask(5,function()
 local ok=0
 for i,s in ipairs(seen) do if s:IsValid() and not s:IsAsleep() then ok=ok+1 end end
 print("[S13] activity",ok,GetTick())
 end)
 end
end
