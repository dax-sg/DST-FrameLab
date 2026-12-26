-- Publish the stock behavior tree's state only after a complete check.
-- Visit, Step, forceupdate and every fallback are left on the Lua side.
-- Replacing a core method or running a different script build disables it.
do
    local function install()
        if q(75)~=1 or q(36)~=1 then return end
        local util=require("jit.util")
        local function matches(f,first,last,code,keys)
            if G.type(f)~="function" or G.getfenv(f)~=G then return false end
            local info=util.funcinfo(f)
            if not info or info.linedefined~=first or info.lastlinedefined~=last or
               info.upvalues~=0 or info.gcconsts~=#keys or info.params~=1 or
               info.bytecodes~=1+#code or info.source~="scripts/behaviourtree.lua" then return false end
            for i=1,#code do if util.funcbc(f,i)~=code[i] then return false end end
            for i=1,#keys do if util.funck(f,-i)~=keys[i] then return false end end
            return true
        end
        local tree=G.rawget(G,"BT")
        local node=G.rawget(G,"BehaviourNode")
        if G.type(tree)~="table" or G.type(node)~="table" then return end
        local original=G.rawget(tree,"Update")
        local save=G.rawget(node,"SaveStatus")
        local pairs=G.rawget(G,"pairs")
        if G.type(pairs)~="function" or util.funcinfo(pairs).ffid~=5 or
           not matches(original,20,27,
               {313,66322,16843065,16908610,313,66322,16908601,16908610,313,66322,16974137,16908610,65835,262461,65611},
               {"root","Visit","SaveStatus","Step","forceupdate"}) or
           not matches(save,152,159,
               {65849,317,131385,65551,-2146893224,196918,131897,67240258,-2147285944,329746,84149817,16909890,50529350,2147157074,65611},
               {"lastresult","status","children","pairs","SaveStatus"}) then return end
        tree.Update=function(self)
            self.root:Visit()
            local root=self.root
            if pairs~=G.pairs or q(900,root,save,"status","lastresult","children","SaveStatus","__index")~=1 then
                root:SaveStatus()
            end
            self.root:Step()
            self.forceupdate=false
        end
        return true
    end
    if q(75)==1 and q(36)==1 and G.type(AddSimPostInit)=="function" then
        AddSimPostInit(function()
            local ok,installed=G.pcall(install)
            G.print("[FrameLab] BehaviourStatus="..(ok and installed and "1" or "0"))
        end)
    end
end


-- Refuse to narrow a query using prefab names or mod tags. Only these
-- stock bytecode shapes have a known, side-effect-free rejection prefix.
-- A missed match here only costs time. Other scripts use the saved entry.
