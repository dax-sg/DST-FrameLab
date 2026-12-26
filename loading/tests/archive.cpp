// Independent reference decode. Only read ordinary local fixture files.
#include "dstfast.hpp"
#include "miniz.h"
#include "resources.hpp"
#include "server_sources.hpp"
#include <windows.h>
#include <thread>
#include <chrono>
#include <atomic>
#include <array>
#include <cstdio>
#include <string>
#include <vector>
#include <filesystem>
#include <fstream>
#include <memory>
#include <algorithm>
#include <cstring>
#include <string_view>
const char* dst_source_view_key(ZipCache*,std::string_view,size_t&,const char*&,unsigned,unsigned&);
const char* dst_source_view(ZipCache*,const char*,size_t&,const char*&,unsigned,unsigned&);
#include <string_view>
int dst_prefetch_scripts(ZipCache*);
int dst_prepare_scripts(ZipCache*,std::string&);
std::string dst_archive_digest(ZipCache*);
bool dst_matches_prepared(const ZipCache*,std::string_view) noexcept;
bool dst_zip_contains(const ZipCache*,std::string_view) noexcept;
size_t dst_fast_inflated(const ZipCache*);
size_t dst_zip_pooled(const ZipCache*);
namespace fs=std::filesystem;
#define REQUIRE(x) do {if(!(x)){std::fprintf(stderr,"archive line %d: %s\n",__LINE__,#x);return 1;}} while(0)
using Handle=std::unique_ptr<ZipCache,decltype(&dst_zip_close)>;
int check(const fs::path& file,bool full){
    std::ifstream in(file,std::ios::binary|std::ios::ate);
    REQUIRE(in&&in.tellg()>0&&in.tellg()<(128<<20));
    std::vector<unsigned char> source(size_t(in.tellg()));
    in.seekg(0);
    REQUIRE(in.read(reinterpret_cast<char*>(source.data()),source.size()));
    Handle h(dst_zip_open(file.c_str(),64ull<<20),dst_zip_close);
    std::string identity="old";
    REQUIRE(dst_prepare_scripts(nullptr,identity)==INVALID&&identity.empty());
    REQUIRE(h && !dst_matches_prepared(h.get(),std::string(32,0)));
    REQUIRE(dst_prepare_scripts(h.get(),identity)==OK);
    REQUIRE(dst_matches_prepared(h.get(),identity));
    auto wrong=identity;wrong[9]^=1;
    REQUIRE(!dst_matches_prepared(h.get(),wrong));
    REQUIRE(!dst_matches_prepared(nullptr,identity));
    REQUIRE(!dst_matches_prepared(h.get(),{}));
    {
        Handle other(dst_zip_open(file.c_str(),64ull<<20),dst_zip_close);
        REQUIRE(other && !dst_matches_prepared(other.get(),identity));
    }
    REQUIRE(identity.size()==32&&identity==dst_archive_digest(h.get()));
    mz_zip_archive z{};
    REQUIRE(mz_zip_reader_init_mem(&z,source.data(),source.size(),0));
    size_t total=0,files=0,nonempty=0;
    std::vector<std::string> readable;
    for(unsigned i=0;i<mz_zip_reader_get_num_files(&z);++i){
        mz_zip_archive_file_stat st{};REQUIRE(mz_zip_reader_file_stat(&z,i,&st));
        std::string name(st.m_filename);
        if(!st.m_is_directory&&mz_zip_reader_is_file_supported(&z,i))REQUIRE(dst_zip_contains(h.get(),name));
        if(!name.starts_with("scripts/")||!name.ends_with(".lua"))continue;
        std::vector<unsigned char> expected(st.m_uncomp_size+1),actual(expected.size());
        REQUIRE(mz_zip_reader_extract_to_mem(&z,i,expected.data(),st.m_uncomp_size,0));
        size_t size=0;
        REQUIRE(dst_zip_read(h.get(),name.c_str(),actual.data(),actual.size(),&size)==OK);
        REQUIRE(size==st.m_uncomp_size&&expected==actual);
        ++files;total+=size;if(size)++nonempty;
        const char* label=nullptr;unsigned old=0;size_t body=0;
        auto read=[&](unsigned vm){
            return dst_source_view(h.get(),name.c_str(),body,label,vm,old);
        };
        const size_t bom=size>=3&&!std::memcmp(expected.data(),"\xef\xbb\xbf",3)?3:0;
        auto text=read(1);
        if(!size||size==bom||expected[bom]==27||name.find("../")!=name.npos){
            REQUIRE(!text);continue;
        }
        REQUIRE(text&&old==0&&label&&std::string(label)=="@"+name);
        if(full)readable.push_back(name);
        REQUIRE(body==size-bom&&!std::memcmp(text,expected.data()+bom,body));
        const auto padded=name+"garbage";
        REQUIRE(dst_source_view_key(h.get(),std::string_view(padded.data(),name.size()),body,label,1,old)==text&&old==1);
        REQUIRE(read(1)==text&&old==1);
        REQUIRE(read(2)==text&&old==1);
        REQUIRE(read(2)==text&&old==2);
    }
    mz_zip_reader_end(&z);
    ZipStats stats{};
    REQUIRE(dst_zip_stats(h.get(),&stats)==OK&&stats.cached==files&&stats.bytes==total&&!stats.errors);
    REQUIRE(dst_prefetch_scripts(h.get())==OK);
    std::string repeated;
    REQUIRE(dst_prepare_scripts(h.get(),repeated)==OK&&repeated==identity);
    REQUIRE(dst_zip_pooled(h.get())==(files>=8?nonempty:0));
    if(full){
        // Same verified object, no disk reads or registration in the timer.
        // Alternate order to avoid treating the first pass as a control.
        for(unsigned round=0;round<8;++round){
            double us[2]{};
            for(unsigned n=0;n<2;++n){
                auto mode=(round+n)&1u;
                auto begin=std::chrono::steady_clock::now();
                bool ok=mode?dst_matches_prepared(h.get(),identity):dst_archive_digest(h.get())==identity;
                auto end=std::chrono::steady_clock::now();
                REQUIRE(ok);
                us[mode]=std::chrono::duration<double,std::micro>(end-begin).count();
            }
            if(round)std::printf("P10 pinned pass=%u full_us=%.3f pin_us=%.3f\n",round,us[0],us[1]);
        }
        {
            fl8::ScriptRead borrowed;
            const char* label=nullptr;size_t size=0;unsigned previous=0;
            auto bytes=borrowed.get(h.get(),"scripts/dumper.lua",size,label,3,previous);
            REQUIRE(bytes && label && size && !fl8::fold_sources(h.get()).retained);
        }
        // Compare the exact same guard and keys on this verified bundle.
        // Lookup, any allocation, inflate and CRC are included. Parsing,
        // world restore and the one-time fold are outside this timer.
        auto sweep=[&](const char* mode,size_t& digest){
            for(unsigned pass=0;pass<4;++pass){
                auto start=std::chrono::steady_clock::now();
                size_t stamp=0;
                for(auto& path:readable) {
                    fl8::ScriptRead view;
                    unsigned old=0;size_t size=0;const char* label=nullptr;
                    auto s=view.get(h.get(),path,size,label,4+pass,old);
                    if(!s || !label || !size)return false;
                    stamp+=(size*17)+(uint8_t)s[0]+(uint8_t)s[size-1];
                }
                const auto us=std::chrono::duration_cast<std::chrono::microseconds>(
                    std::chrono::steady_clock::now()-start).count();
                if(digest && stamp!=digest)return false;
                digest=stamp;
                if(pass)std::printf("P9 pack lookup mode=%s n=%zu pass=%u us=%lld\n",
                    mode,readable.size(),pass,(long long)us);
            }
            return true;
        };
        size_t digest=0;
        REQUIRE(sweep("hot",digest)&&digest);
        size_t probeSize=0;
        unsigned previous=0;
        const char* filename=nullptr;
        auto hot=dst_source_view(h.get(),"scripts/dumper.lua",probeSize,filename,0,previous);
        MEMORY_BASIC_INFORMATION start{},firstPage{},tail{};
        REQUIRE(hot && VirtualQuery(hot,&start,sizeof(start))==sizeof(start));
        auto folded=fl8::fold_sources(h.get());
        if(total>=(1u<<20)){
            REQUIRE(folded.decommitted && start.State==MEM_COMMIT);
            auto base=static_cast<const unsigned char*>(start.AllocationBase);
            REQUIRE(VirtualQuery(base,&firstPage,sizeof(firstPage))==sizeof(firstPage));
            REQUIRE(firstPage.State==MEM_COMMIT && firstPage.RegionSize>=folded.retained);
            REQUIRE(VirtualQuery(base+firstPage.RegionSize,&tail,sizeof(tail))==sizeof(tail));
            REQUIRE(tail.AllocationBase==base && tail.State==MEM_RESERVE &&
                    tail.RegionSize==folded.decommitted && tail.RegionSize+firstPage.RegionSize>=total);
            std::printf("P13 hot=%zu packed=%llu committed=%zu returned=%llu overlap=0\n",
                         total,folded.retained,(size_t)firstPage.RegionSize,folded.decommitted);
        }
        REQUIRE(sweep("packed",digest));
        REQUIRE(folded.unmapped==source.size() && folded.decoded==total && folded.entries==files &&
                folded.retained && folded.retained<total/2 && !fl8::fold_sources(h.get()).retained);
        REQUIRE(!dst_matches_prepared(h.get(),identity));
        REQUIRE(dst_archive_digest(h.get())==identity && dst_prefetch_scripts(h.get())==BUSY);
        auto data=fl8::resources[fl8::Archive].read();
        REQUIRE(data.live==folded.retained && data.released==total);
        REQUIRE(mz_zip_reader_init_mem(&z,source.data(),source.size(),0));
        size_t checked=0;
        for(unsigned i=0;i<mz_zip_reader_get_num_files(&z);++i) {
            mz_zip_archive_file_stat st{};REQUIRE(mz_zip_reader_file_stat(&z,i,&st));
            std::string name(st.m_filename);
            if(!name.starts_with("scripts/") || !name.ends_with(".lua"))continue;
            REQUIRE(dst_zip_contains(h.get(),name));
            std::vector<unsigned char> expected(st.m_uncomp_size+1);
            REQUIRE(mz_zip_reader_extract_to_mem(&z,i,expected.data(),st.m_uncomp_size,0));
            size_t size=0;const char* label=nullptr;unsigned old=0;
            fl8::ScriptRead a,b;
            auto bytes=a.get(h.get(),name,size,label,17,old);
            auto bom=st.m_uncomp_size>=3&&!std::memcmp(expected.data(),"\xef\xbb\xbf",3)?3u:0u;
            ++checked;
            if(st.m_uncomp_size<=bom || expected[bom]==27){REQUIRE(!bytes);continue;}
            REQUIRE(bytes && size==st.m_uncomp_size-bom && label && std::string(label)=="@"+name);
            auto nested=b.get(h.get(),name,size,label,18,old);
            REQUIRE(nested && old==17 && bytes!=nested && !std::memcmp(bytes,nested,size)
                    && !std::memcmp(bytes,expected.data()+bom,size));
        }
        mz_zip_reader_end(&z);
        REQUIRE(checked==files);
        std::printf("PASS resident verified=%zu decoded=%llu retained=%llu unmapped=%llu nested=ok\n",
                    checked,folded.decoded,folded.retained,folded.unmapped);
        // Preserve the original 765779 check and the verified 768736 bundle.
        REQUIRE((files==4098&&total==51087421&&dst_fast_inflated(h.get())==4095)||
                (files==4120&&total==51595838&&dst_fast_inflated(h.get())==4117));
    }
    std::printf("PASS ZIP compare files=%zu bytes=%zu deflate=%zu\n",files,total,dst_fast_inflated(h.get()));
    return 0;
}
int main(int argc,char** argv){
    if(argc==2)return check(argv[1],true);
    mz_zip_archive z{};
    REQUIRE(mz_zip_writer_init_heap(&z,0,0));
    for(auto [k,s]:{std::pair{"scripts/bom.lua","\xef\xbb\xbfreturn 5"},
        {"scripts/ignored.lua","\xef\xbb\xbf\x1bLua"},{"scripts/../x.lua","return 7"},
        {"scripts/test.lua","return 1234567890"},{"scripts/empty.lua",""}})
        REQUIRE(mz_zip_writer_add_mem(&z,k,s,std::strlen(s),6));
    REQUIRE(mz_zip_writer_add_mem(&z,"images/empty.tex","abc",3,0));
    constexpr char stored[]="return 42002412 -- stored test body";
    REQUIRE(mz_zip_writer_add_mem(&z,"scripts/stored.lua",stored,sizeof(stored)-1,0));
    for(int i=0;i<17;++i){
        auto k="scripts/extra"+std::to_string(i)+".lua";
        REQUIRE(mz_zip_writer_add_mem(&z,k.c_str(),"return 42",9,6));
    }
    void* bytes=nullptr;size_t len=0;
    REQUIRE(mz_zip_writer_finalize_heap_archive(&z,&bytes,&len));
    mz_zip_writer_end(&z);
    auto file=fs::current_path()/"source-views-fixture.zip";
    REQUIRE(!fs::exists(file));
    {std::ofstream out(file,std::ios::binary);out.write((const char*)bytes,len);REQUIRE(out.good());}
    mz_free(bytes);
    auto result=check(file,false);
    REQUIRE(!fl8::resources[fl8::Archive].read().live);
    for(int r=0;r<8;++r){
        Handle h(dst_zip_open(file.c_str(),1u<<20),dst_zip_close);
        REQUIRE(h);
        std::atomic<bool> go{};
        std::atomic<int> failures{};
        std::array<std::jthread,4> readers;
        for(auto& worker:readers)worker=std::jthread([&]{
            while(!go.load())std::this_thread::yield();
            for(int j=0;j<512;j++){
                unsigned char data[16]={};
                size_t n=0;
                if(dst_zip_read(h.get(),"scripts/extra4.lua",data,sizeof(data),&n)!=OK ||
                   n!=9 || std::memcmp(data,"return 42",9))++failures;
                if(j%32==0){
                    ZipStats s{};
                    if(dst_zip_stats(h.get(),&s)!=OK || s.errors)++failures;
                }
            }
        });
        go=true;
        int rc=dst_prefetch_scripts(h.get());
        for(auto& worker:readers)worker.join();
        REQUIRE(rc==OK && failures.load()==0);
        ZipStats s{};
        REQUIRE(dst_zip_stats(h.get(),&s)==OK && s.hits+s.misses==2048 &&
                !s.errors && s.bytes==fl8::resources[fl8::Archive].read().live);
    }
    REQUIRE(!fl8::resources[fl8::Archive].read().live);
    {
        // An initially tiny hot list takes the non-pooled path. Requests
        // over budget remain readable from the archive without new storage.
        Handle h(dst_zip_open(file.c_str(),18),dst_zip_close);
        REQUIRE(h);
        REQUIRE(dst_zip_contains(h.get(),"images/empty.tex"));
        REQUIRE(!dst_zip_contains(h.get(),"images/extra0.lua"));
        size_t one=0;
        REQUIRE(dst_zip_read(h.get(),"scripts\\extra0.lua",nullptr,0,&one)==TOO_SMALL&&one==9);
        const char* first[]={"scripts/extra0.lua","scripts/extra0.lua"};
        const char* more[]={"scripts/extra1.lua","scripts/extra2.lua"};
        REQUIRE(dst_zip_prefetch(h.get(),first,2,1)==OK);
        REQUIRE(dst_zip_prefetch(h.get(),more,2,2)==OK);
        REQUIRE(dst_zip_prefetch(h.get(),more,2,1)==OK);
        ZipStats s{};
        REQUIRE(dst_zip_stats(h.get(),&s)==OK && s.bytes==18 && s.cached==2);
        REQUIRE(dst_zip_pooled(h.get())==0);
        for(auto name:more){
            unsigned char buf[16]{};size_t size=0;
            REQUIRE(dst_zip_read(h.get(),name,buf,sizeof buf,&size)==OK);
            REQUIRE(size==9 && !std::memcmp(buf,"return 42",9));
        }
        REQUIRE(dst_zip_stats(h.get(),&s)==OK && s.bytes==18 && s.hits==1 && s.misses==1);
    }
    {
        // A valid central directory with one altered stored body must never
        // produce a usable identity, even if all other entries succeeded.
        std::ifstream in(file,std::ios::binary);
        std::string bytes((std::istreambuf_iterator<char>(in)),{});
        in.close();
        auto at=bytes.find(stored);
        REQUIRE(at!=bytes.npos);
        bytes[at]^=1;
        {std::ofstream bad(file,std::ios::binary);bad.write(bytes.data(),bytes.size());REQUIRE(bad.good());}
        Handle h(dst_zip_open(file.c_str(),64ull<<20),dst_zip_close);
        std::string token="stale";
        REQUIRE(h&&dst_prepare_scripts(h.get(),token)==BAD_DATA&&token.empty());
        ZipStats s{};
        REQUIRE(dst_zip_stats(h.get(),&s)==OK&&s.errors==1&&s.cached>0);
        REQUIRE(dst_prepare_scripts(h.get(),token)==BAD_DATA&&token.empty());
    }
    REQUIRE(fs::remove(file));
    return result;
}
