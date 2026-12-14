local realdone=TEST.Done
local function spatial()
    --[[SPATIAL]]
end
local function index()
    --[[INDEX]]
end
local function mobility()
    --[[EQUIVALENCE]]
end
local function first()
    TEST.Done=realdone
    local function second()
        TEST.Done=realdone
        TEST.After(0.15,mobility)
    end
    TEST.Done=second
    TEST.After(0.15,index)
end
TEST.Done=first
spatial()