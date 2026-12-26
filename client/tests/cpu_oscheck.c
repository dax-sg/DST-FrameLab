/* Lab only. Disposable test executable modifies no other process. */
#define _WIN32_WINNT 0x0a00
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stddef.h>
#include "../../core/native/cpu_split.inc"
static unsigned tests=0;
#define CHECK(q) do { ++tests; if (!(q)) { fprintf(stderr,"line %d failed (%lu)\n",__LINE__,GetLastError()); return 4; } } while (0)
static uint64_t state=UINT64_C(0x5bd008ee038d725a);
static unsigned int rand32(void) {
    state=state*6364136223846793005ULL+1442695040888963407ULL;
    return (unsigned int)(state>>32);
}
static unsigned count(uint64_t x) { unsigned n=0; while(x){n+=x&1u; x>>=1;}return n; }
static int prop(void) {
    unsigned success=0;
    for (unsigned pass=0;pass<50000;++pass) {
        unsigned ids[64];
        for (unsigned j=0;j<64;j++) ids[j]=j;
        for (unsigned j=63;j;--j) {
            unsigned r=rand32()%(j+1),t=ids[j];
            ids[j]=ids[r];ids[r]=t;
        }
        unsigned n=1+rand32()%64;
        unsigned width=n+(rand32()%(65-n));
        unsigned classes=rand32()%4+1;
        FlCpuCore cores[64]={0},reverse[64];
        uint64_t all=0;
        unsigned top=0;
        for (unsigned j=0;j<width;j++) {
            unsigned idx=j<n?j:rand32()%n;
            uint64_t b=1ULL<<ids[j];
            cores[idx].threads|=b;
            all|=b;
            if(j<n) {
                cores[j].performance=rand32()%classes;
                if(cores[j].performance>top) top=cores[j].performance;
            }
        }
        unsigned smt=0,regular=0;
        for (unsigned j=0;j<n;j++) {
            reverse[n-j-1]=cores[j];
            if (cores[j].performance==top) {
                regular++;
                if(count(cores[j].threads)>1)smt++;
            }
        }
        unsigned k=smt?smt:regular;
        FlCpuPlan a={0},b={0};
        bool ok=fl_cpu_plan(cores,n,all,&a);
        CHECK(ok==fl_cpu_plan(reverse,n,all,&b));
        CHECK(ok==(k>=4));
        CHECK(!fl_cpu_plan(cores,n,all^1,&b));
        if (!ok)continue;
        ++success;
        CHECK(fl_cpu_plan(reverse,n,all,&b));
        CHECK(a.client==b.client && a.server==b.server && a.all==all);
        CHECK(!(a.server&a.client) && a.server && a.client && !((a.server|a.client)&~all));
        CHECK(count(a.server)==(k>=8?4:k/2));
        for (unsigned j=0;j<n;j++) {
            uint64_t mask=cores[j].threads;
            if (mask&a.server) {
               CHECK(cores[j].performance==top);
               CHECK(!smt || count(mask)>1);
               CHECK(count(mask&a.server)==1 && !(mask&a.client));
            } else CHECK((mask&a.client)==mask);
        }
    }
    printf("randomized=50000 accepted=%u skipped=%u invariants=%u\n",success,50000-success,tests);
    return 0;
}
int main(void) {
    if (prop())return 1;
    HANDLE self=GetCurrentProcess();
    DWORD_PTR before=0,after=0,sys=0;
    ULONG n=0;
    CHECK(GetProcessAffinityMask(self,&before,&sys) && before==sys);
    CHECK(GetProcessDefaultCpuSets(self,NULL,0,&n) && n==0);
    GetSystemCpuSetInformation(NULL,0,&n,self,0);
    CHECK(n>0&&n<1048576);
    PSYSTEM_CPU_SET_INFORMATION info=calloc(1,n);
    CHECK(info && GetSystemCpuSetInformation(info,n,&n,self,0));
    CHECK(info->Type==CpuSetInformation);
    ULONG id=info->CpuSet.Id;
    free(info);
    uint64_t key=fl_cpu_tag("test.local.100",14,"isolated-sets",13);
    CHECK(SetProcessDefaultCpuSets(self,&id,1));
    CHECK(fl_cpu_tick(true,key)==FL_CPU_RESTRICTED && !fl_cpu.beacon);
    CHECK(GetProcessAffinityMask(self,&after,&sys)&&after==before);
    ULONG active=0;
    CHECK(GetProcessDefaultCpuSets(self,&active,1,&n)&&n==1&&active==id);
    fl_cpu_close();
    CHECK(GetProcessDefaultCpuSets(self,&active,1,&n)&&n==1&&active==id);
    CHECK(SetProcessDefaultCpuSets(self,NULL,0));
    CHECK(GetProcessDefaultCpuSets(self,NULL,0,&n)&&n==0);
    CHECK(fl_cpu_tick(true,key)==FL_CPU_WAIT);
    fl_cpu_close();
    printf("existing_default_cpu_set_preserved=true normal_after_release=true\n");
    return 0;
}
