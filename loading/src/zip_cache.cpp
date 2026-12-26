#include "resources.hpp"
#include "server_sources.hpp"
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
    // slot is owned by the archive slab or by this entry. A reserved slot
    // is not readable until CRC validation and release publication. Slots never change after publication.
    unsigned char* slot=nullptr;
    std::unique_ptr<unsigned char[]> own;
    std::atomic<bool> ready{false};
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
    // A normal deflate-only ZIP needs no per-worker central directory.
    // Keep a private miniz reader on demand for stored or unusual records.
    std::unique_ptr<Reader> other;
    bool extract(Entry& e,unsigned char* out,const Mapping& map){
        if(!ctx||!e.packed){
            if(!other)other=std::make_unique<Reader>(map);
            return other->extract(e.index,out,e.size);
        }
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
// The private preloader is the sole writer. Its decoded script bank is
// much larger than the compressed bytes retained after the VM handoff.
// On Win64 an owned page allocation can surrender its tail before copying
// those bytes from the separate, verified read-only view. Never decommit a
// CRT allocation or a caller-owned/public slot.
struct BankRelease {
    size_t committed=0;
    void operator()(unsigned char* p) const noexcept {
        if(committed)VirtualFree(p,0,MEM_RELEASE);
        else delete[] p;
    }
};
using Bank=std::unique_ptr<unsigned char[],BankRelease>;
size_t page_bytes(size_t n) noexcept {
    SYSTEM_INFO sys{};
    GetSystemInfo(&sys);
    const size_t page=sys.dwPageSize;
    return page && n<=SIZE_MAX-(page-1) ? ((n+page-1)/page)*page : 0;
}
Bank make_bank(size_t size,bool script_batch) noexcept {
    if(script_batch && size>=(1u<<20)){
        const auto pages=page_bytes(size);
        if(pages){
            auto base=static_cast<unsigned char*>(
                VirtualAlloc(nullptr,pages,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
            if(base)return Bank(base,BankRelease{pages});
        }
    }
    return Bank(new(std::nothrow) unsigned char[size]);
}
// The caller must hold the private VM handoff and must have completed ALL
// validation and fallible decoder setup. Failure leaves the hot bank intact.
size_t trim_bank(Bank& bank,size_t keep) noexcept {
    const size_t before=bank.get_deleter().committed;
    if(!before || !keep || !bank)return 0;
    const size_t after=page_bytes(keep);
    if(!after || after>=before ||
       !VirtualFree(bank.get()+after,before-after,MEM_DECOMMIT))return 0;
    bank.get_deleter().committed=after;
    return before-after;
}
}
struct ZipCache {
    Mapping map;
    // Published along with the early archive, never shared between ZipCache
    // instances. Only the original, still-mapped, write-denying handle can
    // reuse the digest that was computed alongside that exact decoded slab.
    BY_HANDLE_FILE_INFORMATION verifiedFile{};
    const void* verifiedView=nullptr;
    std::string verifiedDigest;
    std::unique_ptr<Reader> reader;
    std::mutex prefetch_lock, data_lock, read_lock;
    std::unordered_map<std::string,Entry,NameHash,std::equal_to<>> entries;
    std::vector<Entry*> order;
    std::vector<Entry*> scripts;
    // Borrow the first key's root only while *all* indexed names share it.
    // Keys and nodes remain stable until the read-only archive is closed.
    std::string_view commonRoot;
    Bank slab;
    // Populated only after private handoff to the active VM owner.
    Bank copies;
    std::unique_ptr<Decoder> decoder;
    size_t readers=0;
    size_t pooled=0;
    uint64_t allocated=0;
    ~ZipCache(){fl8::drop(fl8::Archive,allocated);}
    size_t fast=0;
    uint64_t budget=0,used=0,cached=0;
    std::atomic<uint64_t> hits{0}, misses{0},errors{0};
    Entry* find_key(std::string_view name) {
        auto it=entries.find(name);
        return it==entries.end()?nullptr:&it->second;
    }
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
    std::vector<char> text;
    for(mz_uint i=0;i<count;++i) {
        mz_zip_archive_file_stat s{};
        if(!mz_zip_reader_file_stat(&z,i,&s))return nullptr;
        if(s.m_is_directory || !mz_zip_reader_is_file_supported(&z,i))continue;
        auto len=mz_zip_reader_get_filename(&z,i,nullptr,0);
        if(!len) return nullptr;
        text.resize(len);
        if(mz_zip_reader_get_filename(&z,i,text.data(),len)!=len ||
           std::strlen(text.data())+1!=len) return nullptr;
        auto [it,ok]=c->entries.try_emplace(key(text.data()));
        if(!ok)return nullptr; // reject ambiguous paths
        auto& e=it->second;
        e.index=i;e.size=size_t(s.m_uncomp_size);
        if(c->budget)index_deflate(e,c->map,s,text.data());
        const auto& name=it->first;
        if(c->order.empty()){
            const auto slash=name.find('/');
            if(slash!=name.npos)c->commonRoot=std::string_view(name).substr(0,slash+1);
        }else if(!c->commonRoot.empty()&&!name.starts_with(c->commonRoot))c->commonRoot={};
        if(name.starts_with("scripts/")&&name.ends_with(".lua")){
            if(dst768513::data_key(name)==name)e.label="@"+name;
            c->scripts.push_back(&e);
        }
        c->order.push_back(&e);
    }
    return c.release();
} catch(...) {return nullptr;}

DST_EXPORT void dst_zip_close(ZipCache* c){delete c;}

// This helper accepts an already validated, slash-normalized key. Never
// filter the public C entry point, which also permits backslash aliases.
bool dst_zip_contains(const ZipCache* c,std::string_view name) noexcept{
    return c&&name.starts_with(c->commonRoot)&&c->entries.find(name)!=c->entries.end();
}
std::string dst_archive_digest(ZipCache* zip);
static int prefetch(ZipCache* c,const char* const* names,size_t count,unsigned threads,
                    bool scriptsOnly,std::string* identity=nullptr) try {
    if(!c || (!names && count))return INVALID;
    std::unique_lock serial(c->prefetch_lock,std::try_to_lock);
    if(!serial.owns_lock() || c->copies)return BUSY;
    // Archive-order lists are unique by construction. Only arbitrary public
    // requests need a second name lookup and duplicate suppression.
    const auto& ordered=scriptsOnly?c->scripts:c->order;
    std::vector<Entry*> jobs;
    jobs.reserve(names?std::min(count,c->order.size()):ordered.size());
    std::vector<bool> seen(names?mz_zip_reader_get_num_files(&c->reader->z):0);
    auto left=c->budget-c->allocated;
    auto add=[&](Entry* e) {
        if(!e || (names&&seen[e->index]) || e->ready || (!e->slot && e->size>left))return;
        if(names)seen[e->index]=true;
        if(!e->slot)left-=e->size;
        jobs.push_back(e);
    };
    if(names) {
        for(size_t i=0;i<count;++i) {
            if(!names[i]) return INVALID;
            add(c->find(names[i]));
        }
    } else for(auto* e:ordered)add(e);
    if(jobs.empty()){
        if(identity){*identity=dst_archive_digest(c);if(identity->empty())return FAILURE;}
        return OK;
    }
    // Reserve one non-moving batch in archive order. Failed records keep
    // their original charge and slot for a retry, never a second copy.
    // If allocation fails, continue with the small individual allocations.
    if(!c->allocated && jobs.size()>=8 && left<c->budget){
        const auto bytes=size_t(c->budget-left);
        c->slab=make_bank(bytes,scriptsOnly);
        if(c->slab){
            fl8::add(fl8::Archive,bytes);
            for(auto* e:jobs)if(e->size){
                e->slot=c->slab.get()+c->allocated;
                c->allocated+=e->size;
                ++c->pooled;
            }
        }
    }
    if(!threads)threads=std::thread::hardware_concurrency();
    threads=unsigned(std::min<size_t>(jobs.size(),std::clamp(threads,1u,16u)));
    // Publish immutable slots individually. Aggregate only statistics and
    // separately owned payload charges. Flush the tail even on exceptions.
    struct Publication {
        ZipCache* c;
        size_t extra=0,decoded=0,count=0,fast=0;
        void commit() noexcept {
            if(!count)return;
            if(extra)fl8::add(fl8::Archive,extra);
            std::lock_guard lock(c->data_lock);
            c->allocated+=extra;c->fast+=fast;c->used+=decoded;c->cached+=count;
            count=extra=decoded=fast=0;
        }
        ~Publication(){commit();}
    };
    std::atomic<size_t> next{0};
    std::atomic<bool> failed{false};
    auto run=[&](bool owner){
        try {
            dst768513::work::Lease lane(dst768513::work::Kind::Scripts);
            // Use one of the configured script lanes for the full identity
            // check, then let it help the remaining decode jobs. No nested
            // lease, no extra worker. Only the caller writes the digest.
            if(owner&&identity){
                *identity=dst_archive_digest(c);
                if(identity->empty()){failed=true;return;}
            }
            Decoder decoder;
            Publication batch{c};
            for(;;) {
                const size_t j=next.fetch_add(1);
                if(j>=jobs.size())break;
                auto* e=jobs[j];
                std::unique_ptr<unsigned char[]> single;
                if(!e->slot && e->size)single.reset(new unsigned char[e->size]);
                unsigned char dummy=0;
                auto* target=e->slot?e->slot:single?single.get():&dummy;
                if(!decoder.extract(*e,target,c->map)) {
                    ++c->errors;failed=true;continue;
                }
                if(single){
                    e->own=std::move(single);
                    e->slot=e->own.get();
                    batch.extra+=e->size;
                }
                e->bom=e->size>=3&&!std::memcmp(e->slot,"\xef\xbb\xbf",3)?3:0;
                if(decoder.ctx&&e->packed)++batch.fast;
                batch.decoded+=e->size;
                e->ready.store(true,std::memory_order_release);
                if(++batch.count==32)batch.commit();
            }
        } catch(...) {++c->errors;failed=true;}
    };
    {
        std::vector<std::jthread> workers;
        for(unsigned i=1;i<threads;++i)workers.emplace_back(run,false);
        run(true);
    } // join before reporting the result
    return failed?BAD_DATA:OK;
} catch(...) {return FAILURE;}

DST_EXPORT int dst_zip_prefetch(ZipCache* c,const char* const* names,size_t count,unsigned threads){
    return prefetch(c,names,count,threads,false);
}

DST_EXPORT int dst_zip_read(ZipCache* c,const char* name,void* dst,size_t cap,size_t* needed) try {
    if(!c||!name||!needed)return INVALID;
    *needed=0;
    auto* e=c->find(name);
    if(!e)return NOT_FOUND;
    *needed=e->size;
    if(!dst || cap<e->size)return TOO_SMALL;
    // Reading a published slot never takes the writer's lock or holds a
    // lock over a possibly large copy. Lifetime is bounded by the archive.
    if(e->ready.load(std::memory_order_acquire)) {
        if(e->size)std::memcpy(dst,e->slot,e->size);
        ++c->hits;
        return OK;
    }
    ++c->misses;
    std::lock_guard lock(c->read_lock);
    if(!c->reader){
        // Only the owner can reach a compacted bank. Its file handle
        // remains valid for a rare raw request outside the Lua bank.
        Mapping view;
        view.size=c->map.size;
        view.data=MapViewOfFile(c->map.mapping,FILE_MAP_READ,0,0,0);
        if(!view.data)return FAILURE;
        Reader source(view);
        if(source.extract(e->index,dst,e->size))return OK;
    } else if(c->reader->extract(e->index,dst,e->size))return OK;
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
    return reinterpret_cast<const char*>(e->slot);
}
// Borrowed for the process-local, immutable scripts.zip only. The caller
// owns the archive and must not publish this view before workers finish.
static const char* source_bytes(ZipCache* zip,Entry* e,size_t& size,const char*& label,unsigned vm,unsigned& previous){
    if(!e||!e->ready||e->label.empty()||e->size<=e->bom||e->size>(16u<<20)||
       e->slot[e->bom]==27)return nullptr;
    previous=e->lastVm;e->lastVm=vm;
    label=e->label.c_str();size=e->size-e->bom;++zip->hits;
    return reinterpret_cast<const char*>(e->slot+e->bom);
}
const char* dst_source_view(ZipCache* zip,const char* name,size_t& size,const char*& label,unsigned vm,unsigned& previous){
    return source_bytes(zip,zip&&name?zip->find(name):nullptr,size,label,vm,previous);
}
// The Lua entry has already validated and normalized this bounded key.
const char* dst_source_view_key(ZipCache* zip,std::string_view key,size_t& size,const char*& label,unsigned vm,unsigned& previous){
    return source_bytes(zip,zip?zip->find_key(key):nullptr,size,label,vm,previous);
}

// A detached view for a later identity check. The original read-only file
// and section handles keep the bundle stable without keeping 55 MiB resident.
struct ScopedZipView {
    const void* ptr;
    explicit ScopedZipView(HANDLE mapping):ptr(MapViewOfFile(mapping,FILE_MAP_READ,0,0,0)){}
    ~ScopedZipView(){if(ptr)UnmapViewOfFile(ptr);}
};
static bool inflate_resident(ZipCache* c,Entry& e,unsigned char* dst) {
    if(!e.size)return true;
    if(!e.packed || !c->decoder || !c->decoder->ctx)return false;
    return c->decoder->extract(e,dst,c->map);
}
namespace fl8 {
Folded fold_sources(ZipCache* c) noexcept try {
    if(!c || c->copies || c->readers || !c->slab || !c->allocated || c->scripts.empty()
       || c->scripts.size()!=c->cached || !c->map.data || !c->reader)return {};
    std::unique_lock serial(c->prefetch_lock,std::try_to_lock);
    if(!serial.owns_lock())return {};
    // The common stock archive contains plain deflate payloads plus a few
    // empty Lua files. Leave stored, ambiguous, incomplete and mixed packs hot.
    size_t total=0,decoded=0;
    for(auto e:c->scripts) {
        if(!e->ready.load(std::memory_order_acquire))return {};
        if(!e->size)continue;
        if(!e->packed || !e->length || e->length>c->allocated-total || e->own ||
           !e->slot || e->slot!=c->slab.get()+decoded)return {};
        total+=e->length;decoded+=e->size;
    }
    if(!total || decoded!=c->allocated || total>decoded/2)return {};
    auto decoder=std::make_unique<Decoder>();
    if(!decoder->ctx)return {};
    // No owner or borrowed reader may see the transition. If we cannot
    // give back whole pages, use the original allocate-then-copy path.
    const auto returned=trim_bank(c->slab,total);
    Bank packed=returned?std::move(c->slab):make_bank(total,false);
    if(!packed)return {};
    // Every source is in c->map, never in the now-retired decoded bank.
    size_t offset=0;
    for(auto e:c->scripts)if(e->size) {
        std::memcpy(packed.get()+offset,e->packed,e->length);
        offset+=e->length;
    }
    // From here on the owner has no outstanding views. Nothing can throw.
    const uint64_t mapped=c->map.size;
    c->reader.reset();
    const bool dropped=UnmapViewOfFile(c->map.data)!=0;
    if(dropped)c->map.data=nullptr;
    for(auto e:c->order){
        e->packed=nullptr;
        e->slot=nullptr;
        e->ready.store(false,std::memory_order_relaxed);
    }
    offset=0;
    for(auto e:c->scripts)if(e->size){
        e->packed=packed.get()+offset;
        offset+=e->length;
    }
    c->decoder=std::move(decoder);
    c->copies=std::move(packed);
    c->slab.reset();
    c->allocated=total;
    c->pooled=0;
    c->used=total;
    fl8::resources[fl8::Archive].replace(decoded,total);
    return {dropped?mapped:0,decoded,total,c->scripts.size(),returned};
} catch(...) {return {};}

ScriptRead::~ScriptRead(){if(owner)--owner->readers;}
const char* ScriptRead::get(ZipCache* c,std::string_view path,size_t& size,
                            const char*& label,unsigned vm,unsigned& previous){
    if(!c || owner)return nullptr;
    auto e=c->find_key(path);
    if(!e)return nullptr;
    ++c->readers;
    owner=c;
    if(!c->copies)return source_bytes(c,e,size,label,vm,previous);
    if(e->label.empty()||e->size<=e->bom||e->size>(16u<<20))return nullptr;
    // Each invocation owns its output through loadbuffer, including recursive
    // script loads. The decoder runs synchronously, without a Lua callback.
    copy=std::make_unique_for_overwrite<unsigned char[]>(e->size);
    if(!inflate_resident(c,*e,copy.get())){++c->errors;return nullptr;}
    if(copy[e->bom]==27)return nullptr;
    previous=e->lastVm;e->lastVm=vm;
    label=e->label.c_str();size=e->size-e->bom;++c->hits;
    return reinterpret_cast<const char*>(copy.get()+e->bom);
}
}
size_t dst_fast_inflated(const ZipCache* zip){return zip?zip->fast:0;}
std::string dst_archive_digest(ZipCache* zip){
    if(!zip)return {};
    if(!zip->map.data){
        if(!zip->copies || !zip->map.mapping)return {};
        ScopedZipView view(zip->map.mapping);
        if(!view.ptr)return {};
        return dst768513::ram::digest({static_cast<const char*>(view.ptr),zip->map.size});
    }
    return dst768513::ram::digest({static_cast<const char*>(zip->map.data),zip->map.size});
}
static int script_batch(ZipCache* zip,std::string* identity)try{
    if(!zip)return INVALID;
    // Use archive order to minimize page churn, even on a cold file.
    const auto& files=zip->scripts;
    if(files.empty())return NOT_FOUND;
    const auto threads=std::clamp(dst768513::setting("DSTFAST_WORKERS",3,8),1u,8u);
    return prefetch(zip,nullptr,0,std::min(threads,dst768513::work::budget().limit),true,identity);
}catch(...){return FAILURE;}

int dst_prefetch_scripts(ZipCache* zip){return script_batch(zip,nullptr);}
int dst_prepare_scripts(ZipCache* zip,std::string& identity){
    identity.clear();
    // This is the private producer entry, before single-owner handoff.
    BY_HANDLE_FILE_INFORMATION info{};
    const bool pin=zip && !zip->copies && zip->map.data &&
        GetFileInformationByHandle(zip->map.file,&info);
    std::string verified;
    const int rc=script_batch(zip,&verified);
    if(rc==OK){
        identity=std::move(verified);
        if(pin && identity.size()==32){
            zip->verifiedDigest=identity;
            zip->verifiedFile=info;
            zip->verifiedView=zip->map.data;
        }
    }
    return rc;
}
bool dst_matches_prepared(const ZipCache* zip,std::string_view expected) noexcept {
    if(!zip || zip->copies || !zip->map.data || !zip->map.mapping ||
       zip->map.data!=zip->verifiedView || expected.size()!=32 ||
       zip->verifiedDigest!=expected)return false;
    BY_HANDLE_FILE_INFORMATION b{};
    if(!GetFileInformationByHandle(zip->map.file,&b))return false;
    const auto& a=zip->verifiedFile;
    return a.dwVolumeSerialNumber==b.dwVolumeSerialNumber &&
        a.nFileIndexHigh==b.nFileIndexHigh && a.nFileIndexLow==b.nFileIndexLow &&
        a.nFileSizeHigh==b.nFileSizeHigh && a.nFileSizeLow==b.nFileSizeLow &&
        CompareFileTime(&a.ftLastWriteTime,&b.ftLastWriteTime)==0;
}
size_t dst_zip_pooled(const ZipCache* zip){return zip?zip->pooled:0;}
