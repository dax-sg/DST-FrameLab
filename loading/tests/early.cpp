#include "early.hpp"
#include "miniz.h"
#include <cstdio>
#include <fstream>
#include <iostream>
using namespace dst768513;
namespace fs=std::filesystem;
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);return 2;}}while(0)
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
        CHECK(early::acquire(data,token,nullptr,&pending,0,&handled)==z);
        CHECK(!pending&&handled&&s.taken&&s.consumed&&token.size()==32);
        CHECK(!early::acquire(data,token,nullptr,&pending,0,&handled)&&!pending&&!handled);
        dst_zip_close(z);fs::remove(file);fs::remove(file.parent_path());fs::remove(data);
        std::puts("PASS one producer, deferred adoption and single ownership");return 0;
    }
    CHECK(early::start(data)&&early::start(data));
    std::string hash;
    auto cached=early::acquire(data,hash,nullptr);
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
