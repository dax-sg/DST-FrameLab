#include "work_budget.hpp"
// loadprof.dll · read-only resource bundles. The host can pass a hot list
// instead of preloading the entire archive. No file extraction to disk.
#include "dstfast.hpp"
#include "ram_store.hpp"
#include "options.hpp"
#include "lookup_path.hpp"
#include "miniz.h"
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cstring>
#include <unordered_map>
#include <string_view>
#include <libdeflate.h>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
namespace {
struct Mapping {
    HANDLE file=INVALID_HANDLE_VALUE, mapping=nullptr;
    const void* data=nullptr;
    size_t size=0;
    bool open(const wchar_t* path) {
        file=CreateFileW(dst768513::win_path(path).c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                         FILE_ATTRIBUTE_NORMAL,nullptr);
        LARGE_INTEGER s{};
        if(file==INVALID_HANDLE_VALUE || !GetFileSizeEx(file,&s) || s.QuadPart<22) return false;
        size=static_cast<size_t>(s.QuadPart);
        mapping=CreateFileMappingW(file,nullptr,PAGE_READONLY,0,0,nullptr);
        if(mapping) data=MapViewOfFile(mapping,FILE_MAP_READ,0,0,0);
        return data!=nullptr;
    }
    ~Mapping(){
        if(data) UnmapViewOfFile(data);
        if(mapping) CloseHandle(mapping);
        if(file!=INVALID_HANDLE_VALUE) CloseHandle(file);
    }
};
struct Reader {
    mz_zip_archive z{};
    Reader(const Mapping& m) {
        if(!mz_zip_reader_init_mem(&z,m.data,m.size,MZ_ZIP_FLAG_DO_NOT_SORT_CENTRAL_DIRECTORY))
            throw std::runtime_error("invalid ZIP");
    }
    Reader(const Reader&)=delete;
    ~Reader(){mz_zip_reader_end(&z);}
    bool extract(mz_uint i,void* buf,size_t size) {
        return mz_zip_reader_extract_to_mem(&z,i,buf,size,0)!=0;
    }
};
struct Entry {
    mz_uint index;
    size_t size;
    std::vector<unsigned char> bytes;
    bool ready=false;
    const unsigned char* packed=nullptr;
    size_t length=0;
    uint32_t crc=0;
    std::string label;
    size_t bom=0;
    unsigned lastVm=0; // owner-only, after publication
};
// Eligible only for ordinary deflate records. Miniz remains authoritative
// for other layouts, including descriptors, ZIP64 and stored members.
void index_deflate(Entry& e,const Mapping& m,const mz_zip_archive_file_stat& s,
                   std::string_view original){
    if(s.m_method!=8||s.m_bit_flag||s.m_is_encrypted||!s.m_comp_size||!e.size||
       s.m_local_header_ofs>m.size||m.size-s.m_local_header_ofs<30)return;
    const auto p=static_cast<const unsigned char*>(m.data)+s.m_local_header_ofs;
    auto le16=[](const unsigned char* q){return unsigned(q[0])|(unsigned(q[1])<<8);};
    auto le32=[&](const unsigned char* q){return le16(q)|(le16(q+2)<<16);};
    if(le32(p)!=0x04034b50||le16(p+6)||le16(p+8)!=8||le32(p+14)!=s.m_crc32||
       le32(p+18)!=s.m_comp_size||le32(p+22)!=s.m_uncomp_size||le16(p+26)!=original.size())return;
    const size_t start=s.m_local_header_ofs+30+le16(p+26)+le16(p+28);
    if(start>m.size||s.m_comp_size>m.size-start||std::memcmp(p+30,original.data(),original.size()))return;
    e.packed=static_cast<const unsigned char*>(m.data)+start;
    e.length=s.m_comp_size;e.crc=s.m_crc32;
}
struct Decoder {
    libdeflate_decompressor* ctx=libdeflate_alloc_decompressor();
    ~Decoder(){libdeflate_free_decompressor(ctx);}
    bool extract(Entry& e,unsigned char* out,Reader& other)const{
        if(!ctx||!e.packed)return other.extract(e.index,out,e.size);
        size_t consumed=0,produced=0;
        return libdeflate_deflate_decompress_ex(ctx,e.packed,e.length,out,e.size,&consumed,&produced)==
                LIBDEFLATE_SUCCESS&&consumed==e.length&&produced==e.size&&libdeflate_crc32(0,out,e.size)==e.crc;
    }
};
struct NameHash {
    using is_transparent=void;
    size_t operator()(std::string_view k)const noexcept{return std::hash<std::string_view>{}(k);}
};
std::string key(const char* name) {
    std::string k(name);
    std::replace(k.begin(),k.end(),'\\','/');
    return k;
}
}
struct ZipCache {
    Mapping map;
    std::unique_ptr<Reader> reader;
    std::mutex prefetch_lock, data_lock, read_lock;
    std::unordered_map<std::string,Entry,NameHash,std::equal_to<>> entries;
    std::vector<Entry*> order;
    std::vector<const char*> scripts;
    size_t fast=0;
    uint64_t budget=0,used=0,cached=0;
    std::atomic<uint64_t> hits{0}, misses{0},errors{0};
    Entry* find(const char* name) {
        auto pos=std::strchr(name,'\\')?entries.find(key(name)):entries.find(std::string_view(name));
        return pos==entries.end()?nullptr:&pos->second;
    }
};
DST_EXPORT ZipCache* dst_zip_open(const wchar_t* path,uint64_t limit) try {
    if(!path || !*path) return nullptr;
    auto c=std::make_unique<ZipCache>();
    c->budget=std::min<uint64_t>(limit,256ull<<20);
    if(!c->map.open(path))return nullptr;
    c->reader=std::make_unique<Reader>(c->map);
    auto& z=c->reader->z;
    const auto count=mz_zip_reader_get_num_files(&z);
    c->entries.reserve(count);c->order.reserve(count);
    for(mz_uint i=0;i<count;++i) {
        mz_zip_archive_file_stat s{};
        if(!mz_zip_reader_file_stat(&z,i,&s))return nullptr;
        if(s.m_is_directory || !mz_zip_reader_is_file_supported(&z,i))continue;
        auto len=mz_zip_reader_get_filename(&z,i,nullptr,0);
        if(!len) return nullptr;
        std::vector<char> text(len);
        if(mz_zip_reader_get_filename(&z,i,text.data(),len)!=len ||
           std::strlen(text.data())+1!=len) return nullptr;
        auto [it,ok]=c->entries.try_emplace(key(text.data()));
        if(!ok)return nullptr; // reject ambiguous paths
        auto& e=it->second;
        e.index=i;e.size=size_t(s.m_uncomp_size);
        if(c->budget)index_deflate(e,c->map,s,text.data());
        const auto& name=it->first;
        if(name.starts_with("scripts/")&&name.ends_with(".lua")){
            if(dst768513::data_key(name)==name)e.label="@"+name;
            c->scripts.push_back(name.c_str()); // node keys never change
        }
        c->order.push_back(&e);
    }
    return c.release();
} catch(...) {return nullptr;}

