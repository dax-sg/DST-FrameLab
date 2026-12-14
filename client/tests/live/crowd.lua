do
 local p=AllPlayers[1]
 if p then
 local x,y,z=p.Transform:GetWorldPosition()
 p.components.health:SetInvincible(true)
 for i=1,120 do
 local s=SpawnPrefab("spider")
 s.persists=false s.entity:SetCanSleep(false)
 s.Transform:SetPosition(x+10*math.cos(i*.73),0,z+10*math.sin(i*.73))
 end
 print("[S13] ready",120)
 end
end
