// Completely synthetic. No helpers read Steam libraries or start the game.
#include "../src/catalog.hpp"
#include "miniz.h"
#include <windows.h>
#include <filesystem>
#include <thread>
#include <fstream>
#include <cstdio>
#include <atomic>
#include <thread>
#include <chrono>
#include <vector>
#include <cstring>
#include <stdexcept>
using namespace dst768513;
namespace fs=std::filesystem;
namespace c=dst768513::catalog;
static size_t passed;
#define CHECK(x) do{ ++passed; if(!(x)){std::fprintf(stderr,"catalog:%d %s\n",__LINE__,#x);return 2;} }while(0)
struct Fixture {
    fs::path root=fs::current_path()/("v5-catalog-"+std::to_string(GetCurrentProcessId()));
    Fixture(){if(!fs::create_directory(root))throw std::runtime_error("fixture exists");}
    ~Fixture(){
        c::retire();
        std::error_code ec;
        fs::remove_all(root,ec);
    }
};
void put(const fs::path& p,const std::string& s){
    fs::create_directories(p.parent_path());
    std::ofstream f(p,std::ios::binary);f<<s;
    if(!f)throw std::runtime_error("fixture file");
}
struct Archive {
    mz_zip_archive z{};
    std::vector<unsigned char> buf;
    Archive(){if(!mz_zip_writer_init_heap(&z,0,0))throw std::runtime_error("zip");}
    void add(const char* name,const std::string& bytes){
        if(!mz_zip_writer_add_mem(&z,name,bytes.data(),bytes.size(),MZ_BEST_SPEED))
            throw std::runtime_error("zipadd");
    }
    void save(const fs::path& p){
        void* mem{};size_t n{};
        if(!mz_zip_writer_finalize_heap_archive(&z,&mem,&n))throw std::runtime_error("zipfinish");
        buf.assign((unsigned char*)mem,(unsigned char*)mem+n);
        put(p,{reinterpret_cast<const char*>(mem),n});mz_free(mem);mz_zip_writer_end(&z);
    }
};
void logline(const char* s,...){
    va_list args;va_start(args,s);vprintf(s,args);puts("");va_end(args);
}
static bool done(){
    for(int i=0;i<1000&&!c::idle();i++)Sleep(5);
    return c::idle();
}
int main(){
    Fixture a;auto data=a.root/"game/data",mods=data.parent_path()/"mods",workshop=a.root/"322330";
    fs::create_directories(data);
    const auto wc=workshop/"911",lc=mods/"Example";
    for(auto folder:{wc,lc}){
        put(folder/"modinfo.lua","version='1'");
        put(folder/"modmain.lua","return true");
        put(folder/"scripts/a.lua","return 112233");
        put(folder/"scripts/b.lua","return 44");
        put(folder/"scripts/binary.lua","\x1bLua");
        put(folder/"i18n/cn.po","msgstr \"TXT\"");
        put(folder/"images/foo.tex",std::string(7000,'t'));
    }
    const std::string mnfs("MNFS\x01\0\0\0\x01\0\0\0" "1234",16);
    put(wc/"mod.manifest",mnfs);
    Archive flat;
    flat.add("modinfo.lua","version='v5'");flat.add("modmain.lua","return 2");
    flat.add("scripts/in.lua","return 7");flat.add("i18n/cn.po","PO archive");
    flat.save(mods/"Packed.zip");
    Archive invalid;
    invalid.add("modinfo.lua","A");invalid.add("modmain.lua","B");
    invalid.add("scripts/dup.lua","C");invalid.add("scripts/dup.lua","D");
    invalid.save(mods/"Rejected.zip");
    Archive anim;
    std::string original(20000,'A');original[555]='B';
    anim.add("anim.bin",original);anim.save(wc/"anim/foo.zip");
    put(wc/"anim/bad.zip","corrupt");
    SetEnvironmentVariableW(L"LOADPROF_WORKSHOP_DIR",workshop.c_str());
    SetEnvironmentVariableW(L"DSTFAST_RAM_MB",L"64");
    c::bind(data,logline);
    CHECK(!c::select("world","../escape\t1\n"));
    CHECK(!c::select("world","Example\tv1\nExample\tv2\n"));
    const auto roster="Example\tv1\nworkshop-911\tv1\nPacked\tv5\nRejected\tv1\n";
    const auto local="../mods/Example/scripts/a.lua",ugc="../mods/workshop-911/scripts/a.lua";
    CHECK(c::select("world",roster));CHECK(done());c::report("ready");
    CHECK(c::stats().roots==4&&c::stats().failed==2&&c::stats().sources>=12);
    CHECK(c::stats().bytes<=c::stats().budget&&c::stats().animationJobs==1&&c::stats().textureHints==2);
    CHECK(!c::qualify(ugc,"workshop-911","scripts/a.lua").empty());
    CHECK(c::qualify(ugc,"workshop-999","scripts/a.lua").empty());
    CHECK(c::qualify(ugc,"workshop-911","scripts/c.lua").empty());
    CHECK(c::qualify("../mods/Example/../../secrets.lua","","").empty());
    CHECK(c::qualify("../mods/NotEnabled/scripts/a.lua","","").empty());
    auto cached=c::source(local,false),cachedUGC=c::source(ugc,false);
    CHECK(cached.text&&*cached.text=="return 112233"&&cachedUGC.text&&*cachedUGC.text==*cached.text);
    CHECK(!c::source("../mods/Example/scripts/binary.lua",false).text);
    auto po=c::source("../mods/workshop-911/i18n/cn.po",false);
    CHECK(po.text&&po.text->find("TXT")!=po.text->npos);
    auto inside=c::source("../mods/Packed/i18n/cn.po",false);
    CHECK(inside.text&&*inside.text=="PO archive"&&inside.archive);
    CHECK(!c::source("../mods/Rejected/scripts/dup.lua",false).text);
    auto& z=anim.buf;
    unsigned offset=30+(z[26]|(z[27]<<8))+(z[28]|(z[29]<<8));
    mz_zip_archive index{};mz_zip_archive_file_stat entry{};
    CHECK(mz_zip_reader_init_mem(&index,z.data(),z.size(),0)&&mz_zip_reader_file_stat(&index,0,&entry));
    unsigned packed=unsigned(entry.m_comp_size);
    mz_zip_reader_end(&index);
    Member m{(uint32_t)mz_crc32(0,(const unsigned char*)original.data(),original.size()),
             packed,(unsigned)original.size(),offset};
    std::string decoded(original.size(),'\0');
    for(unsigned n=0;n<64;n++){
        CHECK(c::consume(m,&z[offset],(unsigned char*)decoded.data())&&original==decoded);
    }
    z[offset]^=1;
    CHECK(!c::consume(m,&z[offset],(unsigned char*)decoded.data()));
    CHECK(c::stats().animationHits==64&&c::stats().learned>=4);
    CHECK(c::select("world","Example\tv2\n")&&done()&&c::stats().replayed==0);
    CHECK(!c::source(ugc,true).text);
    CHECK(c::select("world",roster)&&done()&&c::stats().replayed>=4);
    CHECK(c::next()==local);
    auto age=fs::last_write_time(lc/"scripts/a.lua");
    put(lc/"scripts/a.lua","return 445566");
    fs::last_write_time(lc/"scripts/a.lua",age);
    CHECK(!c::source(local,false).text);
    CHECK(c::qualify(local,"","").empty());
    CHECK(done());
    auto fresh=c::source(local,false);
    CHECK(fresh.text&&fresh.token!=cached.token&&*fresh.text=="return 445566");
    CHECK(c::stats().invalidated>=1);
    auto manifest=wc/"mod.manifest";
    auto age2=fs::last_write_time(manifest);
    put(manifest,mnfs.substr(0,12)+"5678");fs::last_write_time(manifest,age2);
    CHECK(c::qualify(ugc,"workshop-911","scripts/a.lua").empty());
    CHECK(done()&&!c::qualify(ugc,"workshop-911","scripts/a.lua").empty());
    put(manifest,"broken");
    CHECK(c::qualify(ugc,"","").empty()&&done()&&!c::source(ugc,true).text);
    put(manifest,mnfs);
    CHECK(c::select("world","Example\tv1\n"));
    CHECK(c::select("world",roster)&&done()&&c::source(ugc,true).text);
    put(mods/"Packed.zip","broken archive");
    CHECK(c::qualify("../mods/Packed/i18n/cn.po","","").empty());
    CHECK(done()&&!c::source("../mods/Packed/i18n/cn.po",true).text);
    put(mods/"workshop-911/modmain.lua","return 1");
    CHECK(c::qualify(ugc,"","").empty());
    CHECK(done()&&!c::source(ugc,true).text);
    for(unsigned i=0;i<24;++i){
        CHECK(c::select("world","Example\t"+std::to_string(i)+"\n"));
    }
    CHECK(done()&&c::stats().unique<=12);
    CHECK(c::stats().bytes<=c::stats().budget);
    for(int i=0;i<12;i++){
        c::bind(data,logline);
        CHECK(c::select("shard","Example\tv8\n"));
        c::suspend_vm();c::suspend_vm();
        CHECK(!c::select("shard","Example\tv8\n")&&!c::stats().epoch);
    }
    CHECK(done()); // includes retired callbacks; no blocking in VM teardown
    c::bind(data,logline);
    c::report("end");
    c::bind(data,logline,false);
    CHECK(c::select("client","Example\tv8\n")&&done());
    CHECK(c::stats().textureHints==0&&c::stats().animationJobs==0&&c::stats().sources>0);
    c::bind(data,logline);
    CHECK(c::select("shard","Example\tv8\n")&&done());
    CHECK(c::stats().textureHints==0&&c::stats().animationJobs==0&&c::stats().sources>0);
    auto before=c::source(local,false);auto total=c::stats();
    CHECK(before.text&&total.epoch&&total.priorityJobs);
    c::suspend_vm();c::suspend_vm();
    CHECK(!c::select("shard","Example\tv8\n")); // delayed after owner closed
    CHECK(!c::stats().epoch&&!c::source(local,true).text&&c::idle());
    c::bind(data,logline);
    CHECK(!c::source(local,true).text&&c::qualify(local,"","").empty());
    CHECK(c::select("shard","Example\tv8\n")&&done());
    const auto again=c::source(local,false);
    CHECK(again.text==before.text&&again.token!=before.token);
    CHECK(c::stats().rebinds==1&&c::stats().retainedSources==total.sources);
    CHECK(c::stats().budget==total.budget&&c::stats().bytes==total.bytes);
    c::bind(data,logline);
    put(lc/"scripts/a.lua","return 667788");
    CHECK(c::select("shard","Example\tv8\n")&&done());
    auto changed=c::source(local,false);
    CHECK(!c::stats().rebinds&&changed.text&&*changed.text=="return 667788");
    c::bind(data,logline);
    CHECK(c::select("world","Example\tv8\n")&&done()&&!c::stats().rebinds);
    c::bind(data,logline);c::retire();
    CHECK(c::select("world","Example\tv8\n")&&done()&&!c::stats().rebinds);
    // Readers may overlap cancellation, publication, and role changes.
    std::atomic<bool> stop=false,bad=false;
    std::atomic<unsigned> rounds=0;
    {
        std::jthread reader([&](std::stop_token token){
            while(!stop&&!token.stop_requested()){
                auto s=c::stats();
                auto file=c::source(local,false);
                if(s.bytes>s.budget||(file.text&&*file.text!="return 667788"))bad=true;
                ++rounds;
                std::this_thread::yield();
            }
        });
        // Do not count a thread that has not yet been scheduled as a reader.
        // Retain concurrent reads throughout the transition loop.
        const auto deadline=GetTickCount64()+5000;
        while(!rounds.load() && GetTickCount64()<deadline)Sleep(1);
        CHECK(rounds.load()>0);
        for(int i=0;i<32;++i){
            c::bind(data,logline);
            CHECK(c::select(i%2?"shard":"client","Example\tv8\n"));
            if(i%3==0)c::retire();
        }
        stop=true;
    }
    CHECK(rounds.load()>0);CHECK(!bad);CHECK(done());
    c::retire();
    CHECK(!c::source(local,true).text&&!c::stats().epoch);
    std::puts("PASS concurrent catalog readers and 32 VM/role transitions");
    std::printf("PASS %zu checks, local + UGC + packed, isolation, CRC, mutation, learning, cancellation\n",passed);
}