DST_EXPORT void dst_zip_close(ZipCache* c){delete c;}

DST_EXPORT int dst_zip_prefetch(ZipCache* c,const char* const* names,size_t count,unsigned threads) try {
    if(!c || (!names && count))return INVALID;
    std::unique_lock serial(c->prefetch_lock,std::try_to_lock);
    if(!serial.owns_lock())return BUSY;
    // Reserve the budget before launching workers. Each worker has an independent
    // miniz reader and publishes complete CRC-checked entries only.
    std::vector<Entry*> jobs;
    std::vector<bool> seen(mz_zip_reader_get_num_files(&c->reader->z));
    auto left=c->budget-c->used;
    auto add=[&](Entry* e) {
        if(!e || seen[e->index] || e->ready || e->size>left)return;
        seen[e->index]=true;
        left-=e->size;
        jobs.push_back(e);
    };
    if(names) {
        for(size_t i=0;i<count;++i) {
            if(!names[i]) return INVALID;
            add(c->find(names[i]));
        }
    } else for(auto* e:c->order)add(e);
    if(jobs.empty())return OK;
    if(!threads)threads=std::thread::hardware_concurrency();
    threads=unsigned(std::min<size_t>(jobs.size(),std::clamp(threads,1u,16u)));
    std::atomic<size_t> next{0};
    std::atomic<bool> failed{false};
    auto run=[&](){
        try {
            dst768513::work::Lease lane;
            Reader r(c->map);
            Decoder decoder;
            for(;;) {
                const size_t j=next.fetch_add(1);
                if(j>=jobs.size())break;
                auto* e=jobs[j];
                std::vector<unsigned char> tmp(e->size);
                unsigned char dummy=0;
                if(!decoder.extract(*e,e->size?tmp.data():&dummy,r)) {
                    ++c->errors;failed=true;continue;
                }
                std::lock_guard lock(c->data_lock);
                tmp.swap(e->bytes);
                e->bom=e->size>=3&&!std::memcmp(e->bytes.data(),"\xef\xbb\xbf",3)?3:0;
                if(decoder.ctx&&e->packed)++c->fast;
                e->ready=true;
                c->used+=e->size;
                ++c->cached;
            }
        } catch(...) {++c->errors;failed=true;}
    };
    {
        std::vector<std::jthread> workers;
        for(unsigned i=1;i<threads;++i)workers.emplace_back(run);
        run();
    } // join before reporting the result
    return failed?BAD_DATA:OK;
} catch(...) {return FAILURE;}

