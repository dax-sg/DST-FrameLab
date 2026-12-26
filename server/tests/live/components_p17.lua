-- Offline QA only. After both shards have loaded, run from the server console.
-- Never install this fixture as a gameplay mod. It creates temporary objects.
do
 local e=CreateEntity()
 e.persists=false
 local id=e.GUID
 local p=e.entity
 local t=p:AddTransform()
 local t2=p:AddTransform()
 local a=p:AddAnimState()
 local a2=p:AddAnimState()
 local f=p:AddFollower()
 local f2=p:AddFollower()
 local n=p:AddNetwork()
 local old=e.Network
 local n2=p:AddNetwork()
 local same=e.Network==old
 local ok=e.actionreplica~=nil and e.actionreplica.modactioncomponents~=nil
 local hot,hotnet=true,true
 for i=1,300 do
  local q=p:AddTransform()
  local r=p:AddNetwork()
  hot=hot and q==t2 and e.Transform==t2
  hotnet=hotnet and r==n2 and e.Network==old and e.actionreplica~=nil
 end
 local x=e.Transform
 e.Transform='probe_override'
 local v
 for i=1,200 do v=p:AddTransform() end
 local vt=type(v)
 local yt=type(e.Transform)
 local identity=v==x
 e.Transform=x
 e.entity:SetPristine()
 local calls=0
 e:ListenForEvent('onremove',function() calls=calls+1 end)
 e:Remove()
 local removed=not e:IsValid() and Ents[id]==nil
 local fresh=CreateEntity()
 fresh.persists=false
 fresh.entity:AddTransform()
 local clean=fresh:IsValid() and fresh.GUID~=id and Ents[fresh.GUID]==fresh and fresh.Transform~=x
 fresh:Remove()
 print('[FL17_COMP]',table.concat({tostring(t==t2),tostring(a==a2),tostring(f==f2),tostring(n==n2),tostring(same),tostring(ok),tostring(hot),tostring(hotnet),vt,yt,tostring(identity),tostring(calls),tostring(removed),tostring(clean)},'/'))
end
