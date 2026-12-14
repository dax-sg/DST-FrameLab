/* QA-only Win64 / OpenGL ES. Compare two animation paths for the same node.
 * Draw only to a private RGBA8 target. No screenshot or pixel data is exported. */
typedef unsigned Qu;
typedef int Qi;
typedef unsigned char Qb;
typedef struct PixelFns {
 void (*geti)(Qu,Qi*);
 void (*getb)(Qu,Qb*);
 void (*getf)(Qu,float*);
 void (*makef)(Qi,Qu*);
 void (*dropr)(Qi,const Qu*);
 void (*dropf)(Qi,const Qu*);
 void (*maker)(Qi,Qu*);
 void (*bindf)(Qu,Qu);
 void (*bindr)(Qu,Qu);
 void (*storage)(Qu,Qu,Qi,Qi);
 void (*attach)(Qu,Qu,Qu,Qu);
 Qu (*check)(Qu);
 void (*clear)(Qu);
 void (*color)(float,float,float,float);
 void (*mask)(Qb,Qb,Qb,Qb);
 void (*read)(Qi,Qi,Qi,Qi,Qu,Qu,void*);
 Qu (*error)(void);
} PixelFns;
typedef struct PixelState {
 Qi origfb,origrb,vp[4];
 Qu rb,fb;
 float clear[4];
 Qb mask[4];
} PixelState;
static PixelFns gpu;
static uint64_t hist[34][28];
static uint64_t *sample;
static const unsigned vertex_count[11]={726,714,54,54,480,222,1020,1320,1140,3762,4014};
static unsigned sampling;
#define PS_GET(k) __atomic_load_n(&sample[(k)],__ATOMIC_RELAXED)
#define PS_ADD(k,n) __atomic_store_n(&sample[(k)],PS_GET(k)+(n),__ATOMIC_RELAXED)
static int load_pixel(void) {
 static int ready;
 if(ready) return ready>0;
 ready=-1;
 HMODULE dll;
 if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|
        GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,(LPCWSTR)(void*)*g_iat_glUniformMatrix4fv,&dll)) return 0;
#define GLPROC(x,n) gpu.x=(__typeof__(gpu.x))(void*)GetProcAddress(dll,"gl"#n);if(!gpu.x)return 0
 GLPROC(geti,GetIntegerv); GLPROC(getb,GetBooleanv); GLPROC(getf,GetFloatv);
 GLPROC(makef,GenFramebuffers); GLPROC(maker,GenRenderbuffers);
 GLPROC(dropf,DeleteFramebuffers); GLPROC(dropr,DeleteRenderbuffers);
 GLPROC(bindf,BindFramebuffer); GLPROC(bindr,BindRenderbuffer);
 GLPROC(storage,RenderbufferStorage);GLPROC(attach,FramebufferRenderbuffer);
 GLPROC(check,CheckFramebufferStatus);GLPROC(clear,Clear);
 GLPROC(color,ClearColor);GLPROC(mask,ColorMask);GLPROC(read,ReadPixels);
 GLPROC(error,GetError);
#undef GLPROC
 ready=1;return 1;
}
static void restore_target(const PixelState *s) {
 gpu.bindf(0x8d40,s->origfb);
 gpu.bindr(0x8d41,s->origrb);
 gpu.color(s->clear[0],s->clear[1],s->clear[2],s->clear[3]);
 if(s->fb)gpu.dropf(1,&s->fb);
 if(s->rb)gpu.dropr(1,&s->rb);
}
static int init_target(PixelState *s) {
 if(!load_pixel()){ PS_ADD(1,1);return 0;}
 if(gpu.error())PS_ADD(2,1);
 gpu.geti(0xba2,s->vp);
 if(s->vp[0]||s->vp[1]||s->vp[2]<=0||s->vp[3]<=0||
     s->vp[2]>2048||s->vp[3]>2048||(s->vp[2]&1)){PS_ADD(3,1);return 0;}
 Qb scissor=0;
 gpu.getb(0xc11,&scissor);
 if(scissor){PS_ADD(4,1);return 0;}
 gpu.geti(0x8ca6,&s->origfb);
 gpu.geti(0x8ca7,&s->origrb);
 gpu.getf(0xc22,s->clear);
 gpu.makef(1,&s->fb);gpu.maker(1,&s->rb);
 if(!s->fb||!s->rb){restore_target(s);PS_ADD(5,1);return 0;}
 gpu.bindf(0x8d40,s->fb);
 gpu.bindr(0x8d41,s->rb);
 gpu.storage(0x8d41,0x8058,s->vp[2],s->vp[3]);
 gpu.attach(0x8d40,0x8ce0,0x8d41,s->rb);
 gpu.bindr(0x8d41,s->origrb);
 if(gpu.check(0x8d40)!=0x8cd5||gpu.error()){
   restore_target(s);PS_ADD(6,1);return 0;
 }
 return 1;
}
static void reset_private_fb(PixelState *s) {
 gpu.getb(0xc23,s->mask);
 gpu.mask(1,1,1,1);gpu.color(0,0,0,0);gpu.clear(0x4000);
 gpu.mask(s->mask[0],s->mask[1],s->mask[2],s->mask[3]);
}
static void pixel_diff(const Qu *a,const Qu *b,const Qu *c,size_t n) {
 uint64_t changed=0,large=0,out=0,visible0=0,visible1=0,absum=0,unstable=0,max=0;
 size_t where=n;
 for(size_t j=0;j<n;j++){
   if(a[j]!=c[j])++unstable;
   if(a[j])++visible0;
   if(b[j])++visible1;
   if(a[j]==b[j])continue;
   if(where==n)where=j;
   ++changed;
   unsigned mx=0;
   for(unsigned k=0;k<32;k+=8){
     int d=(int)((a[j]>>k)&255)-(int)((b[j]>>k)&255);
     unsigned ad=d>0?(unsigned)d:(unsigned)-d;
     if(ad>mx)mx=ad;
     absum+=ad;
   }
   if(mx>2)++large;
   if(mx>32)++out;
   if(mx>max)max=mx;
 }
 PS_ADD(7,1);PS_ADD(8,!visible0);PS_ADD(9,!visible1);
 PS_ADD(10,visible0);PS_ADD(11,visible1);PS_ADD(12,changed);
 PS_ADD(13,large);PS_ADD(14,out);PS_ADD(15,absum);PS_ADD(16,unstable);
 PS_ADD(17,n);PS_ADD(18,!!changed);PS_ADD(19,!!unstable);
 if(max>PS_GET(20))__atomic_store_n(sample+20,max,__ATOMIC_RELAXED);
 if(where!=n && changed>visible0/10)PS_ADD(21,1);
}
#define DRAW_QA(q) g_orig_draw_anim_frame(a1,frame,a3,a4,a5,a6,a7,a8,a9,a10,a11,a12, \
                a13,a14,a15,a16,a17,a18,a19,a20,a21,a22,a23,q,a25,a26)
