do
local p=AllPlayers[1]
if p then
p.components.health:SetInvincible(true)
print("[S13] ready",0,GetTick())
end
end
