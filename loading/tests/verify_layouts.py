"""Compare the real in-memory adapter with the official layouts using a local LuaJIT2 VM."""
import argparse,ctypes as c,hashlib,json,time,statistics,zipfile
from pathlib import Path
from verify_startup import reviewed_build

def main():
    cli=argparse.ArgumentParser(description=__doc__)
    for key in ("adapter","vm","scripts"):
        cli.add_argument("--"+key,type=Path,required=True)
    a=cli.parse_args()
    def check(cond,where):
        if not cond:raise RuntimeError(where)
    reviewed_build(a.scripts)
    check(hashlib.sha256(a.vm.read_bytes()).hexdigest()=="ffbae9249b1625f3407b8accc42a30b83f781cd94423eceed0c6af58a4cbfd80","VM")
    with zipfile.ZipFile(a.scripts) as z:
        data=[(f,z.read(f))for f in z.namelist() if f.startswith("scripts/map/static_layouts/") and f.endswith(".lua")]
    lib=c.CDLL(str(a.vm.resolve()));adapter=c.CDLL(str(a.adapter.resolve()))
    P,I,S,Z=c.c_void_p,c.c_int,c.c_char_p,c.c_size_t
    def bind(obj,name,ret,*args):
        fn=getattr(obj,name);fn.restype=ret;fn.argtypes=args
        return fn
    encode=bind(adapter,"encode",Z,S,S,Z,P,P)
    check(bind(adapter,"negative",I)(),"rejection")
    new=bind(lib,'luaL_newstate',P)
    init=bind(lib,'luaL_openlibs',None,P);close=bind(lib,'lua_close',None,P)
    load=bind(lib,'luaL_loadbuffer',I,P,S,Z,S);call=bind(lib,'lua_pcall',I,P,I,I,I)
    top=bind(lib,'lua_settop',None,P,I);text=bind(lib,'lua_tolstring',S,P,I,P)
    setg=bind(lib,'lua_setfield',None,P,I,S)
    def exec1(L,buf,label=b'@probe'):
        if load(L,buf,len(buf),label) or call(L,0,1,0): raise RuntimeError(text(L,-1,None))
    def start():
        L=new();check(L,"vm");init(L)
        exec1(L,b'if jit then jit.off() end');top(L,0)
        return L
    counts=[0,0,0]
    buf=c.create_string_buffer(max(len(s) for f,s in data))
    n=(c.c_uint*3)()
    def convert(f,source):
        used=encode(f.encode(),source,len(source),buf,n)
        check(used<len(source),"bounds")
        return buf[:used] if used else source
    compact=[];total=changed=0
    L=start()
    try:
        exec1(L,b'''function same(x,y)
                if type(x)~="table" then assert(type(x)==type(y) and x==y) return 1 end
                assert(type(y)=="table" and not rawequal(x,y) and #x==#y and getmetatable(y)==nil)
                local c=0
                for k,v in pairs(x) do c=c+same(v,y[k]) end
                for k in pairs(y) do assert(x[k]~=nil) end
                return c
            end''')
        for f,s in data:
            t=convert(f,s);compact.append((f,t))
            check(t.count(b'\n')==s.count(b'\n'),"lines")
            if s!=t:
                changed+=1
                for i in range(3):counts[i]+=n[i]
            top(L,0)
            for token,b in [(b"orig",s),(b"first",t),(b"second",t)]:
                exec1(L,b,b"@"+f.encode());setg(L,-10002,token)
            exec1(L,b'local c=same(orig,first); assert(c==same(first,second)); return c')
            total+=int(text(L,-1,None))
    finally:close(L)
    def cost(modified):
        L=start()
        try:
            startTime=time.perf_counter_ns()
            for f,s in data:
                # Exactly one parse and execution, including the preparation.
                if modified:s=convert(f,s)
                exec1(L,s,b'@'+f.encode());top(L,0)
            return round((time.perf_counter_ns()-startTime)/1e6,4)
        finally:close(L)
    check(len(data)==343 and changed>0 and total>counts[0],"coverage")
    pairs=[]
    for i in range(-2,7):
        pair=[0,0]
        for j in [i%2,1-i%2]:pair[j]=cost(j)
        if i>=0:pairs.append(pair)
    print(json.dumps(dict(files=len(data),changed=changed,fields=total,cells=counts[0],zeros=counts[1],runs=counts[2],
        saved=sum(len(a[1])-len(b[1])for a,b in zip(data,compact)),pairs_ms=pairs,
        median_pct=statistics.median(100*(b/a-1)for a,b in pairs)),indent=2))

if __name__=="__main__":main()
