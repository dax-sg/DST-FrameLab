-- Test driver for a fresh temporary world. Labels are serial numbers, not GUIDs.
local sim=G.TheSim
local snap=G.rawget(G,"FrameLabSnapshot")
local before=snap and snap()
local tag="flqa_765779_visible"
local wanted={tag}
local slow=G.setmetatable({tag},{})
local reg=sim:RegisterFindTags({tag})
local classid="flqa_765779_secondary"
local exid="flqa_765779_excluded"
local withid=sim:RegisterFindTags({tag},{exid},{classid})
local x,y,z=10,0,-18
local e,idx={},{}
local count,miss,order,first,bad,invalid=0,0,0,0,0,0
local function add(i,px,py,pz)
 local a=G.CreateEntity()
 a.persists=false
 a.entity:AddTransform()
 a.entity:SetCanSleep(false)
 a.Transform:SetPosition(x+px,y+py,z+pz)
 a:AddTag(tag)
 if i%2==1 then a:AddTag(classid) end
 if i%5==0 then a:AddTag(exid) end
 e[i]=a idx[a]=i
end
local function take(q)
 local h,s,t,prev=0,{}, {},-1
 local n=#q
 for j=1,n do
  local a=q[j]
  local k=idx[a]
  if not k or t[k] or not a:IsValid() or G.Ents[a.GUID]~=a then invalid=invalid+1 end
  if k then
   t[k]=true
   local xx,yy,zz=a.Transform:GetWorldPosition()
   local d2=(xx-x)^2+(yy-y)^2+(zz-z)^2
   if d2+1e-6<prev then bad=bad+1 end
   prev=d2
   h=(h*65599+k)%2147483629
   if j<=16 then s[#s+1]=k end
  end
 end
 local m=0
 for j=1,#e do if t[j] then m=(m*65599+j)%2147483629 end end
 return n,m,h,idx[q[1]] or 0,G.table.concat(s,",")
end
local function test(name,r,kind)
 local a,b,c
 if kind==1 then
  a=sim:FindEntities(x,y,z,r,wanted,{exid},{classid})
  b=sim:FindEntities(x,y,z,r,slow,{exid},{classid})
  c=sim:FindEntities_Registered(x,y,z,r,withid)
 else
  a=sim:FindEntities(x,y,z,r,wanted)
  b=sim:FindEntities(x,y,z,r,slow)
  c=sim:FindEntities_Registered(x,y,z,r,reg)
 end
 local n,m,h,f,s=take(a)
 local nb,mb,hb,fb,sb=take(b)
 local nc,mc,hc,fc,sc=take(c)
 count=count+1
 if n~=nb or m~=mb or n~=nc or m~=mc then miss=miss+1 end
 if h~=hb or h~=hc then order=order+1 end
 if f~=fb or f~=fc then first=first+1 end
 G.print("[QEDGE]",name,n,m,h,f,nb,mb,hb,fb,nc,mc,hc,fc,s,sb,sc)
 return n
end
local anchor=G.CreateEntity()
anchor.persists=false
anchor.entity:AddTransform()
anchor.entity:SetCanSleep(false)
anchor.Transform:SetPosition(x,y,z)
local nt,nf,oracle,unranked=0,0,0,0
for i=1,128 do add(i,(i%5+1)/8,0,0) end
TEST.After(.33,function()
 for p=1,5 do
  for i=1,128 do
   local d
   if p==1 then d=i%5+1
   elseif p==2 then d=1+i%2
   elseif p==3 then d=((i*17+i*i)%15)+1
   elseif p==4 then d=129-i
   else d=1+((i-1)%16) end
   e[i]:AddTag(tag)
   e[i].Transform:SetPosition(x+d/128,y,z)
  end
  for n=128,1,-1 do
   if n==128 or n==96 or n==65 or n==64 or n==63 or n==49 or n==48 or n==41 or n==40 or n==35 or n==34 or n==33 or n==32 or n==31 or n==25 or n==24 or n==16 or n==8 or n==4 or n==2 then
    local name="m"..p.."_"..n
    test(name,2)
    local a=sim:FindEntities(x,y,z,2,wanted)
    local b=sim:FindEntities(x,y,z,2,slow)
    local c=sim:FindEntities_Registered(x,y,z,2,reg)
    if #a~=n or #b~=n or #c~=n then miss=miss+1 end
    for k=1,n do
     if a[k]~=b[k] then nt=nt+1 end
     if b[k]~=c[k] then oracle=oracle+1 end
    end
    if G.FindEntity then
     local hit=G.FindEntity(anchor,2,nil,wanted)
     local ref=G.FindEntity(anchor,2,nil,slow)
     if not hit or not ref then unranked=unranked+1 end
     if hit~=ref then nf=nf+1 end
     G.print("[QPICK]",name,idx[hit] or 0,idx[ref] or 0,idx[a[1]] or 0,idx[b[1]] or 0)
    end
   end
   e[n]:RemoveTag(tag)
  end
 end
 TEST.Equal("100 scenarios",count,100)
 TEST.Equal("no stale or duplicate",invalid,0)
 TEST.Equal("ascending distance",bad,0)
 TEST.Equal("same membership across APIs",miss,0)
 TEST.Equal("slow and registered agreement",oracle,0)
 TEST.Equal("identical tie order",order,0)
 TEST.Equal("identical order at every position",nt,0)
 TEST.Check("FindEntity available",G.type(G.FindEntity)=="function")
 TEST.Equal("same first",first,0)
 if G.FindEntity then
  TEST.Equal("actors found",unranked,0)
  TEST.Equal("FindEntity selected same actor",nf,0)
 end
 TEST.Metric("different_order",order)
 TEST.Metric("different_first",first)
 TEST.Metric("slot_diff",nt)
 TEST.Metric("pick_diff",nf)
 TEST.Metric("cases",count)
 TEST.Metric("membership",miss)
 if before then
  local after=snap()
  TEST.Metric("queries",after[37]-before[37])
  TEST.Metric("registered",after[49]-before[49])
  TEST.Metric("guid_error",after[47]-before[47])
 end
 anchor:Remove()
 for i=1,128 do e[i]:Remove() end
 TEST.After(.25,function() TEST.Done() end)
end)
