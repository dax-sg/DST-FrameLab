#include "shard_gate.hpp"
#include "../../core/vm/shard_window.h"
#include <cstdio>
#include <string_view>
using namespace fl8::shards;
#define CHECK(v) do { if(!(v)){std::printf("check line %d failed\n",__LINE__);return 1;} } while(0)
int main(){
    volatile LONG probe=0;
    fl_window_open(&probe);
    CHECK(!fl_window_take(&probe));
    fl_window_reset(&probe,1);
    fl_window_open(&probe);
    for(int n=32;n>=1;n--){
        auto left=fl_window_take(&probe);
        CHECK(left==n && !fl_window_take(&probe));
        fl_window_open(&probe);
        CHECK(!fl_window_take(&probe));
        fl_window_done(&probe,left,1);
    }
    CHECK(!fl_window_take(&probe));
    fl_window_reset(&probe,1);fl_window_open(&probe);
    auto in_flight=fl_window_take(&probe);
    CHECK(in_flight==32);
    fl_window_reset(&probe,0);
    fl_window_done(&probe,in_flight,1);
    CHECK(!fl_window_take(&probe));
    fl_window_reset(&probe,1);fl_window_open(&probe);
    fl_window_done(&probe,fl_window_take(&probe),0);
    CHECK(!fl_window_take(&probe));
    using namespace std::literals;
    auto image=L"Test "+std::to_wstring(GetCurrentProcessId());
    const auto key=[&](const wchar_t *cmd){return identify(cmd,image.c_str());};
    auto m=key(L"dst -cluster Group -shard Master -conf_dir local -persistent_storage_root \"D:\\offline lab\"");
    auto c=key(L"dst -shard Caves -cluster Group -conf_dir local -persistent_storage_root \"D:\\offline lab\" -offline");
    CHECK(m.side==Side::master && c.side==Side::caves && m.name==c.name);
    CHECK(m.name.find(L"Group")==std::wstring::npos);
    CHECK(key(L"dst -cluster Other -shard Master").name!=m.name);
    CHECK(key(L"dst -cluster Group -shard Master -conf_dir other -persistent_storage_root \"D:\\offline lab\"").name!=m.name);
    CHECK(key(L"dst -shard Caves -cluster Group -conf_dir local -persistent_storage_root D:\\other").name!=m.name);
    for(auto cmd:{L"dst",L"dst -cluster G -shard Master -shard Caves",
                  L"dst -cluster X -shard Other",L"dst -cluster X -shard",
                  L"dst -cluster ../T -shard Master",L"dst -shard Caves -cluster -port 1",
                  L"dst -shard Master -console -offline"})CHECK(key(cmd).side==Side::none);
    CHECK(Gate::rendezvous(c).status=="unpaired"sv);
    Gate gate,other;
    CHECK(!gate.prepare(c) && gate.prepare(m) && !other.prepare(m));
    CHECK(Gate::rendezvous(m).status=="unpaired"sv);
    CHECK(Gate::rendezvous(c,0).status=="unpaired"sv);
    CHECK(Gate::rendezvous(c,12).status=="limit"sv);
    gate.post.notify();
    CHECK(Gate::rendezvous(c,15).status=="post"sv);
    gate.tick.notify();
    CHECK(Gate::rendezvous(c).status=="tick"sv);
    gate.release();
    CHECK(Gate::rendezvous(c).status=="unpaired"sv);
    CHECK(other.prepare(m));
    Event one,two;
    CHECK(one.open(c.name.c_str()) && two.open((c.name+L"-tick").c_str()));
    other.release();
    CHECK(WaitForSingleObject(one.handle,0)==WAIT_OBJECT_0 && WaitForSingleObject(two.handle,0)==WAIT_OBJECT_0);
    std::puts("PASS local pair / isolation / bounded timeout / warm teardown");
}
