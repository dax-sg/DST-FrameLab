"""Passive scheduler counters for this controller's own hidden Win64 children.
No suspension, thread changes, address inspection, external path logging or tracing session.
A single snapshot is shared by all active processes at each polling interval.
"""
import ctypes as C
import os, time, collections, struct, threading
DWORD=C.c_uint32
QWORD=C.c_uint64
SIZE=C.c_size_t
class ThreadInfo(C.Structure):
    _fields_=[("kernel",QWORD),("user",QWORD),("created",QWORD),("wait",DWORD),("unused",SIZE),
              ("pid",SIZE),("tid",SIZE),("priority",C.c_int32),("base",C.c_int32),
              ("context",DWORD),("state",DWORD),("reason",DWORD)]
if C.sizeof(SIZE)!=8 or C.sizeof(ThreadInfo)!=80:
    raise RuntimeError("Win64 required")
native=C.WinDLL("ntdll.dll")
system=native.NtQuerySystemInformation
system.argtypes=[DWORD,C.c_void_p,DWORD,C.POINTER(DWORD)]
system.restype=DWORD
win=C.WinDLL("kernel32.dll")
win.QueryUnbiasedInterruptTime.argtypes=[C.POINTER(QWORD)]
win.GetTickCount64.restype=QWORD
win.GetSystemTimes.argtypes=[C.POINTER(QWORD)]*3
class Trace:
    def __init__(self):
        self.block=C.create_string_buffer(2<<20)
        self.next=0.0
        self.started=time.perf_counter()
        self.owned={}
        self.meta={}
        self.rows=[]
        self.pending={}
        self.errors=[]
        self.stop=threading.Event()
        self.lags=[]
        self.sampleThread=None
        self.cores=C.create_string_buffer(64*48)
    def reference(self):
        # A single sleeping control thread in this launcher only, at the
        # same base priority (6) as the below-normal isolated children.
        win.GetCurrentThread.restype=C.c_void_p
        win.SetThreadPriority.argtypes=[C.c_void_p,C.c_int]
        win.GetThreadPriority.argtypes=[C.c_void_p]
        th=win.GetCurrentThread()
        if not win.SetThreadPriority(th,-2) or win.GetThreadPriority(th)!=-2:
            self.errors.append('control priority')
            return
        prev=time.perf_counter()
        while not self.stop.wait(.05):
            now=time.perf_counter()
            self.lags.append([round(now-self.started,5),round((now-prev)*1000,2)])
            prev=now
    def per_cpu(self):
        n=DWORD()
        if system(8,self.cores,len(self.cores),C.byref(n)) or n.value%48:
            return []
        return [struct.unpack_from("<qqq",self.cores,i) for i in range(0,n.value,48)]
    def add(self,role,pid,tid,started):
        if role not in ("Master","Caves","Client","test") or pid in self.owned or not tid:
            raise ValueError(role)
        if self.sampleThread is None:
            self.sampleThread=threading.Thread(target=self.reference,daemon=True)
            self.sampleThread.start()
        self.owned[pid]=(role,tid)
        self.meta[role]=round(started-self.started,6)
    def sample(self,force=False):
        now=time.perf_counter()
        if now<self.next and not force:return
        self.next=now+0.20
        if not self.owned:return
        try:
            idle,kernel,user,uptime=QWORD(),QWORD(),QWORD(),QWORD()
            win.GetSystemTimes(C.byref(idle),C.byref(kernel),C.byref(user))
            win.QueryUnbiasedInterruptTime(C.byref(uptime))
            result=self.snapshot()
            sample_wait(result,now,self.pending,self.owned)
            record={"cores":self.per_cpu(),"t":round(now-self.started,6),"coarse":win.GetTickCount64(),
                    "awake":uptime.value,"system":[idle.value,kernel.value,user.value],"roles":result,
                    "cost_us":round((time.perf_counter()-now)*1e6)}
            self.rows.append(record)
        except Exception as ex:
            if len(self.errors)<3:self.errors.append(type(ex).__name__+" "+str(ex)[:48])
    def snapshot(self):
        needed=DWORD()
        for _ in range(3):
            code=system(5,self.block,len(self.block),C.byref(needed))
            if code!=0xc0000004:break
            size=max(needed.value+65536,len(self.block)*2)
            if size>32*1024*1024:raise RuntimeError("process table cap")
            self.block=C.create_string_buffer(size)
        if code!=0:raise OSError(hex(code))
        offset=0; limited=min(needed.value,len(self.block))
        result={}
        while offset+256<=limited:
            step,count=struct.unpack_from("<II",self.block,offset)
            pid=struct.unpack_from("<Q",self.block,offset+80)[0]
            if pid in self.owned:
                role,tid=self.owned[pid]
                if offset+256+count*80>(offset+step if step else limited):
                    raise RuntimeError("entry size")
                cycles=struct.unpack_from("<Q",self.block,offset+24)[0]
                handles=struct.unpack_from("<I",self.block,offset+96)[0]
                reads,writes,other,rb,wb,ob=struct.unpack_from("<6Q",self.block,offset+208)
                switches=0;main=None;hist=collections.Counter()
                for n in range(count):
                    th=ThreadInfo.from_buffer(self.block,offset+256+80*n)
                    if th.pid!=pid:raise RuntimeError("unexpected child id")
                    switches+=th.context
                    state=th.state
                    reason=th.reason if state==5 else -1
                    hist[f"{state}/{reason}"]+=1
                    if th.tid==tid:
                        main=[state,reason,th.wait,th.context,th.user+th.kernel,th.priority]
                result[role]=[cycles,handles,reads,writes,rb,wb,switches,count,main,dict(hist)]
            if step==0 or len(result)==len(self.owned):break
            if step<256 or offset+step>limited:raise RuntimeError("invalid process offset")
            offset+=step
        return result
    def export(self):
        self.stop.set()
        if self.sampleThread:self.sampleThread.join(1)
        return {"reference_ms":self.lags,"starts":self.meta,"samples":self.rows,"errors":self.errors,
                "fields":["cycles","handles","reads","writes","read_bytes","write_bytes",
                          "summed_thread_switches","threads","main","states","optional_wait_chain"],
                "main":["state","wait_if_waiting","wait_ticks","switches","cpu_100ns","priority"]}