DST_EXPORT int dst_zip_read(ZipCache* c,const char* name,void* dst,size_t cap,size_t* needed) try {
    if(!c||!name||!needed)return INVALID;
    *needed=0;
    auto* e=c->find(name);
    if(!e)return NOT_FOUND;
    *needed=e->size;
    if(!dst || cap<e->size)return TOO_SMALL;
    {
        std::lock_guard lock(c->data_lock);
        if(e->ready) {
            if(e->size)std::memcpy(dst,e->bytes.data(),e->size);
            ++c->hits;
            return OK;
        }
    }
    ++c->misses;
    std::lock_guard lock(c->read_lock);
    if(c->reader->extract(e->index,dst,e->size))return OK;
    ++c->errors;
    return BAD_DATA;
} catch(...) {return FAILURE;}

DST_EXPORT int dst_zip_stats(ZipCache* c,ZipStats* result) try {
    if(!c||!result)return INVALID;
    std::lock_guard lock(c->data_lock);
    *result={c->entries.size(),c->cached,c->used,c->hits.load(),c->misses.load(),c->errors.load()};
    return OK;
} catch(...) {return FAILURE;}
// Scripts are immutable after the preload workers have joined. The bundle
// remains mapped until the client exits. Return views only for ready entries.
const char* dst_script_view(ZipCache* zip,const char* name,size_t* size){
    if(!zip||!name||!size)return nullptr;
    const auto e=zip->find(name);
    if(!e||!e->ready||!e->size)return nullptr;
    *size=e->size;++zip->hits;
    return reinterpret_cast<const char*>(e->bytes.data());
}
// Borrowed for the process-local, immutable scripts.zip only. The caller
// owns the archive and must not publish this view before workers finish.
const char* dst_source_view(ZipCache* zip,const char* name,size_t& size,const char*& label,unsigned vm,unsigned& previous){
    const auto e=zip?zip->find(name):nullptr;
    if(!e||!e->ready||e->label.empty()||e->size<=e->bom||e->size>(16u<<20)||
       e->bytes[e->bom]==27)return nullptr;
    previous=e->lastVm;e->lastVm=vm;
    label=e->label.c_str();size=e->size-e->bom;++zip->hits;
    return reinterpret_cast<const char*>(e->bytes.data()+e->bom);
}
size_t dst_fast_inflated(const ZipCache* zip){return zip?zip->fast:0;}
std::string dst_archive_digest(ZipCache* zip){
    if(!zip||!zip->map.data)return {};
    return dst768513::ram::digest({static_cast<const char*>(zip->map.data),zip->map.size});
}
int dst_prefetch_scripts(ZipCache* zip)try{
    if(!zip)return INVALID;
    // Use archive order to minimize page churn, even on a cold file.
    const auto& files=zip->scripts;
    if(files.empty())return NOT_FOUND;
    return dst_zip_prefetch(zip,files.data(),files.size(),std::clamp(dst768513::setting("DSTFAST_WORKERS",3,8),1u,8u));
}catch(...){return FAILURE;}
