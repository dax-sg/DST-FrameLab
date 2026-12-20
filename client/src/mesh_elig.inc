/* FrameLab Win64 client. Conservative subset of regular animation frames. */
#define MX_U(p,o) (*(const uint32_t*)((const unsigned char*)(p)+(o)))
#define MX_A(p,o) (*(const uintptr_t*)((const unsigned char*)(p)+(o)))
#define MX_MAX 96
typedef struct MxItem {
    const uint8_t *el;
    unsigned offset, length;
} MxItem;
typedef struct MxBatch {
    MxItem v[MX_MAX];
    unsigned m, nv, suml, sums, skip, bits, vert;
} MxBatch;
typedef const uint8_t *(*MxLookup)(const uint8_t*,const void*,uint32_t);
static unsigned mx_flags(uintptr_t a6,uint32_t id) {
    if (!MX_A(a6,16))return 0;
    uintptr_t head=MX_A(a6,8),t=MX_A(head,8),best=head;
    for(unsigned j=0;t!=head;j++){
        if(!t||j>32||*(const uint8_t*)(t+169))return 0x100;
        if(MX_U(t,24)<id)t=MX_A(t,16);
        else {best=t;t=MX_A(t,0);}
    }
    return best!=head&&MX_U(best,24)==id?*(const uint8_t*)(best+40):0;
}
static unsigned mx_list(MxBatch *b,const uint8_t *frame,unsigned n,uintptr_t a4,uintptr_t a5,uintptr_t a6,uintptr_t a7,uintptr_t a8){
    b->m=b->nv=b->suml=b->sums=b->skip=b->bits=b->vert=0;
    if(!frame||!n||n>MX_MAX||!a4||!a5||!a6||!a7||!a8||!MX_A(frame,24))return 1;
    if(MX_U(a4,0)!=UINT32_MAX||MX_U(a4,8)!=UINT32_MAX||MX_U(a4,12)!=UINT32_MAX||MX_U(a4,24)!=UINT32_MAX||MX_U(a4,28)!=UINT32_MAX)return 2;
    if(MX_A(a7,16))return 3;
    uintptr_t h=MX_A(a5,8),end=MX_A(a5,16);
    if(end-h>16*128||(end-h)%16||MX_A(a6,16)>128)return 4;
    const uint8_t *lst=(const uint8_t*)MX_A(frame,24);
    b->nv=MX_U(a8,152);
#if FL_GAME_BUILD == 765779
    MxLookup find=(MxLookup)(g_opt_exe_base+0x176b10u);
#elif FL_GAME_BUILD == 768513
    MxLookup find=(MxLookup)(g_opt_exe_base+0x17a3d0u);
#else
    MxLookup find=(MxLookup)(g_opt_exe_base+0x17a3e0u);
#endif
    for(unsigned j=n;j>0;j--){
        const uint8_t *e=lst+48*(j-1);
        uint32_t k=MX_U(e,0),id=MX_U(e,16);
        b->suml+=k;b->sums+=id;
        int hide=0;
        for(uintptr_t at=h;at<end;at+=16)if(MX_U(at,0)==k){hide=1;break;}
        if(hide){b->skip++;continue;}
        unsigned flags=mx_flags(a6,id);
        if(flags&1u){b->skip++;continue;}
        if(flags&0x100)return 5;
        if(id==0x64c0fbafu)b->bits|=32;
        b->bits|=flags&30;
        if(flags&16)continue;
        const uint8_t *f=find((const uint8_t*)a8,e+16,MX_U(e,32));
        if(!f)continue;
        if(MX_U(a8,132)!=UINT32_MAX&&MX_U(f,20)){b->bits|=64;}
        if(MX_U(a8,128)==UINT32_MAX||!MX_U(f,12))continue;
        unsigned off=MX_U(f,8),size=MX_U(f,12);
        if(off>b->nv||size>b->nv-off||size%3||size>65535)b->bits|=128;
        b->v[b->m++]=(MxItem){e,off,size};
        b->vert+=size;
    }
    return 0;
}