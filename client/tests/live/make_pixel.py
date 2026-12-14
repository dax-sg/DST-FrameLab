"""Build private same-frame comparisons. Will never ship the diagnostic binary."""
import shutil,sys,subprocess,tempfile
from pathlib import Path
base=Path(__file__).resolve().parent
root=Path(sys.argv[2]).resolve() if len(sys.argv)>2 else base.parents[1]
out=base/('groupqa.zip' if len(sys.argv)<=3 else sys.argv[3])
t=Path(tempfile.mkdtemp(dir=base,prefix='px-qa-'))
for d in ('src','tools','licenses','localmod'):
    shutil.copytree(root/d,t/d,ignore=shutil.ignore_patterns('*.dll','*.pdb','*.exe','__pycache__'))
def edit(name,old,new):
    src=t/name
    data=src.read_text(encoding='utf8')
    if data.count(old)!=1: raise ValueError((old,data.count(old)))
    src.write_text(data.replace(old,new),encoding='utf8',newline='\n')
def c(old,new):edit('src/client.inc',old,new)
shutil.copyfile(base/'groupfinal.inc',t/'src/pixel.inc')
if len(sys.argv)>4:
    mode={'blend':'FL_QA_BLEND', 'second':'FL_QA_SECOND'}[sys.argv[4]]
    edit('src/pixel.inc','typedef unsigned Qu;', '#define '+mode+' 1\ntypedef unsigned Qu;')
c('static void sj_draw_anim_frame_hook(', '#include "pixel.inc"\nstatic void sj_draw_anim_frame_hook(')
c('  sj_set_fastanim_bone_count(next);',r'''  sj_set_fastanim_bone_count(next);
  if(__atomic_load_n(&sampling,__ATOMIC_ACQUIRE))compare_one(a1,frame,a3,a4,a5,a6,a7,a8,a9,a10,a11,a12,
        a13,a14,a15,a16,a17,a18,a19,a20,a21,a22,a23,a24,a25,a26);''')
edit('src/local_mod.inc','key<=1251','key<=2433')
edit('src/query.inc','    switch(key) {',r'''    if(key>=2400&&key<=2433){__atomic_store_n(&sampling,(unsigned)key-2400,__ATOMIC_RELEASE);return 1;}
    if(key>=1400 && key<2324)return __atomic_load_n(&hist[(key-1400)/28+1][(key-1400)%28],__ATOMIC_RELAXED);
    switch(key) {''')
edit('localmod/FrameLabClient/plugin_main.lua','local function snapshot()',r'''G.rawset(G,"QACompare",function(phase)
    if phase then q(2400+phase) return end
    for j=0,32 do
    local t={}
    for i=0,27 do t[#t+1]=q(1400+j*28+i) end
    print("[CL13]","group_check",j+1,G.table.concat(t,",")) end
end)
local function snapshot()''')
edit('localmod/FrameLabClient/modinfo.lua','FrameLab · 客户端优化','FrameLab QA private pixels (test only)')
subprocess.run([sys.executable,'tools/local_mod_pack.py','--runtime-only','--build','--zig',sys.argv[1]],cwd=t,check=True)
z=next((t/'release').glob('*.zip'))
shutil.copyfile(z,out)
print(t)
