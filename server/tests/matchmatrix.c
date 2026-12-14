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
int main(void) {
    /* FL_UNIT omits the Lua binding. The tag matrix does not exercise it. */
    (void)fl_tree_save;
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
    return (bad || ntest!=1572480u || ntest-dup!=74880u) ? 1 : 0;
}
