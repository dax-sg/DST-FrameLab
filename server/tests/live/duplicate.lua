-- Compare the same query with a normal array, a metatable fallback and a registered list.
do
 local tag="flqa_765779_single"
 local x,z=14,-22
 local sim=G.TheSim
 local e=G.CreateEntity()
 e.persists=false
 e.entity:AddTransform()
 e.entity:SetCanSleep(false)
 e.Transform:SetPosition(x,0,z)
 e:AddTag(tag)
 local bad,count=0,0
 local function call(name,req,ban,one)
  local slow={}
  for i=1,#req do slow[i]=req[i] end
  G.setmetatable(slow,{})
  local r=sim:RegisterFindTags(req,ban,one)
  local a=sim:FindEntities(x,0,z,.5,req,ban,one)
  local b=sim:FindEntities(x,0,z,.5,slow,ban,one)
  local c=sim:FindEntities_Registered(x,0,z,.5,r)
  G.print("[QDUP]",name,#a,#b,#c,a[1]==e,b[1]==e,c[1]==e)
  count=count+1
  local want=(name=="missing" or name=="duplicate_cant") and 0 or 1
  if #a~=want or (want==1 and a[1]~=e) or #a~=#b or #a~=#c or a[1]~=b[1] or a[1]~=c[1] then bad=bad+1 end
 end
 call("single",{tag})
 call("two",{tag,tag})
 call("three",{tag,tag,tag})
 call("mixed_case",{tag,G.string.upper(tag)})
 for _,n in G.ipairs({4,8,16,32,33}) do
  local t={} for i=1,n do t[i]=tag end
  call("n"..n,t)
 end
 local tag2="flqa_765779_extra"
 e:AddTag(tag2)
 call("two_added",{tag,tag})
 call("two_unique",{tag,tag2})
 call("two_plus_one",{tag,tag2,tag})
 call("missing",{tag,"flqa_765779_absent"})
 call("duplicate_cant",{tag},{tag2,tag2})
 call("duplicate_any",{tag},nil,{tag2,tag2})
 e:RemoveTag(tag2)
 call("two_removed",{tag,tag})
 e:Remove()
 G.print("[QDUP_END]",bad)
 TEST.Equal("duplicate scenarios",count,16)
 TEST.Equal("expected entities in all three queries",bad,0)
 TEST.Metric("different",bad)
end
