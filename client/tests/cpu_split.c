/* Compile as a standalone Win64 console test. All affinity changes, including
   the simulated external changes, apply ONLY to this disposable process. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stddef.h>
#include "../../core/native/cpu_split.inc"

static int checks, plans;
#define CHECK(e) do { ++checks; if (!(e)) { fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#e); exit(1); } } while (0)

static unsigned bits(uint64_t v) {
    unsigned n=0;
    while (v) { v&=v-1; ++n; }
    return n;
}
static void plan_tests(void) {
    FlCpuCore cores[65]={0};
    FlCpuPlan p={0},q={0};
    CHECK(!fl_cpu_plan(NULL,4,1,&p));
    CHECK(!fl_cpu_plan(cores,65,1,&p));
    CHECK(!fl_cpu_plan(cores,4,1,&p));
    for (unsigned strands=1;strands<=2;++strands) {
        for (unsigned n=1;n<=64/strands;++n) {
            uint64_t all=0;
            for (unsigned i=0;i<n;++i) {
                uint64_t mask=(strands==2 ? 3ULL:1ULL)<<(strands*i);
                cores[i]=(FlCpuCore){mask,0};
                all|=mask;
            }
            bool valid=fl_cpu_plan(cores,n,all,&p);
            CHECK(valid==(n>=4));
            ++plans;
            if (!valid) continue;
            CHECK(p.all==all && !(p.client&p.server) && (p.client&1));
            CHECK(bits(p.server)==(n<8?n/2:4));
            CHECK(bits(p.client)==(n-bits(p.server))*strands);
            for (unsigned i=0;i<n;++i) {
                uint64_t group=cores[i].threads;
                CHECK(((p.client&group)==group && !(p.server&group)) ||
                      (!(p.client&group) && bits(p.server&group)==1));
            }
            for (unsigned i=0;i<n/2;++i) {
                FlCpuCore tmp=cores[n-i-1];
                cores[n-i-1]=cores[i];
                cores[i]=tmp;
            }
            CHECK(fl_cpu_plan(cores,n,all,&q));
            CHECK(q.server==p.server && q.client==p.client);
            CHECK(!fl_cpu_plan(cores,n,all^1,&q));
            cores[0]=cores[1];
            CHECK(!fl_cpu_plan(cores,n,all,&q));
        }
    }
    for (int i=0;i<8;++i) cores[i]=(FlCpuCore){3ULL<<(2*i),1};
    for (int i=8;i<12;++i) cores[i]=(FlCpuCore){1ULL<<(8+i),0};
    CHECK(fl_cpu_plan(cores,12,0xfffff,&p));
    CHECK(p.server==0x5050 && p.client==0xf0f0f);
    for (int i=0;i<8;++i) cores[i].performance=0;
    CHECK(fl_cpu_plan(cores,12,0xfffff,&q));
    CHECK(q.server==p.server && q.client==p.client);
    cores[0].performance=cores[3].performance=2;
    CHECK(!fl_cpu_plan(cores,12,0xfffff,&p));
    for (int i=0;i<8;++i) cores[i]=(FlCpuCore){1ULL<<(7*i),i%2 ? 4U:1U};
    uint64_t sparse=0;
    for (int i=0;i<8;++i) sparse|=cores[i].threads;
    CHECK(fl_cpu_plan(cores,8,sparse,&p));
    CHECK(p.server==((1ULL<<21)|(1ULL<<49)));
    CHECK(!fl_cpu_plan(cores,8,0,&p));
    CHECK(!fl_cpu_plan(cores,8,sparse,NULL));
    CHECK(fl_cpu_tag("12345678",8,"test-a",6)!=fl_cpu_tag("12345678",8,"test-b",6));
    CHECK(fl_cpu_tag("12345678",8,"test-a",6)!=fl_cpu_tag("12345679",8,"test-a",6));
    CHECK(!fl_cpu_tag("",0,"x",1));
    CHECK(!fl_cpu_tag("12345678",8,NULL,0));
    CHECK(!fl_cpu_tag("12345678",8,"x",129));
}
static uint64_t current(void) {
    DWORD_PTR cur=0,sys=0;
    CHECK(GetProcessAffinityMask(GetCurrentProcess(),&cur,&sys));
    return cur;
}
static HANDLE simulate(bool client, uint64_t key) {
    wchar_t name[64];
    fl_cpu_name(name,client,key);
    HANDLE h=CreateEventW(NULL,TRUE,TRUE,name);
    CHECK(h!=NULL && GetLastError()!=ERROR_ALREADY_EXISTS);
    return h;
}
static BOOL WINAPI fake_sets(HANDLE h,PULONG ids,ULONG len,PULONG count) {
    (void)h; (void)ids; (void)len;
    *count=1;
    return FALSE;
}
static int live_tests(void) {
    HANDLE self=GetCurrentProcess();
    uint64_t saved=current();
    int rc=fl_cpu_check();
    if (rc==FL_CPU_UNSUPPORTED || rc==FL_CPU_RESTRICTED) {
        printf("live skipped: hardware or existing limits rc=%d\n",rc);
        return 0;
    }
    CHECK(rc==0 && fl_cpu.plan.all==saved);
    FlCpuPlan p=fl_cpu.plan;
    uint64_t key=UINT64_C(0x80FD27A200000000)|GetCurrentProcessId();
    printf("plan all=%llx client=%llx server=%llx\n",(unsigned long long)p.all,
           (unsigned long long)p.client,(unsigned long long)p.server);
    CHECK(fl_cpu_tick(true,key)==FL_CPU_WAIT && current()==saved);
    CHECK(fl_cpu_peer(false,key) && !fl_cpu_peer(true,key));
    HANDLE wrong=simulate(false,key+1);
    CHECK(fl_cpu_tick(true,key)==FL_CPU_WAIT && current()==saved);
    CHECK(CloseHandle(wrong));
    fl_cpu_close();
    CHECK(!fl_cpu_peer(false,key));
    CHECK(fl_cpu_tick(false,key)==FL_CPU_WAIT && !fl_cpu.beacon && current()==saved);
    DWORD handles=0,end=0;
    CHECK(GetProcessHandleCount(self,&handles));
    for (int i=0;i<96;++i) {
        bool client=i%2!=0;
        HANDLE h=simulate(!client,key);
        CHECK(fl_cpu_tick(client,key)==FL_CPU_ACTIVE);
        CHECK(current()==(client?p.client:p.server));
        CHECK(fl_cpu_peer(!client,key));
        CHECK(fl_cpu_tick(client,key)==FL_CPU_ACTIVE);
        if (i%3==0) {
            CHECK(CloseHandle(h));
            CHECK(fl_cpu_tick(client,key)==FL_CPU_WAIT);
        } else if (i%3==1) {
            CHECK(fl_cpu_tick(client,key+1)==FL_CPU_WAIT);
            CHECK(CloseHandle(h));
        } else {
            fl_cpu_close();
            CHECK(CloseHandle(h));
        }
        CHECK(current()==saved);
        fl_cpu_close();
        CHECK(!fl_cpu_peer(false,key) && !fl_cpu_peer(true,key));
    }
    CHECK(GetProcessHandleCount(self,&end));
    CHECK(end<=handles+1);
    HANDLE conflict=simulate(true,key);
    CHECK(fl_cpu_tick(true,key)==FL_CPU_BUSY && current()==saved);
    CHECK(CloseHandle(conflict));
    fl_cpu_close();
    HANDLE peer=simulate(false,key);
    CHECK(SetProcessAffinityMask(self,fl_cpu_first(saved)));
    CHECK(fl_cpu_tick(true,key)==FL_CPU_RESTRICTED);
    CHECK(current()==fl_cpu_first(saved));
    fl_cpu_close();
    CHECK(current()==fl_cpu_first(saved));
    CHECK(SetProcessAffinityMask(self,saved));
    CHECK(fl_cpu_check()==0);
    fl_cpu.defaults=fake_sets;
    CHECK(fl_cpu_tick(true,key)==FL_CPU_RESTRICTED && current()==saved);
    fl_cpu_close();
    CHECK(fl_cpu_tick(true,key)==FL_CPU_ACTIVE && current()==p.client);
    CHECK(SetProcessAffinityMask(self,fl_cpu_first(saved)));
    CHECK(fl_cpu_tick(true,key)==FL_CPU_CHANGED && current()==fl_cpu_first(saved));
    CHECK(!fl_cpu_peer(false,key));
    CHECK(SetProcessAffinityMask(self,saved));
    CHECK(fl_cpu_tick(true,key)==FL_CPU_CHANGED && current()==saved);
    fl_cpu_close();
    CHECK(fl_cpu_tick(true,key)==FL_CPU_ACTIVE);
    CHECK(SetProcessAffinityMask(self,saved));
    fl_cpu_close();
    CHECK(current()==saved);
    CHECK(CloseHandle(peer));
    printf("live cycles=96 handles_delta=%ld recovery=ok\n",(long)(end-handles));
    return 1;
}
int main(void) {
    plan_tests();
    int live=live_tests();
    printf("ok plans=%d checks=%d live=%d\n",plans,checks,live);
    return 0;
}
