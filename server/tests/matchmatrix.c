/* Isolated source test. No process attachment and no DST binary required for this matrix. */
#define FL_UNIT 1
#include "../src/framelab.c"
static int has(const uint32_t *tags, int n, uint32_t tag) {
    for(int i=0;i<n;i++) if(tags[i]==tag)return 1;
    return 0;
}
static int expect(const uint32_t *data,int n,const uint32_t *need,int nr,const uint32_t *ban,int nb,const uint32_t *either,int no) {
    for(int k=0;k<nr;k++)if(!has(data,n,need[k]))return 0;
    for(int k=0;k<nb;k++)if(has(data,n,ban[k]))return 0;
    for(int k=0;k<no;k++)if(has(data,n,either[k]))return 1;
    return no==0;
}
/* Independent comparison of the short-filter path around each SSE2
 * boundary. Put every search value at both endpoints as well as outside
 * the list. Include duplicate keys and combinations with conflicting tags. */
static unsigned lengths144(unsigned *errors) {
    unsigned total=0;
    for (int enabled=0;enabled<2;enabled++) {
        fl_tag_index=enabled;
        for(int n=0;n<=65;n++) {
            uint32_t a[66],req[2],deny[2],any[2];
            for(int i=0;i<n;i++)a[i]=0x80000000u+7u*i;
            for(int pos=0;pos<=n;pos++) {
                uint32_t x=0x80000000u+7u*pos;
                for(int mix=0;mix<4;mix++) {
                    req[0]=x;req[1]=mix&1?x:0x80000000u;
                    deny[0]=mix&2?x:UINT32_MAX;deny[1]=0x80000007u;
                    any[0]=mix&1?UINT32_MAX:0x80000000u;any[1]=x;
                    for(int r=0;r<=2;r++)for(int d=0;d<=2;d++)for(int o=0;o<=2;o++){
                        int want=expect(a,n,req,r,deny,d,any,o);
                        int got=sj_srv_find_ent_match_tags_sse2(a,n,req,r,deny,d,any,o);
                        if(want!=got)++*errors;
                        ++total;
                    }
                }
            }
        }
    }
    return total;
}
int main(void) {
    /* FL_UNIT omits the Lua binding. The tag matrix does not exercise it. */
    (void)fl_tree_save;
    (void)fl_ai_prefix;
    (void)fl_ai_roster;
    (void)fl_prefetch_brains;
    uint32_t all[]={101,207,314,488,559,624};
    uint32_t data[6],need[6],ban[2],either[2];
    unsigned ntest=0,dup=0,bad=0,unique_bad=0,false_positive=0;
    for(int enabled=0;enabled<2;enabled++) {
        fl_tag_index=enabled;
        for(unsigned mask=0;mask<64;mask++){
            int n=0;
            for(unsigned k=0;k<6;k++)if((mask>>k)&1u)data[n++]=all[k];
            for(int nr=0;nr<=5;nr++) {
                int combinations=1;
                for(int i=0;i<nr;i++)combinations*=4;
                for(int ib=0;ib<combinations;ib++) {
                    int again=0;
                    for(int j=0;j<nr;j++){
                        need[j]=all[(ib>>(2*j))&3];
                        again|=has(need,j,need[j]);
                    }
                    for(int nb=0;nb<=2;nb++)for(int no=0;no<=2;no++){
                        ban[0]=all[4]; ban[1]=all[5]; either[0]=all[3];either[1]=all[5];
                        int a=expect(data,n,need,nr,ban,nb,either,no);
                        int b=sj_srv_find_ent_match_tags_sse2(data,n,need,nr,ban,nb,either,no);
                        ntest++;dup+=again!=0;
                        if(a!=b) {
                            bad++;unique_bad+=!again;false_positive+=b!=0;
                            if(bad==1)printf("first: n=%d nr=%d have=%u need0=%u need1=%u expected=%d got=%d\n",n,nr,n?data[0]:0,nr?need[0]:0,nr>1?need[1]:0,a,b);
                        }
                    }
                }
            }
        }
    }
    printf("total=%u duplicates=%u unique=%u bad=%u bad_unique=%u false_positive=%u\n",ntest,dup,ntest-dup,bad,unique_bad,false_positive);
    unsigned errors=0,extra=lengths144(&errors);
    printf("Short filter 144: total=%u bad=%u\n",extra,errors);
    return (bad || ntest!=1572480u || ntest-dup!=74880u || errors || extra!=477576u) ? 1 : 0;
}
