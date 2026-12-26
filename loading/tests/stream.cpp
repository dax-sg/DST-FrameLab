// Exercise the same private stream implementation without loading the client.
#include "../src/anim_cache.cpp"
#include "../src/packed_window.hpp"
#include <cstdio>
#include <numeric>
#include <fstream>
#include <random>
using namespace dst768513;
#define VERIFY(x) do{ if(!(x)){std::fprintf(stderr,"Failure at %d: %s\n",__LINE__,#x);return 2;} }while(false)
// Build selection itself is exercised separately with the installed EXEs.
int fl_current_build() noexcept{
    static const int build=[](){
        auto previous=_wgetenv(L"FRAMELAB_VERIFY_ANIM_768736");
        return previous && *previous ? 768736 : 768999;
    }();
    return build;
}
static int observed=0;
static void recursive_log(const char*,...){
    if(!stream_counters().empty())++observed;
}
int main(){
    {
        std::vector<unsigned char> a(33024,0xda),b(a);
        for(size_t n=0;n<=32768;n+=n<1024?1:241){
            auto x=a.data()+n%64,y=b.data()+(n*3)%64;
            VERIFY(fl11::buffer::equal(x,y,n));
            if(!n)continue;
            for(size_t i : {size_t(0),n/2,n-1}){
                y[i]^=1;
                VERIFY(!fl11::buffer::equal(x,y,n));
                y[i]^=1;
            }
        }
        for(size_t i=0;i<512;++i){
            b[i]^=1;
            VERIFY(!fl11::buffer::equal(a.data(),b.data(),512));
            b[i]^=1;
        }
    }
    {
        PackedWindow pool;
        {
            PackedWindow::Input first(pool,1700000);
            VERIFY(first.get());*first.get()=31;
            PackedWindow::Input nested(pool,1700000);
            VERIFY(nested.get()&&nested.get()!=first.get()&&*first.get()==31);
        }
        VERIFY(pool.stats().retained==2*mib);
        {
            PackedWindow::Input again(pool,1400000);
            VERIFY(again.get()&&pool.stats().hits==1&&pool.stats().reused==1400000);
            pool.loading(false);
            pool.loading(true); // a lease from the old VM may not repopulate this window
        }
        VERIFY(pool.stats().retained==0);
        {PackedWindow::Input large(pool,4*mib+1);VERIFY(large.get());}
        VERIFY(pool.stats().retained==0);
        {PackedWindow::Input max(pool,4*mib);VERIFY(max.get());}
        VERIFY(pool.stats().peak==4*mib&&pool.stats().retained==4*mib);
        pool.loading(false);
        {PackedWindow::Input after(pool,1024);VERIFY(after.get());}
        VERIFY(pool.stats().retained==0&&pool.stats().hits==1);
        std::puts("PASS packed input reuse, reentrancy, cap, VM release");
    }
    size_t previousChanges=0,currentChanges=0,retired=0;
    for(size_t i=0;i<std::size(priority);++i){
        VERIFY(&priority_for(765779,i)==&priority[i]);
        VERIFY(&priority_for(768513,i)==&priority[i]);
        VERIFY(&priority_for(0,i)==&priority[i]);
        VERIFY(&priority_for(999999,i)==&priority[i]);
        const auto& previous=priority_for(768736,i);
        const auto& current=priority_for(768999,i);
        VERIFY(&asset_at(i)==(fl_current_build()==768736?&previous:&current));
        const bool changedHere=(i>=4167 && i<=4169) || i==4175 || i==4176;
        VERIFY((previous.member!=current.member)==changedHere);
        VERIFY(bool(previous.file)==bool(current.file));
        if(!current.file){
            VERIFY(i==5815 && !current.member.packed && !current.member.bytes);
            ++retired;
        }else{
            previousChanges+=previous.member!=priority[i].member;
            currentChanges+=current.member!=priority[i].member;
        }
    }
    VERIFY(previousChanges==22 && currentChanges==27 && retired==1);
    const auto previousPath=_wgetenv(L"FRAMELAB_VERIFY_ANIM_768736");
    const auto currentPath=_wgetenv(L"FRAMELAB_VERIFY_ANIM_768999");
    VERIFY(!(previousPath && *previousPath && currentPath && *currentPath));
    const auto path=fl_current_build()==768736?previousPath:currentPath;
    if(path && *path){
        auto queue=std::make_unique<Queue>();
        queue->source=path;
        Decoder decoder;
        std::vector<Byte> scratch;
        size_t valid=0;
        for(size_t i=0;i<std::size(priority);++i){
            const auto& p=queue->scheduled(i);
            if(!p.file)continue;
            scratch.resize(size_t(p.member.packed)+p.member.bytes);
            if(!queue->read(p,decoder,scratch.data())){
                std::fprintf(stderr,"Mismatch: %zu %s\n",i,p.file);
                return 2;
            }
            ++valid;
        }
        VERIFY(valid+retired==std::size(priority));
        prime_stream(queue->source.parent_path(),64);
        auto staged=staging().candidate;
        if(staged){
            VERIFY(staged->primed&&staged->prefix==staged->next&&staged->live<=staged->cap/8);
            uint64_t bytes=0;
            for(size_t i=0;i<staged->prefix;++i){
                const auto& p=asset_at(i);
                auto buf=staged->entries[i].buffer;
                VERIFY(buf);
                scratch.resize(p.member.bytes);
                VERIFY(decoder.decode(p.member,buf+p.member.bytes,scratch.data()));
                VERIFY(!std::memcmp(scratch.data(),buf,p.member.bytes));
                bytes+=p.member.bytes+p.member.packed;
            }
            VERIFY(bytes==staged->primeBytes);
            std::printf("PASS direct staging entries=%zu bytes=%llu\n",staged->prefix,bytes);
            staged->stop();VERIFY(!staged->arena&&!staged->live);
        }
        cancel_prime();
        const auto changed=fl_current_build()==768736?previousChanges:currentChanges;
        std::printf("%d: %zu verified, %zu updated, %zu retired\n",fl_current_build(),valid,changed,retired);
    }
    VERIFY(data_key(".\\scripts\\update.lua")=="scripts/update.lua");
    VERIFY(data_key("scripts/../foo").empty() && data_key("C:\\mods").empty());
    VERIFY(data_key(std::string("abc\0def",7)).empty());
    VERIFY(data_key("/scripts/use.lua").empty()&&data_key("//machine/a").empty());
    auto dir=fs::current_path()/("lookup-fixture-"+std::to_string(GetCurrentProcessId()));
    auto mod=dir/"mods"/"Example";
    VERIFY(!fs::exists(dir));
    fs::create_directories(mod/"anim");
    fs::create_directories(dir/"data"/"images");
    std::ofstream(mod/"modmain.lua")<<"--";
    std::ofstream(mod/"modinfo.lua")<<"--";
    std::ofstream(dir/"data"/"images"/"example.tex")<<"fixture";
    {
        Lookup lookup;lookup.init(dir/"data");
        VERIFY(lookup.present("images/example.tex"));
        VERIFY(!lookup.missing("../mods/Example/anim/a.zip","Example"));
        VERIFY(lookup.missing("../mods/Example/scripts/a.lua","Example"));
        VERIFY(!lookup.missing("../mods/Example/scripts/a.lua","Other"));
        VERIFY(!lookup.missing("../mods/Example/scripts/../../x","Example"));
        VERIFY(!lookup.missing("../mods/workshop-123/scripts/a.lua",""));
        fs::create_directory(mod/"scripts");
        VERIFY(WaitForSingleObject(lookup.roots["Example"]->notice.h,1000)==WAIT_OBJECT_0);
        VERIFY(!lookup.missing("../mods/Example/scripts/a.lua","Example"));
    }
    fs::remove(mod/"scripts");fs::remove(mod/"anim");fs::remove(mod/"modmain.lua");fs::remove(mod/"modinfo.lua");
    fs::remove(dir/"data"/"images"/"example.tex");fs::remove(dir/"data"/"images");
    fs::remove(dir/"data");fs::remove(mod);fs::remove(dir/"mods");fs::remove(dir);
    std::puts("PASS legacy path filter, mod override and live directory invalidation");
    auto view=std::make_unique<SessionView>();
    Schedule<6> a,b,c;
    a.fingerprint=b.fingerprint=768513;
    for(auto id:{4,4,2,0,1,8})a.visit(id);
    VERIFY(a.used==4&&a.learn(view.get())&&a.changed==4);
    VERIFY(a.order[0]==0&&b.restore(view.get())&&b.order[0]==4&&b.rank[4]==0);
    VERIFY(b.order[3]==3&&b.order[5]==5&&!c.restore(view.get()));
    view->order[0]=5;
    VERIFY(!b.restore(view.get()));
    view->checksum=libdeflate_crc32(0,view->order,12);
    VERIFY(!b.restore(view.get()));
    a.activate();VERIFY(a.order==b.order&&a.used==0&&a.rank[4]==0);
    std::puts("PASS adaptive order, missing IDs, wrong build, damaged and duplicate records");
    Decoder decoder;
    const unsigned char input[]={0xcb,0x48,0xcd,0xc9,0xc9,0x07,0x00};
    unsigned char dst[8]={};
    Member m{0x3610a686u,7,5,0};
    VERIFY(decoder.decode(m,input,dst)&&std::memcmp(dst,"hello",5)==0);
    ++m.crc;VERIFY(!decoder.decode(m,input,dst));
    --m.crc;--m.packed;VERIFY(!decoder.decode(m,input,dst));
    ++m.packed;++m.bytes;VERIFY(!decoder.decode(m,input,dst));
    std::puts("PASS full ZIP entry, reject CRC, truncation and length errors");
    {
        auto ledger=[](){return fl8::resources[fl8::Animation].read().live;};
        auto held=ledger();
        auto tail=std::make_unique<Queue>();
        VERIFY(tail->initialize(8*mib));
        auto* left=tail->take(64);
        auto* gap=tail->take(3*mib);
        auto* right=tail->take(128);
        VERIFY(left&&gap&&right);
        left[63]=23;right[0]=77;right[127]=39;
        tail->give(gap,3*mib);
        tail->next=count;tail->working=1;
        tail->finish(1,true);
        MEMORY_BASIC_INFORMATION info{};
        VERIFY(VirtualQuery(gap+mib,&info,sizeof(info))&&info.State==MEM_RESERVE);
        VERIFY(VirtualQuery(left,&info,sizeof(info))&&info.State==MEM_COMMIT);
        VERIFY(VirtualQuery(right,&info,sizeof(info))&&info.State==MEM_COMMIT);
        VERIFY(tail->tailOnly&&tail->returnedBytes>=7*mib&&tail->tailLive==192);
        VERIFY(ledger()==held+8*mib-tail->returnedBytes);
        VERIFY(left[63]==23&&right[0]==77&&right[127]==39&&!tail->take(64));
        tail->give(right,128);
        tail->stop();
        VERIFY(tail->arena&&left[63]==23&&!tail->restart());
        tail->give(left,64);
        VERIFY(ledger()==held&&tail->restart()&&!tail->tailOnly&&!tail->returnedBytes);
        for(unsigned i=0;i<32;++i){
            auto* p=tail->take(64);
            VERIFY(p);
            p[4]=Byte(i);tail->next=count;tail->working=1;
            std::thread release([&]{tail->finish(1,true);});
            {
                Queue::Arena e;
                std::lock_guard lock(tail->lock);
                e=tail->stop();
                VERIFY(!e&&p[4]==i);
                e=tail->give(p,64);
            }
            release.join();
            VERIFY(!tail->working&&!tail->live&&!tail->arena&&!tail->returningPages);
            VERIFY(ledger()==held&&tail->restart());
        }
        auto* pending=tail->take(3*mib);
        VERIFY(pending);
        pending[3]=83;tail->next=count;tail->working=1;
        std::thread release([&]{tail->finish(1,true);});
        bool waiting=false;
        for(int i=0;i<200&&!waiting;++i){
            {std::lock_guard lock(tail->lock);waiting=tail->waitingTail;}
            if(!waiting)std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        {
            std::lock_guard lock(tail->lock);
            tail->stop();
        }
        release.join();
        VERIFY(waiting&&pending[3]==83&&tail->arena&&tail->end);
        tail->give(pending,3*mib);
        VERIFY(ledger()==held&&!tail->arena);
        std::puts("PASS last worker returns free pages, live edges, cancellation, 32 stop/restart races");
    }
    auto q=std::make_unique<Queue>();
    VERIFY(!q->initialize(0));
    VERIFY(q->initialize(4*mib));
    VERIFY(q->take(5*mib)==nullptr);
    std::mt19937 rng(768513);
    struct Block{unsigned char* p;size_t n;unsigned char v;};
    std::vector<Block> held;
    for(int round=0;round<120;++round){
        for(unsigned i=0;i<150;++i){
            size_t n=(1+rng()%512)*64;
            auto p=q->take(n);
            if(!p)break;
            unsigned char v=static_cast<unsigned char>(rng());
            std::memset(p,v,n);held.push_back({p,n,v});
        }
        std::shuffle(held.begin(),held.end(),rng);
        size_t keep=round==119?0:held.size()/2;
        while(held.size()>keep){
            auto b=held.back();held.pop_back();
            VERIFY(std::all_of(b.p,b.p+b.n,[&](auto x){return x==b.v;}));
            q->give(b.p,b.n);
        }
        VERIFY(q->live<=q->cap);
    }
    VERIFY(q->live==0 && q->freeList.size()==1 && q->freeList.front().length==q->cap);
    {
        auto window=std::make_unique<Queue>();
        size_t bytes=0;
        for(int i=0;i<3;++i)bytes+=Queue::cost(window->scheduled(i).member);
        VERIFY(bytes>0&&window->initialize(bytes));
        for(int i=0;i<3;++i){
            auto* b=window->take(Queue::cost(window->scheduled(i).member));
            VERIFY(b);window->entries[i].buffer=b;
        }
        window->next=12;window->latest=11;
        auto* piece=window->make_space(64);
        VERIFY(piece&&window->evicted==1&&window->floor==1);
        VERIFY(window->entries[1].buffer&&window->entries[2].buffer&&window->peak<=bytes);
        window->give(piece,64);
        window->stop();VERIFY(!window->arena&&window->live==0);
    }
    {
        auto late=std::make_unique<Queue>();
        const auto first=late->scheduled(0).member,distant=late->scheduled(166).member;
        const auto cost=Queue::cost(first);
        VERIFY(first.packed&&first.bytes&&distant.bytes&&late->initialize(cost+64));
        late->entries[0].buffer=late->take(cost);
        std::memset(late->entries[0].buffer,3,cost);
        late->next=167;
        late->index.emplace(first,0);late->index.emplace(distant,166);
        std::vector<unsigned char> data(first.packed,3),dest(first.bytes,0);
        // A not-yet-decoded distant member misses without touching the inputs.
        VERIFY(!late->consume(distant,data.data(),dest.data()));
        VERIFY(late->entries[0].buffer&&late->live==cost);
        VERIFY(late->consume(first,data.data(),dest.data())&&dest.back()==3);
        VERIFY(late->live==0&&late->evicted==0);
        late->stop();
    }
    {
        auto sw=std::make_unique<Queue>();
        size_t cap=0;
        for(size_t i=0;i<3;++i)cap+=Queue::cost(sw->scheduled(i).member);
        VERIFY(sw->initialize(cap)&&sw->wanted(0));
        for(size_t i=0;i<3;++i){
            sw->entries[i].buffer=sw->take(Queue::cost(sw->scheduled(i).member));
            VERIFY(sw->entries[i].buffer);
            sw->entries[i].buffer[0]=Byte(i+1);
        }
        sw->next=sw->prefix=3;
        std::swap(sw->plan.order[0],sw->plan.order[1]);
        std::swap(sw->plan.order[2],sw->plan.order[4]);
        sw->adopt_prefix();
        VERIFY(sw->prefix==2&&sw->next==2&&sw->entries[0].buffer[0]==2&&sw->entries[1].buffer[0]==1);
        VERIFY(sw->live==cap-Queue::cost(priority_for(sw->build,2).member));
        sw->entries[0].requested=true;
        VERIFY(!sw->wanted(0)&&sw->wanted(1));
        sw->stop();
        VERIFY(!sw->wanted(5)&&sw->live==0&&!sw->arena);
        VERIFY(sw->restart()&&sw->wanted(0));
        sw->stop();
    }
    {
        auto transfer=std::make_unique<Queue>();
        const auto& first=transfer->scheduled(0).member;
        const auto n=Queue::cost(first);
        VERIFY(n&&transfer->initialize(n+64));
        auto* page=transfer->arena.get();
        auto* span=transfer->take(n);
        transfer->entries[0].buffer=span;
        transfer->next=1;
        transfer->index.emplace(first,0);
        std::memset(span,45,n);
        std::vector<Byte> zipped(first.packed,45),raw(first.bytes,11);
        transfer->park();
        VERIFY(!transfer->consume(first,zipped.data(),raw.data())&&raw.front()==11);
        VERIFY(transfer->adopt()&&!transfer->adopt());
        VERIFY(transfer->arena.get()==page&&transfer->next==1&&transfer->live==n);
        VERIFY(transfer->consume(first,zipped.data(),raw.data())&&raw.back()==45);
        transfer->park();
        transfer->handoffUntil=Clock::now()-std::chrono::seconds(1);
        Byte* ignored=nullptr;
        VERIFY(!transfer->adopt()&&transfer->reserve(ignored)==count&&!ignored);
        VERIFY(transfer->end&&!transfer->arena&&!transfer->live);
        MEMORY_BASIC_INFORMATION region{};
        VERIFY(VirtualQuery(page,&region,sizeof region)&&region.State==MEM_FREE);
        std::puts("PASS bounded transfer, byte check, abandoned VM releases virtual pages");
    }
    auto& member=priority[0].member;
    q->index.emplace(member,0);
    q->next=1;
    q->entries[0].buffer=q->take(q->cost(member));
    std::memset(q->entries[0].buffer,1,q->cost(member));
    std::vector<unsigned char> zipped(member.packed,0),raw(member.bytes,9);
    VERIFY(!q->consume(member,zipped.data(),raw.data()));
    VERIFY(q->live==0&&q->different==1&&raw.front()==9);
    auto p=q->take(128);VERIFY(p);
    q->stop();VERIFY(q->arena && !q->restart());
    q->give(p,128);VERIFY(!q->arena&&q->live==0);
    VERIFY(q->restart()&&q->arena&&q->next==0&&!q->end&&!q->entries[0].requested);
    queue.store(q.get());
    stream_stats(recursive_log,"assets");
    VERIFY(observed>=2&&!q->arena&&q->freeList.empty()&&!q->live);
    VERIFY(q->restart());
    auto* inFlight=q->take(128);
    VERIFY(inFlight);inFlight[127]=53;
    stream_stats(nullptr,"vm_close");
    stream_stats(nullptr,"vm_close");
    VERIFY(q->end&&q->live==128&&!q->restart()&&inFlight[127]==53);
    q->give(inFlight,128);
    VERIFY(!q->arena&&!q->live&&q->restart());
    stream_stats(nullptr,"vm_close");
    queue.store(nullptr);
    std::puts("PASS retirement, lock-free callback boundary, no spans retained");
    std::puts("PASS resume on next VM after idle release");
    std::puts("PASS fixed RAM budget, fragmentation, coalescing, changed archive, in-flight stop");
    return 0;
}
