#include <thread>
#include "early.hpp"
#include "miniz.h"
#include <cstdio>
#include <fstream>
#include <iostream>
using namespace dst768513;
namespace fs=std::filesystem;
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);return 2;}}while(0)
static bool reported=false;
static void reenter(const char*,...){
    reported=early::counters().find("early_used=1")!=std::string::npos;
}
int main(int argc,char** argv){
    auto data=fs::current_path()/("warm-script-test-"+std::to_string(GetCurrentProcessId()));
    CHECK(!fs::exists(data));
    fs::create_directories(data/"databundles");
    auto file=data/"databundles/scripts.zip";
    bool broken=argc>1&&std::string(argv[1])=="broken";
    if(broken)std::ofstream(file)<<"broken ZIP";
    else{
        mz_zip_archive z{};
        CHECK(mz_zip_writer_init_heap(&z,0,0));
        for(int i=0;i<256;++i){
            auto k="scripts/one"+std::to_string(i)+".lua";
            CHECK(mz_zip_writer_add_mem(&z,k.c_str(),"return true",11,2));
        }
        void* bytes=nullptr;size_t n=0;
        CHECK(mz_zip_writer_finalize_heap_archive(&z,&bytes,&n));
        std::ofstream(file,std::ios::binary).write((const char*)bytes,n);
        mz_free(bytes);mz_zip_writer_end(&z);
    }
    SetEnvironmentVariableA("DSTFAST_EARLY","0");CHECK(!early::start(data));
    SetEnvironmentVariableA("DSTFAST_EARLY","1");
    fs::create_directory(data/"scripts");CHECK(!early::start(data));fs::remove(data/"scripts");
    if(argc>1&&std::string(argv[1])=="pending"){
        // Stop the producer just before publishing. The callback must never
        // consume an incomplete slot, reopen it, or block on a polling call.
        auto& s=early::state();
        s.started=true;s.path=file.make_preferred();
        bool pending=false,handled=false;std::string token;
        CHECK(!early::acquire(data,token,nullptr,&pending,0,&handled));
        CHECK(pending&&handled&&!s.consumed&&!s.taken);
        CHECK(!early::acquire(data,token,nullptr,&pending,0,&handled));
        CHECK(pending&&handled&&token.empty()&&!s.consumed);
        auto z=dst_zip_open(file.c_str(),64ull<<20);
        CHECK(z&&dst_prefetch_scripts(z)==OK);
        s.archive.reset(z);s.hash=dst_archive_digest(z);s.rc=OK;s.done=true;
        auto extra=file.parent_path()/"images.zip";
        CHECK(fs::copy_file(file,extra));
        auto worker=s.directories=std::make_shared<early::Directories>();
        early::DirectoriesRef reader;
        CHECK(early::acquire(data,token,reenter,&pending,0,&handled,&reader)==z&&reported);
        CHECK(reader&&reader==worker&&!s.directories);
        CHECK(!reader->any([](ZipCache*){return true;}));
        // The directory container outlives its producer, with no negative
        // answer cached while the other six optional bundles are absent.
        worker->build(file);worker.reset();
        char buf[24]{};size_t bytes=0;
        CHECK(reader->any([&](ZipCache* h){return dst_zip_read(h,"scripts/one2.lua",buf,sizeof buf,&bytes)==OK;}));
        CHECK(bytes==11&&std::string(buf,bytes)=="return true");
        reader.reset();
        // Offline stress only. The active game never creates these extra readers.
        for(const char* name:early::bundles){
            auto testfile=file.parent_path()/name;
            if(testfile!=extra)CHECK(fs::copy_file(file,testfile));
        }
        std::atomic<unsigned> seen{0},partial{0};
        for(int i=0;i<64;i++){
            auto owner=std::make_shared<early::Directories>();
            std::atomic<int> started{0};
            std::atomic<bool> done{false};
            auto visitor=[&,h=owner](){
                auto scan=[&](){
                    int n=0;
                    h->any([&](ZipCache* z){if(z)++n;return false;});
                    if(n!=0&&n!=7)++partial;
                    return n;
                };
                if(scan()!=0)++partial;
                ++started;
                while(!done.load()){scan();std::this_thread::yield();}
                if(scan()!=7)++partial;
                ++seen;
            };
            std::thread a(visitor),b(visitor);
            while(started.load()!=2)std::this_thread::yield();
            owner->build(file);owner.reset();
            done.store(true);
            a.join();b.join();
        }
        CHECK(seen==128&&partial==0);
        // Drop the consumer while a retained producer is still able to publish.
        for(int i=0;i<16;i++){
            auto v=std::make_shared<early::Directories>();
            std::weak_ptr<early::Directories> weak=v;
            std::atomic<bool> go{false};
            std::thread job([&,w=v](){while(!go.load())std::this_thread::yield();w->build(file);});
            v.reset();CHECK(!weak.expired());go=true;job.join();CHECK(weak.expired());
        }
        for(const char* name:early::bundles)CHECK(fs::remove(file.parent_path()/name));
        std::printf("PASS 64 concurrent publications, 128 readers, 0 partial sets; 16 consumer releases and 7 file removals\n");

        CHECK(!pending&&handled&&s.taken&&s.consumed&&token.size()==32);
        CHECK(!early::acquire(data,token,nullptr,&pending,0,&handled)&&!pending&&!handled);
        dst_zip_close(z);fs::remove(file);fs::remove(file.parent_path());fs::remove(data);
        std::puts("PASS one producer, deferred adoption and single ownership");return 0;
    }
    CHECK(early::start(data)&&early::start(data));
    std::string hash;
    // Exercise the server's nonblocking hand-off even on a busy CI host.
    // The deadline here is a test watchdog, not an in-game grace period.
    bool pending=false,handled=false;
    auto until=GetTickCount64()+5000;
    ZipCache *cached=nullptr;
    do{
        cached=early::acquire(data,hash,nullptr,&pending,0,&handled);
        CHECK(handled&&(!pending||(!cached&&hash.empty())));
        if(pending)Sleep(1);
    }while(pending&&GetTickCount64()<until);
    CHECK(!pending);
    if(broken)CHECK(!cached&&hash.empty());
    else{
        CHECK(cached&&hash.size()==32);
        ZipStats z{};
        CHECK(dst_zip_stats(cached,&z)==OK&&z.cached==256&&!z.errors);
        char s[20]{};size_t len=0;
        CHECK(dst_zip_read(cached,"scripts/one2.lua",s,sizeof s,&len)==OK&&std::string(s)=="return true");
        dst_zip_close(cached);
    }
    CHECK(!early::acquire(data,hash,nullptr));
    fs::remove(file);fs::remove(file.parent_path());fs::remove(data);
    std::cout<<"PASS async pack, disabled, loose files and ownership transfer"<<early::counters()<<"\n";
}
