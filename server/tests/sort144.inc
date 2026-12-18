/* Stable ordering oracle. Break ties by encounter index in the reference,
 * then compare every distance bit and GUID (including +/- zero). */
static int rank144_ref(const void *x,const void *y){
    const SjSrvFindEntItem *a=x,*b=y;
    if(a->dist2<b->dist2)return -1;
    if(a->dist2>b->dist2)return 1;
    return (a->guid>b->guid)-(a->guid<b->guid);
}
static int order144_ref(const SjSrvFindEntItem *v,size_t n){
    if(n<2)return 0;
    uint32_t last=0;
    for(size_t i=0;i<n;i++){
        uint32_t bits;
        memcpy(&bits,&v[i].dist2,4);
        if(bits>=0x7f800000u || (i && bits<=last+8u))return 1;
        last=bits;
    }
    return 0;
}
static void test_sort144(void) {
    const int n0=g_tests_run,f0=g_tests_failed;
    static SjSrvFindEntItem a[65540],b[65540];
    uint32_t seed=0xcc663522u;
    const unsigned counts[]={0,1,2,3,4,5,7,8,9,13,23,24,25,31,32,33,63,64,65,111,
                            255,256,257,511,512,513,1023,1024,2047,2048,2049,4097,65535,65536,65537};
    for(unsigned q=0;q<sizeof(counts)/sizeof(*counts);q++){
        unsigned n=counts[q];
        for(unsigned j=0;j<18;j++){
            for(unsigned i=0;i<n;i++){
                uint32_t bits=xorshift32(&seed)%0x7f800000u;
                if(j==0)bits=0x3f800000u;
                if(j==1)bits=i%2?0u:0x80000000u;
                if(j>=2 && j<6)bits=(bits&(255u<<((j-2)*8)))&0x7effffffu;
                if(j==6)bits=103u*(n-i);
                if(j==7)bits=0x3f800000u+i*8u;
                if(j==8)bits=0x3f800000u+i*9u;
                if(j==9)bits=(bits&31u)<<8;
                if(j==10 || j==11) {
                    /* Exercise both sides of the exact 27-bit threshold. */
                    uint32_t base=0x3c123456u;
                    uint32_t span=j==10?0x07ffffffu:0x08000000u;
                    bits=base+(i==0?0u:i==1?span:bits%(span+1u));
                }
                if(j==12)bits=0x7f7fffffu-(bits&0x07ffffffu);
                if(j==13)bits=(i%5u)?0x40780000u+(bits%1024u):0u;
                if(j==14)bits=(i%3u)?0x3c80ffffu+(bits&0x07ffffffu):0x80000000u;
                if(j==15)bits=0x3c800000u+((bits&511u)<<18);
                memcpy(&a[i].dist2,&bits,4);
                a[i].guid=i^0x80000000u;
                b[i]=a[i];
            }
            a[n].guid=0xcedc400u;
            qsort(b,n,sizeof(*b),rank144_ref);
            sj_srv_find_ent_radix_sort(a,n);
            CHECK(a[n].guid==0xcedc400u && !memcmp(a,b,n*sizeof(*b)),"stable order with unchanged distance bits");
            CHECK(fl_needs_game_order(a,n)==order144_ref(b,n),"ranking after stable sort");
        }
    }
    for(unsigned n=1;n<=129;n++) {
        for(unsigned j=0;j<n;j++)a[j]=(SjSrvFindEntItem){(float)j,0};
        for(unsigned j=0;j<n;j++) {
            const float old=a[j].dist2;
            uint32_t last=0;
            if(j)memcpy(&last,&a[j-1].dist2,4);
            const uint32_t keys[]={last,last+1,last+7,last+8,last+9,0x7f7fffffu,
                                   0x7f800000u,0x7fc00000u,0x80000000u,0xff800000u,0xffffffffu};
            for(unsigned k=0;k<sizeof(keys)/sizeof(*keys);k++) {
                memcpy(&a[j].dist2,keys+k,4);
                CHECK(fl_needs_game_order(a,n)==order144_ref(a,n),"all vector lanes, tails, nonfinite and near ties");
            }
            a[j].dist2=old;
        }
    }
    uint32_t kh=0,jh=0x10203311u;
    sj_srv_gcstr_hcache_reset();
    char arg[256];
    for(unsigned size=0;size<sizeof(arg);size++) {
        for(unsigned j=0;j<size;j++)arg[j]=(char)(1+xorshift32(&seed)%255);
        CHECK(fl_checked_tag_bytes(jh,arg,size,&kh) && kh==sj_srv_string_hash_len(arg,size),
              "cold checked tag");
        CHECK(fl_checked_tag_bytes(jh,arg,size,&kh) && kh==sj_srv_string_hash_len(arg,size),
              "warm checked tag");
        if(!size)continue;
        unsigned ix=xorshift32(&seed)%size;
        arg[ix]=0;
        CHECK(!fl_checked_tag_bytes(jh,arg,size,&kh),"same key length collision with embedded NUL");
        (void)sj_srv_gcstr_klei_hash_raw(jh,arg,size,NULL);
        CHECK(!fl_checked_tag_bytes(jh,arg,size,&kh),"raw-mode hits cannot skip text validation");
        arg[ix]='Z';
        CHECK(fl_checked_tag_bytes(jh,arg,size,&kh) && kh==sj_srv_string_hash_len(arg,size),
              "fresh bytes replace a collision");
        (void)sj_srv_gcstr_klei_hash_raw(jh+1024,"raw",3,NULL);
    }
    sj_srv_gcstr_hcache_reset();
    printf("Order and hash 144: %d checks, %d failed\n",g_tests_run-n0,g_tests_failed-f0);
}
