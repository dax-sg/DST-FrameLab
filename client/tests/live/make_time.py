"""Time the original DrawAnimFrame calls on a private copy. Will never ship the diagnostic binary."""
import shutil,sys,subprocess,tempfile
from pathlib import Path
base=Path(__file__).resolve().parent
root=Path(sys.argv[2]).resolve() if len(sys.argv)>2 else base.parents[1]
out=base/('animclock.zip' if len(sys.argv)<=3 else sys.argv[3])
t=Path(tempfile.mkdtemp(dir=base,prefix='tm-qa-'))
for d in ('src','tools','licenses','localmod'):
    shutil.copytree(root/d,t/d,ignore=shutil.ignore_patterns('*.dll','*.pdb','*.exe','__pycache__'))
def edit(name,old,new):
    src=t/name
    data=src.read_text(encoding='utf8')
    if data.count(old)!=1: raise ValueError((old,data.count(old)))
    src.write_text(data.replace(old,new),encoding='utf8',newline='\n')
def c(old,new):edit('src/client.inc',old,new)
edit('src/framelab.c','#include "client.inc"','static uint64_t fl_test_qpc;\n#include "client.inc"')
c('  sj_set_fastanim_bone_count(next);',r'''  sj_set_fastanim_bone_count(next);
  uint64_t stamp=fl_now();''')
c('  sj_set_fastanim_bone_count(prev);',r'''  if(fl_anim_nesting==1)fl_graphics_add(&fl_test_qpc,fl_now()-stamp);
  sj_set_fastanim_bone_count(prev);''')
edit('src/query.inc','    switch(key) {',r'''    if(key==81)return __atomic_load_n(&fl_test_qpc,__ATOMIC_RELAXED);
    switch(key) {''')
edit('localmod/FrameLabClient/plugin_main.lua','    return out\nend','    out[81]=q(81)\n    return out\nend')
edit('localmod/FrameLabClient/modinfo.lua','FrameLab · 客户端优化','FrameLab QA private timing (test only)')
subprocess.run([sys.executable,'tools/local_mod_pack.py','--runtime-only','--build','--zig',sys.argv[1]],cwd=t,check=True)
z=next((t/'release').glob('*.zip'))
shutil.copyfile(z,out)
print(t)
