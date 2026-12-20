// Exercise the same private stream implementation without loading the client.
#include "../src/anim_cache.cpp"
#include <cstdio>
#include <numeric>
#include <fstream>
#include <random>
using namespace dst768513;
#define VERIFY(x) do{ if(!(x)){std::fprintf(stderr,"Failure at %d: %s\n",__LINE__,#x);return 2;} }while(false)
// Build selection itself is exercised separately with the installed EXEs.
int fl_current_build() noexcept{return 768736;}
int main(){
    size_t changed=0,retired=0;
    for(size_t i=0;i<std::size(priority);++i){
        VERIFY(&priority_for(765779,i)==&priority[i]);
        VERIFY(&priority_for(768513,i)==&priority[i]);
        VERIFY(&priority_for(0,i)==&priority[i]);
        const auto& p=asset_at(i);
        if(!p.file){
            VERIFY(!p.member.packed&&!p.member.bytes);
            ++retired;
        }else if(!(p.member==priority[i].member))++changed;
    }
    VERIFY(changed==22 && retired==1);
    if(auto path=_wgetenv(L"FRAMELAB_VERIFY_ANIM_768736");path && *path){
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
        std::printf("768736: %zu verified, %zu updated, %zu retired\n",valid,changed,retired);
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
    q->stop();VERIFY(!q->arena);
    std::puts("PASS resume on next VM after idle release");
    std::puts("PASS fixed RAM budget, fragmentation, coalescing, changed archive, in-flight stop");
    return 0;
}