static void compare_one(void *a1,const uint8_t *frame,uintptr_t a3,uintptr_t a4,
  uintptr_t a5,uintptr_t a6,uintptr_t a7,uintptr_t a8,uintptr_t a9,uintptr_t a10,
  uintptr_t a11,uintptr_t a12,uintptr_t a13,uintptr_t a14,uintptr_t a15,uintptr_t a16,
  uintptr_t a17,uintptr_t a18,uintptr_t a19,uintptr_t a20,uintptr_t a21,uintptr_t a22,
  uintptr_t a23,uintptr_t a24,uintptr_t a25,uintptr_t a26) {
 static unsigned busy;
 if(!a1||!a24||!frame||busy||*(uint32_t *)((uint8_t*)a1+0x2c)!=*(uint32_t *)(g_opt_exe_base+0x5b3430))return;
 unsigned scene=__atomic_load_n(&sampling,__ATOMIC_ACQUIRE);
 if(!scene || scene>33 || !a8)return;
 sample=hist[scene];
 const uint8_t *build=(const uint8_t *)a8;
 unsigned count=*(const uint32_t *)(build+0x98);
 if(count!=vertex_count[(scene-1)%11]){PS_ADD(25,1);__atomic_store_n(sample+26,count,__ATOMIC_RELAXED);return;}
#ifndef FL_QA_SECOND
 static int64_t last;
#endif
 if(PS_GET(0)>=10)return;
#ifdef FL_QA_BLEND
 if(!load_pixel()){PS_ADD(1,1);return;}
 Qb blend=0;
 gpu.getb(0x0be2,&blend);
 if(!blend)return;
#endif
 int64_t now=fl_now();
#ifdef FL_QA_SECOND
 /* The first draw may discard pixels below a visibility threshold. Match the
  * next draw of the same build and frame before another occluded Present. */
 static int64_t first_at;
 static const void *first_build,*first_pose;
 static unsigned first_scene;
 if(first_scene!=scene || first_build!=build || first_pose!=frame ||
        !first_at || now-first_at>=g_qpc_freq/50) {
   first_at=now;first_build=build;first_pose=frame;first_scene=scene;
   return;
 }
 first_at=0;
#else
 if(now-last<g_qpc_freq/24)return;
 last=now;
#endif
 ++busy;
 PS_ADD(0,1);
 PixelState s={0};
 if(init_target(&s)){
   size_t n=(size_t)s.vp[2]*s.vp[3];
   Qu *pixels=malloc(n*3*sizeof(*pixels));
   if(pixels){
     int ok=1;
     PS_ADD(27,*(const uint32_t *)(frame+0x20));
     for(int k=0;k<3;k++){
       reset_private_fb(&s);
       DRAW_QA(k==1?a24:0);
       int f=0;
       gpu.geti(0x8ca6,&f);
       if(f!=(int)s.fb){PS_ADD(22,1);ok=0;break;}
       gpu.read(0,0,s.vp[2],s.vp[3],0x1908,0x1401,pixels+k*n);
       if(gpu.error()){PS_ADD(23,1);ok=0;break;}
     }
     restore_target(&s);
     if(ok)pixel_diff(pixels,pixels+n,pixels+2*n,n);
     free(pixels);
   }else{restore_target(&s);PS_ADD(24,1);}
 }
 --busy;
}
#undef DRAW_QA
