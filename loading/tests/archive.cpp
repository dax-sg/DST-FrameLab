// Independent reference decode. Only read ordinary local fixture files.
#include "dstfast.hpp"
#include "miniz.h"
#include <cstdio>
#include <string>
#include <vector>
#include <filesystem>
#include <fstream>
#include <memory>
#include <algorithm>
#include <cstring>
const char* dst_source_view(ZipCache*,const char*,size_t&,const char*&,unsigned,unsigned&);
int dst_prefetch_scripts(ZipCache*);
size_t dst_fast_inflated(const ZipCache*);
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
    REQUIRE(h&&dst_prefetch_scripts(h.get())==OK);
    mz_zip_archive z{};
    REQUIRE(mz_zip_reader_init_mem(&z,source.data(),source.size(),0));
    size_t total=0,files=0;
    for(unsigned i=0;i<mz_zip_reader_get_num_files(&z);++i){
        mz_zip_archive_file_stat st{};REQUIRE(mz_zip_reader_file_stat(&z,i,&st));
        std::string name(st.m_filename);
        if(!name.starts_with("scripts/")||!name.ends_with(".lua"))continue;
        std::vector<unsigned char> expected(st.m_uncomp_size+1),actual(expected.size());
        REQUIRE(mz_zip_reader_extract_to_mem(&z,i,expected.data(),st.m_uncomp_size,0));
        size_t size=0;
        REQUIRE(dst_zip_read(h.get(),name.c_str(),actual.data(),actual.size(),&size)==OK);
        REQUIRE(size==st.m_uncomp_size&&expected==actual);
        ++files;total+=size;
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
        REQUIRE(body==size-bom&&!std::memcmp(text,expected.data()+bom,body));
        REQUIRE(read(1)==text&&old==1);
        REQUIRE(read(2)==text&&old==1);
        REQUIRE(read(2)==text&&old==2);
    }
    mz_zip_reader_end(&z);
    ZipStats stats{};
    REQUIRE(dst_zip_stats(h.get(),&stats)==OK&&stats.cached==files&&stats.bytes==total&&!stats.errors);
    if(full)REQUIRE(files==4098&&total==51087421&&dst_fast_inflated(h.get())==4095);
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
    void* bytes=nullptr;size_t len=0;
    REQUIRE(mz_zip_writer_finalize_heap_archive(&z,&bytes,&len));
    mz_zip_writer_end(&z);
    auto file=fs::current_path()/"source-views-fixture.zip";
    REQUIRE(!fs::exists(file));
    {std::ofstream out(file,std::ios::binary);out.write((const char*)bytes,len);REQUIRE(out.good());}
    mz_free(bytes);
    auto result=check(file,false);
    REQUIRE(fs::remove(file));
    return result;
}