# Query the owner's main thread only after consecutive unchanged switch counts.
# Retain only node types and status codes. No object names, owner ids or stacks.
ad=C.WinDLL("advapi32.dll",use_last_error=True)
new=ad.OpenThreadWaitChainSession
new.restype=C.c_void_p;new.argtypes=[DWORD,C.c_void_p]
close=ad.CloseThreadWaitChainSession
close.argtypes=[C.c_void_p];close.restype=None
chain=ad.GetThreadWaitChain
chain.argtypes=[C.c_void_p,SIZE,DWORD,DWORD,C.POINTER(DWORD),C.c_void_p,C.POINTER(C.c_int)]
chain.restype=C.c_int
def inspect_wait(tid,owner):
    session=new(0,None)
    if not session:return {"status":C.get_last_error()}
    try:
        nodes=C.create_string_buffer(280*16)
        count=DWORD(16);cycle=C.c_int()
        if not chain(session,0,0,tid,C.byref(count),nodes,C.byref(cycle)):
            return {"status":C.get_last_error()}
        if not count.value or count.value>16 or struct.unpack_from('<II',nodes,8)!=(owner,tid):
            return {"status":"not-owned"}
        return {"cycle":bool(cycle.value),"nodes":[list(struct.unpack_from("<II",nodes,280*i)) for i in range(count.value)]}
    finally:close(session)
def sample_wait(sample,tick,meta,owned):
    for pid,(role,mainid) in owned.items():
        if role not in sample or not sample[role][8]:continue
        main=sample[role][8]
        if role not in meta or main[3]!=meta[role][0] or main[0]!=5:
            meta[role]=[main[3],tick,tick+.90]
        elif tick>meta[role][2]:
            meta[role][2]=tick+3.0
            sample[role].append(inspect_wait(mainid,pid))
