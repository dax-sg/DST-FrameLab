#define MX_ARGS void *a1, const uint8_t *frame, uintptr_t a3, uintptr_t a4, \
  uintptr_t a5,  uintptr_t a6,  uintptr_t a7,  uintptr_t a8, \
  uintptr_t a9, uintptr_t a10, uintptr_t a11, uintptr_t a12, \
  uintptr_t a13, uintptr_t a14, uintptr_t a15, uintptr_t a16, \
  uintptr_t a17, uintptr_t a18, uintptr_t a19, uintptr_t a20, \
  uintptr_t a21, uintptr_t a22, uintptr_t a23, uintptr_t a24, \
  uintptr_t a25, uintptr_t a26
#define MX_PASS(f) a1,(f),a3,a4,a5,a6,a7,a8,a9,a10,a11,a12,a13,a14,a15,a16,a17,a18,a19,a20,a21,a22,a23,a24,a25,a26
static int mx_select(const MxBatch *b,unsigned n,unsigned mode) {
    if(!mode||b->m<12)return 0;
    switch(n){
        case 14:return (b->nv==390u&&b->suml==3320778830u&&b->sums==3320778830u);
        case 15:return (b->nv==258u&&b->suml==222273127u&&b->sums==3394331293u);
        case 16:return (b->nv==1356u&&b->suml==4105151152u&&b->sums==4105151152u) || (b->nv==384u&&b->suml==2414904031u&&b->sums==791404068u);
        case 17:return (b->nv==2130u&&b->suml==3577865775u&&b->sums==2785775196u) || (b->nv==1266u&&b->suml==1164071157u&&b->sums==2468499843u);
        case 18:return (b->nv==1644u&&b->suml==1549559051u&&b->sums==1120851477u);
        case 19:return (b->nv==1512u&&b->suml==2180410146u&&b->sums==3870213621u) || (b->nv==276u&&b->suml==3100931910u&&b->sums==179272831u);
        case 21:return (b->nv==1404u&&b->suml==358865429u&&b->sums==2643928208u) || (b->nv==1320u&&b->suml==358865429u&&b->sums==2643928208u) || (b->nv==1230u&&b->suml==358865429u&&b->sums==2643928208u) || (b->nv==1878u&&b->suml==454845974u&&b->sums==499945736u);
        case 24:return (b->nv==828u&&b->suml==2222892156u&&b->sums==3038800701u) || (b->nv==708u&&b->suml==2222892156u&&b->sums==3038800701u) || (b->nv==744u&&b->suml==2222892156u&&b->sums==3038800701u) || (b->nv==750u&&b->suml==2222892156u&&b->sums==3038800701u);
        case 26:return (b->nv==768u&&b->suml==1416220913u&&b->sums==578566808u) || (b->nv==828u&&b->suml==1416220913u&&b->sums==578566808u);
        case 27:return (b->nv==1266u&&b->suml==2012605636u&&b->sums==787504898u);
        case 28:return (b->nv==3066u&&b->suml==2211077249u&&b->sums==3443078177u);
        case 35:return (b->nv==942u&&b->suml==2272813398u&&b->sums==2306499118u);
        case 38:return (b->nv==438u&&b->suml==4182644806u&&b->sums==1759141514u);
        case 46:return (b->nv==1872u&&b->suml==4023696702u&&b->sums==486742734u);
        case 80:return (b->nv==1218u&&b->suml==1177939469u&&b->sums==2725865511u);
        default:return 0;
    }
}
static int mx_frame(unsigned mode,MX_ARGS){
    unsigned n=frame?MX_U(frame,32):0;
    if(mx_fullstop||fl_anim_nesting!=1||n<5||n>MX_MAX||!a1||a24||!a8||!a9||!a10||(a19&255)||(a20&255)||(uint32_t)a22>1)return 0;
    if(n!=80 && (n<12 || n>63 || !((UINT64_C(0x40481d2fc000)>>n)&1)))return 0;
    if(!mx_can_single)mx_can_single=mx_init_single()?1:-1;
    if(mx_can_single<0){mx_status(-1);mx_fullstop=1;MCNT(29);return 0;}
    if(!mx_session()){MCNT(29);return 0;}
#if FL_GAME_BUILD == 765779
    if(MX_U(a1,44)!=MX_U(g_opt_exe_base,0x5b3430u))return 0;
#else
    if(MX_U(a1,44)!=MX_U(g_opt_exe_base,0x5b9468u))return 0;
#endif
    MxBatch batch;
    if(mx_list(&batch,frame,n,a4,a5,a6,a7,a8)||batch.bits||!mx_select(&batch,n,mode))return 0;
    (void)a11;(void)a12;(void)a15;(void)a18;(void)a21;(void)a23;(void)a25;(void)a26;
    return mx_single(&batch,a1,a3,a8,a9,a10,a13,a14,a16,a17);
}
