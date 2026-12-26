// Optional offline measurement. Only use a private fixture root containing
// data/images/example.tex, mods/Example/{modinfo,modmain}.lua and scripts.zip.
// The same file builds against unmodified V8 and the P1 implementation.
#include "lookup.hpp"
#include "dstfast.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

int dst_prefetch_scripts(ZipCache*);
int dst_prepare_scripts(ZipCache*,std::string&);
std::string dst_archive_digest(ZipCache*);
namespace fs=std::filesystem;
using Clock=std::chrono::steady_clock;
static double ms(Clock::time_point at){
    return std::chrono::duration<double,std::milli>(Clock::now()-at).count();
}
int main(){
    auto root=fs::current_path();
    dst768513::Lookup index;
    index.init(root/"data");
    std::vector<std::string> paths;
    for(unsigned i=0;i<4096;++i)
        paths.push_back("../mods/Example/scripts/components/part"+std::to_string(i)+".lua");
    if(!index.present("images/example.tex")||!index.missing(paths.front(),"Example"))return 1;
    auto t=Clock::now();
    size_t matched=0;
    for(int i=0;i<8;++i)for(auto& path:paths)matched+=index.missing(path,"Example");
    for(int i=0;i<6144;++i)matched+=index.present("images/example.tex");
    double lookup=ms(t);
    if(matched!=38912)return 2;
    t=Clock::now();
    std::unique_ptr<ZipCache,decltype(&dst_zip_close)> zip(
        dst_zip_open((root/"scripts.zip").c_str(),64ull<<20),dst_zip_close);
    if(!zip)return 3;
    double open=ms(t);
    t=Clock::now();
#ifdef FRAMELAB_LEGACY_V8
    const auto identity=dst_archive_digest(zip.get());
    if(identity.size()!=32||dst_prefetch_scripts(zip.get())!=OK)return 4;
#else
    std::string identity;
    if(dst_prepare_scripts(zip.get(),identity)!=OK||identity.size()!=32)return 4;
#endif
    double prefetch=ms(t);
    ZipStats z{};
    if(dst_zip_stats(zip.get(),&z)!=OK||z.errors||!z.cached)return 5;
    std::printf("{\"matches\":%zu,\"lookup_ms\":%.3f,\"open_ms\":%.3f,"
                "\"digest_and_prefetch_ms\":%.3f,\"cached\":%llu,\"bytes\":%llu}\n",
                matched,lookup,open,prefetch,(unsigned long long)z.cached,(unsigned long long)z.bytes);
}
