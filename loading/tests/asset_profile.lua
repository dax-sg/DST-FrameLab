-- Optional Windows LuaJIT fixture in a separate CLI process.
-- Name literals are scanned offline. No files are loaded from the game here.
do
    local ffi=require("ffi")
    ffi.cdef[[int QueryPerformanceCounter(int64_t*); int QueryPerformanceFrequency(int64_t*);]]
    local buf=ffi.new("int64_t[1]")
    assert(ffi.C.QueryPerformanceFrequency(buf)~=0)
    local hz=tonumber(buf[0])
    local function now()
        assert(ffi.C.QueryPerformanceCounter(buf)~=0)
        return tonumber(buf[0])/hz
    end
    local types,files={},{}
    local function addpair(a,b)
        types[#types+1]=a
        files[#files+1]=b
    end
    -- @LITERALS
    local times=6
    local function bench(filter)
        local hit=0
        local begin=now()
        for _=1,times do
            for i=1,#files do
                if filter(files[i],types[i]) then hit=hit+1 end
            end
        end
        return (now()-begin)*1000,hit
    end
    for _,dedicated in ipairs({true,false}) do
        env.TheNet={IsDedicated=function() return dedicated end}
        local subject=env.ShouldIgnoreResolve
        for i=1,#files do assert(stock_filter(files[i],types[i])==subject(files[i],types[i])) end
        for j=0,9 do
            local a,b,x,y
            if j%2==0 then a,x=bench(stock_filter);b,y=bench(subject)
            else b,y=bench(subject);a,x=bench(stock_filter) end
            assert(x==y)
            if j>0 then
                print(string.format("P10 assets jit=%d dedicated=%d pass=%d literals=%d calls=%d hits=%d stock_ms=%.5f candidate_ms=%.5f",
                    jit.status() and 1 or 0,dedicated and 1 or 0,j,#files,#files*times,x,a,b))
            end
        end
    end
end
