-- Private synthetic trees only. Run after simulation boot, before timing.
-- Do not modify the classes, actual brains or any global behavior callback.
local function check_status()
    local state=G.FrameLabSnapshot
    local function node()
        return G.setmetatable({status="OLD",lastresult="PREV"},G.BehaviourNode)
    end
    local a,b,c=node(),node(),node()
    local self={root=a,forceupdate=true}
    local phase, visits, steps = 0,0,0
    function a:Visit()
        G.assert(phase==0)
        phase=1
        visits=visits+1
        a.status,b.status,c.status="VISITED","SECOND","THIRD"
    end
    function a:Step()
        G.assert(phase==1 or phase==2)
        G.assert(a.lastresult=="VISITED" and b.lastresult=="SECOND")
        steps=steps+1
        phase=3
    end
    a.children={b,c}
    local n=state()
    G.BT.Update(self)
    local nextn=state()
    G.assert(not self.forceupdate and phase==3 and steps==1 and visits==1 and c.lastresult=="THIRD")
    G.assert(nextn[69]==n[69]+1 and nextn[70]==n[70]+3)
    -- A later sibling can inspect earlier state and assign a custom result.
    a.lastresult,b.lastresult,c.lastresult="priorA","priorB","priorC"
    self.forceupdate=true
    phase=0
    local called=0
    function c:SaveStatus()
        G.assert(phase==1 and a.lastresult=="VISITED" and b.lastresult=="SECOND" and self==c)
        G.assert(c.lastresult=="priorC")
        c.lastresult="CUST"
        called=called+1
        phase=2
    end
    G.BT.Update(self)
    local fallback=state()
    G.assert(called==1 and c.lastresult=="CUST" and phase==3 and steps==2 and visits==2)
    G.assert(not self.forceupdate and fallback[69]==nextn[69] and fallback[71]==nextn[71])
    phase=0
    c.SaveStatus=nil
    G.BT.Update(self)
    local done=state()
    G.assert(done[69]==fallback[69]+1 and c.lastresult=="THIRD" and phase==3 and steps==3)
    G.print("[FRAMEQA] fast fallback fast verified")
end
G.rawset(G,"MyLabReport",function(n)if n==0 then check_status() end end)

