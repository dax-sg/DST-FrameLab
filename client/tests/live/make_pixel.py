"""Build private same-frame comparisons. Will never ship the diagnostic binary."""
import shutil,sys
from private_build import private_client, package
from pathlib import Path
base=Path(__file__).resolve().parent
root=Path(sys.argv[2]).resolve() if len(sys.argv)>2 else base.parents[1]
out=base/('groupqa.zip' if len(sys.argv)<=3 else sys.argv[3])
t=private_client(root,'px-qa-')
def edit(name,old,new):
    src=t/name
    data=src.read_text(encoding='utf8')
    if data.count(old)!=1: raise ValueError((old,data.count(old)))
    src.write_text(data.replace(old,new),encoding='utf8',newline='\n')
def c(old,new):edit('../core/render/uniforms.inc',old,new)
shutil.copyfile(base/'groupfinal.inc',t/'src/pixel.inc')
if len(sys.argv)>4:
    mode={'blend':'FL_QA_BLEND', 'second':'FL_QA_SECOND'}[sys.argv[4]]
    edit('src/pixel.inc','typedef unsigned Qu;', '#define '+mode+' 1\ntypedef unsigned Qu;')
c('static void sj_draw_anim_frame_hook(', '#if FL_ROLE_CLIENT\n#include "../../client/src/pixel.inc"\n#endif\nstatic void sj_draw_anim_frame_hook(')
c('  sj_set_fastanim_bone_count(next);',r'''  sj_set_fastanim_bone_count(next);
#if FL_ROLE_CLIENT
  if(__atomic_load_n(&sampling,__ATOMIC_ACQUIRE))compare_one(a1,frame,a3,a4,a5,a6,a7,a8,a9,a10,a11,a12,
        a13,a14,a15,a16,a17,a18,a19,a20,a21,a22,a23,a24,a25,a26);
#endif''')
edit('../core/native/local_mod.inc','key<=FLM_QUERY_MAX','key<=3433')
edit('../core/native/query.inc','    if(key>=FLM_BASE) {',r'''#if FL_ROLE_CLIENT
    if(key>=3400&&key<=3433){__atomic_store_n(&sampling,(unsigned)key-3400,__ATOMIC_RELEASE);return 1;}
    if(key>=2400 && key<3324)return __atomic_load_n(&hist[(key-2400)/28+1][(key-2400)%28],__ATOMIC_RELAXED);
#endif
    if(key>=FLM_BASE) {''')
edit('../core/lua/client/report.inc','local function snapshot(mode)',r'''G.rawset(G,"QACompare",function(phase)
    if phase then q(3400+phase) return end
    for j=0,32 do
    local t={}
    for i=0,27 do t[#t+1]=q(2400+j*28+i) end
    print("[CL13]","group_check",j+1,G.table.concat(t,",")) end
end)
local function snapshot(mode)''')
edit('localmod/FrameLabClient/modinfo.lua','FrameLab · 客户端优化','FrameLab QA private pixels (test only)')
package(t,sys.argv[1],out)
print(t)
