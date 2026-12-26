/* QA only. Compile this file against server/tests and server/src from either
 * P6.1 or P7. Exercise the real order decision after tag and radius checks.
 * The host is deliberately not emulated. No engine cost is timed here. */
#define LAB144 1
#include <bench144.c>
#include <stdio.h>
static int replay(float x,float z,int unique) {
    SjSrvFindEntItem filtered[576],work[576];
    uint32_t must[]={sj_srv_string_hash_len("fl8load",7)};
    uint32_t deny[]={sj_srv_string_hash_len("fl8omit",7),0x321a0c13u};
    uint32_t shape=fl_query_shape(x,0,z,8,must,1,deny,2,NULL,0);
    size_t count=0;
    unsigned hints=0,delegate=0,clear=0;
    for(int i=1;i<=768;++i) {
        if(i%4==0)continue;
        float dx=(float)((double)x+(i%32-16)*.2)-x;
        float dz=(float)((double)z+((i-1)/32-12)*.2)-z;
        float r=unique ? (float)((i*37)%769)*(1.f/16.f) : dx*dx+dz*dz;
        if(r>64 || count>=576)return 1;
        filtered[count++]=(SjSrvFindEntItem){r,(uint32_t)i};
    }
    if(count!=576)return 2;
    fl_forget_orders();
    for(int k=0;k<5760;++k) {
        size_t cap=20;
        if(fl_prefer_engine(shape,&cap)) {
            ++hints;
            continue;
        }
        memcpy(work,filtered,sizeof(work));
        sj_srv_find_ent_radix_sort(work,count);
        for(size_t i=1;i<count;++i)
            if(work[i].dist2<work[i-1].dist2 ||
               (work[i].dist2==work[i-1].dist2 && work[i].guid<work[i-1].guid))return 3;
        if(fl_needs_game_order(work,count)) {
            ++delegate;
            fl_note_ambiguity(shape,count);
        } else {
            ++clear;
            fl_note_clear_order(shape);
        }
    }
    printf("unique=%d x=%.4f z=%.4f hints=%u delegated=%u clear=%u total=%u\n",
           unique,x,z,hints,delegate,clear,hints+delegate+clear);
    return unique ? clear!=5760 : hints+delegate!=5760;
}
int main(void) {
    return replay(0,0,0) || replay(-15.3125f,17.25f,0) || replay(28.1f,-44.9f,0) ||
           replay(124.27f,490.792f,0) || replay(0,0,1);
}
