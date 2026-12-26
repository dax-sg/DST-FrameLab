"""Audit diagnostic chunks and reconstruct the instrumented Lua text in memory.
Offline only. There are no writes or calls to the game.
"""
from pathlib import Path
import argparse
import hashlib
import json

ROOT=Path(__file__).resolve().parents[2]
def modify(text,*pairs):
    for a,b in pairs:
        if text.count(a)!=1:
            raise ValueError('Changed script structure')
        text=text.replace(a,b)
    return text

H="""-- Diagnostic ONLY, same native DLL. Observe live values during unscored combat.
local obs={traversals=0,nodes=0,node_bad=0,queues=0,items=0,slot_bad=0,count_bad=0,
  food=0,spider=0,food_bad=0,spider_bad=0,foodCalls=0,spiderCalls=0}
local function examine(node)
    obs.nodes=obs.nodes+1
    if node.lastresult~=node.status then obs.node_bad=obs.node_bad+1 end
    local children=node.children
    if children then
        for _,child in G.pairs(children) do examine(child) end
    end
end
local function comparequeue(updaters,queue,n)
    obs.queues=obs.queues+1
    local v=0
    for b in G.pairs(updaters) do
        if b.inst.entity:IsValid() and not b.inst:IsAsleep() then
            v=v+1
            if not G.rawequal(queue[v],b) then obs.slot_bad=obs.slot_bad+1 end
        end
    end
    obs.items=obs.items+v
    if v~=n then obs.count_bad=obs.count_bad+1 end
end
local function observe(list,k,skipped,food,inst,fn)
    local key=food and "food" or "spider"
    obs[key.."Calls"]=obs[key.."Calls"]+1
    for j=k+1,k+skipped do
        local v=list[j]
        if v==nil or (v~=inst and v.entity:IsVisible() and fn(v,inst)) then
            obs[key.."_bad"]=obs[key.."_bad"]+1
        end
    end
    obs[key]=obs[key]+skipped
    return skipped
end
"""

def shadow_text(original):
    entry='local function snapshot(mode)' if 'local function snapshot(mode)' in original else 'local function snapshot()'
    result=modify(original,(entry,H+entry),
      ('    out.ai=ai_find','    out.ai={}\n    for k,v in G.pairs(obs) do out.ai[k]=v end'),
      ('                root:SaveStatus()\n            end\n            self.root:Step()',"""                root:SaveStatus()
            else
                obs.traversals=obs.traversals+1
                examine(root)
            end
            self.root:Step()"""),
      ('            local use_hints=count>=0','            local use_hints=count>=0\n            if use_hints then comparequeue(self.updaters,self._safe_updaters,count) end'),
      ('k=k+prefix(list,inst,fn,food)','k=k+observe(list,k,prefix(list,inst,fn,food),food,inst,fn)'))
    return result

def audit():
    source=(ROOT/'localmod/FrameLab/framelab_runtime.lua').read_text(encoding='utf-8-sig')
    if source.count('v=1.12.0 mod=1')!=2 or 'candidate=' in source:
        raise ValueError('Different FrameLab version')
    result=shadow_text(source)
    if result.count(H)!=1 or result.count('comparequeue(self.updaters,self._safe_updaters,count)')!=1:
        raise ValueError('Diagnostic instrumentation missing')
    print('PASS FrameLab 1.12.0 in-memory diagnostic entry',hashlib.sha256(result.encode()).hexdigest())

def archived_audit(root):
    base=root/'tests/live'
    report=json.loads((root/'results/verification.json').read_text(encoding='utf-8-sig'))
    for name in ('slice144.lua','species144.lua','diagnostics144.py'):
        actual=hashlib.sha256((base/name).read_bytes()).hexdigest()
        if actual!=report['sources']['tests/live/'+name]:
            raise ValueError(name)
    file=root/'localmod/FrameLab/framelab_runtime.lua'
    if hashlib.sha256(file.read_bytes()).hexdigest()!=report['release']['lua_sha256']:
        raise ValueError('Different runtime entry')
    result=shadow_text(file.read_text(encoding='utf-8-sig'))
    digest=hashlib.sha256(result.encode()).hexdigest()
    if digest!=report['verification']['diagnostic_lua_sha256']:
        raise ValueError('Different shadow entry')
    # The 1.4.5 settings, CPU controller and status lines were not part of
    # the historical 1.4.4 benchmarks. Reconstruct that baseline in memory
    # and verify it against its separate, archived report before checking RC2.
    stable = file.read_bytes()
    first = stable.index(b'-- BEGIN CPU SPLIT.')
    last = stable.index(b'-- END CPU SPLIT\n',first)+len(b'-- END CPU SPLIT\n')
    stable = stable[:first]+stable[last:]
    stable = stable.replace(b',cpu_split=cpu_state}',b'}')
    stable = stable.replace(b'    print("[FrameLab] cpu_split="..cpu_state)\n',b'')
    stable = stable.replace(b'v=1.4.5 mod=1"',b'v=1.4.4 mod=1"')
    base144 = json.loads((root/'results/verification-1.4.4.json').read_text(encoding='utf-8-sig'))
    if hashlib.sha256(stable).hexdigest()!=base144['release']['lua_sha256']:
        raise ValueError('Unexpected change outside CPU controller')
    rc2 = json.loads((root/'results/verification-1.4.4-RC2.json').read_text(encoding='utf-8-sig'))
    marker = b'v=1.4.4 mod=1"'
    if stable.count(marker) != 2 or b'candidate=' in stable:
        raise ValueError('Unexpected version markers')
    historic = stable.replace(marker, b'v=1.4.4 mod=1 candidate=RC2"')
    if hashlib.sha256(historic).hexdigest() != rc2['release']['lua_sha256']:
        raise ValueError('Logic differs from RC2')
    measured = shadow_text(historic.decode('utf-8-sig')).encode()
    if hashlib.sha256(measured).hexdigest() != rc2['verification']['diagnostic_lua_sha256']:
        raise ValueError('Historical diagnostic mismatch')
    print('PASS historical entry and diagnostic')
    print('PASS in-memory diagnostic entry',digest)

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--archive-root',type=Path,help='Optional separate 1.4.5 project with historical results')
    args=parser.parse_args()
    audit()
    if args.archive_root:
        archived_audit(args.archive_root)
