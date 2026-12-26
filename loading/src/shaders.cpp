#include "resources.hpp"
// In-memory cache of ANGLE shaders with optional session sharing.
// Reuse requires exact source, flags, target, entry point and compiler identity.
#include "stream.hpp"
#include "ram_store.hpp"
#include <windows.h>
#include <d3dcompiler.h>
#include <bcrypt.h>
#include "session.hpp"
#include <algorithm>
#include <string_view>
#include <MinHook.h>
#include <atomic>
#include <cstring>
#include <mutex>
#include <unordered_map>
#include <vector>
#include <memory>
#include "shader_inputs.hpp"
#include "diagnostics.hpp"
namespace dst768513 {
namespace {
using Blob=ID3DBlob;
decltype(&D3DCompile) compileGame=nullptr;
decltype(&D3DCreateBlob) makeBlob=nullptr;
std::mutex shaderMutex,viewMutex;
using Data=std::vector<unsigned char>;
struct Record {
    Data code,warning;
    effects::History history;
    size_t cost{};
};
std::unordered_map<std::string,std::shared_ptr<const Record>> shaders;
std::atomic<uint64_t> macroHits{},dependencyHits{},warningHits{},revisions{};
std::atomic<uint64_t> hits{0},stores{0},passed{0},bytes{0};
constexpr size_t budget=16u<<20;
uint32_t compilerStamp=0;
Log trace=nullptr;
std::atomic<uint64_t> sharedHits{0},denied{0},published{0};
using Hash=std::array<unsigned char,32>;
bool digest(const void* data,size_t n,Hash& out){
    if(n>UINT32_MAX)return false;
    auto p=const_cast<unsigned char*>(static_cast<const unsigned char*>(data));
    return BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,p,ULONG(n),out.data(),ULONG(out.size()))==0;
}
bool allowed(const Hash& key,const Data& code,bool show){
    static constexpr std::string_view known[]={
#include "shader_hashes.inc"
        ""
    };
    Data joined(key.begin(),key.end());
    joined.insert(joined.end(),code.begin(),code.end());
    Hash h{};
    if(!digest(joined.data(),joined.size(),h))return false;
    char hex[65]={};
    for(size_t i=0;i<h.size();++i){
        constexpr char digits[]="0123456789abcdef";
        hex[2*i]=digits[h[i]>>4];hex[2*i+1]=digits[h[i]&15];
    }
    if(show&&trace)trace("verified local shader digest %s",hex);
    return std::binary_search(std::begin(known),std::end(known)-1,std::string_view(hex));
}
// The private session verifies a keyed digest before returning a copy.
// The public 4 MiB view additionally requires a build-pinned digest.
bool recall(const std::string& key,Data& blob){
    auto shared=ram::fetch(ram::Type::shader,ram::key(ram::Type::shader,{key}));
    if(!shared.empty()){
        blob.assign(shared.begin(),shared.end());
        return true;
    }
    auto* view=memory.data;
    if(!view)return false;
    Hash id{};
    if(!digest(key.data(),key.size(),id))return false;
    std::unique_lock viewLock(viewMutex);
    auto n=std::min<size_t>(view->blobs,std::size(view->records));
    for(size_t i=0;i<n;++i){
        auto& record=view->records[i];
        if(std::memcmp(record.key,id.data(),32))continue;
        const size_t size=record.length;
        if(!size||size>sizeof(record.bytes))break;
        blob.assign(record.bytes,record.bytes+size);
        viewLock.unlock();
        if(allowed(id,blob,false))return true;
        ++denied;break;
    }
    return false;
}
void publish(const std::string& key,const Data& blob){
    if(!blob.empty() && blob.size()<=budget)
        ram::put(ram::Type::shader,ram::key(ram::Type::shader,{key}),
                 {reinterpret_cast<const char*>(blob.data()),blob.size()});
    auto* view=memory.data;
    if(!view||blob.empty()||blob.size()>sizeof(ShaderRecord::bytes))return;
    Hash id{};
    if(!digest(key.data(),key.size(),id)||!allowed(id,blob,true))return;
    std::lock_guard viewLock(viewMutex);
    size_t n=view->blobs;
    if(n>std::size(view->records))n=0;
    size_t i=0;
    while(i<n&&std::memcmp(view->records[i].key,id.data(),32))++i;
    if(i==std::size(view->records))return;
    auto& r=view->records[i];
    std::memcpy(r.key,id.data(),32);
    std::memcpy(r.bytes,blob.data(),blob.size());
    r.length=uint32_t(blob.size());if(i==n)view->blobs=uint32_t(n+1);
    ++published;
}
std::string makekey(LPCVOID text,SIZE_T n,LPCSTR name,LPCSTR fn,LPCSTR profile,UINT a,UINT b){
    std::string key;
    auto word=[&](auto x){key.append(reinterpret_cast<const char*>(&x),sizeof x);};
    word(compilerStamp);word(a);word(b);word(n);
    key.append(static_cast<const char*>(text),n);
    for(auto s:{name,fn,profile}){
        const size_t len=s?std::strlen(s):SIZE_MAX;
        word(len);if(s)key.append(s,len);
    }
    return key;
}
Data copyCode(Blob* blob){
    if(!blob||!blob->GetBufferSize()||blob->GetBufferSize()>budget)return {};
    auto p=static_cast<const unsigned char*>(blob->GetBufferPointer());
    return Data(p,p+blob->GetBufferSize());
}
Blob* materialize(const Data& value){
    Blob* blob=nullptr;
    if(value.empty()||FAILED(makeBlob(value.size(),&blob))||!blob)return nullptr;
    std::memcpy(blob->GetBufferPointer(),value.data(),value.size());
    return blob;
}
std::shared_ptr<const Record> lookup(const std::string& key,bool localOnly){
    {
        std::lock_guard lock(shaderMutex);
        auto i=shaders.find(key);
        if(i!=shaders.end())return i->second;
        if(localOnly||shaders.size()>=1024)return {};
    }
    // Session lookup, validation and host diagnostics cannot hold the
    // compiler cache mutex. Recheck key and both budgets before publication.
    auto saved=std::make_shared<Record>();
    if(!recall(key,saved->code))return {};
    saved->cost=sizeof(Record)+key.size()+saved->code.size();
    std::lock_guard lock(shaderMutex);
    if(auto i=shaders.find(key);i!=shaders.end())return i->second;
    if(shaders.size()>=1024||saved->cost>budget-bytes.load())return {};
    shaders.emplace(key,saved);bytes+=saved->cost;++sharedHits;
    return saved;
}
HRESULT WINAPI compileShader(LPCVOID text,SIZE_T n,LPCSTR name,const D3D_SHADER_MACRO* defs,
    ID3DInclude* includes,LPCSTR fn,LPCSTR profile,UINT a,UINT b,Blob** code,Blob** messages){
    std::string key;
    effects::Include journal(includes,text);
    std::shared_ptr<const Record> old;
    const bool custom=includes&&includes!=D3D_COMPILE_STANDARD_FILE_INCLUDE;
    if(text&&n&&n<=(1u<<20)&&fn&&profile&&code&&code!=messages&&
       includes!=D3D_COMPILE_STANDARD_FILE_INCLUDE&&effects::stable({static_cast<const char*>(text),n}))try{
        key=makekey(text,n,name,fn,profile,a,b);
        if(!effects::options(key,defs,custom,messages!=nullptr))key.clear();
        if(!key.empty())old=lookup(key,custom);
    }catch(...){key.clear();}
    if(old){
        if(!custom||journal.match(old->history)){
            auto result=materialize(old->code);
            auto warning=materialize(old->warning);
            if(result&&(warning||old->warning.empty())){
                *code=result;if(messages)*messages=warning;
                if(defs)++macroHits;
                if(custom)++dependencyHits;
                if(warning)++warningHits;
                ++hits;return S_OK;
            }
            if(result)result->Release();
            if(warning)warning->Release();
        }else ++revisions;
    }
    auto adapter=custom&&!key.empty()?static_cast<ID3DInclude*>(&journal):includes;
    HRESULT rc=compileGame(text,n,name,defs,adapter,fn,profile,a,b,code,messages);
    if(rc!=S_OK||key.empty()||!*code||(custom&&!journal.complete())){++passed;return rc;}
    try{
        auto item=std::make_shared<Record>();
        item->code=copyCode(*code);
        if(messages&&*messages)item->warning=copyCode(*messages);
        if(item->code.empty()||(messages&&*messages&&item->warning.empty())){++passed;return rc;}
        item->history=std::move(journal.history);
        item->cost=sizeof(Record)+key.size()+item->code.size()+item->warning.size()+item->history.cost;
        std::shared_ptr<const Record> retired;
        std::unique_lock lock(shaderMutex);
        auto i=shaders.find(key);
        const size_t previous=i==shaders.end()?0:i->second->cost;
        if(item->cost<=budget-bytes.load()+previous&&(previous||shaders.size()<1024)){
            if(i!=shaders.end())retired=std::move(i->second);
            shaders.insert_or_assign(key,item);bytes=bytes.load()-previous+item->cost;++stores;
            fl8::resources[fl8::Shader].replace(previous,item->cost);
            lock.unlock();
            // Provider callbacks and diagnostics stay process-local. Only
            // pure inputs and warning-free code can use the existing store.
            if(!custom&&item->warning.empty())publish(key,item->code);
        }else ++passed;
    }catch(...){++passed;}
    return rc;
}
}
bool prepare_shaders(Log log){
    if(!setting("LOADPROF_SHADER_CACHE",1))return false;
    if(setting("DSTFAST_SHADER_DIGESTS",0))trace=log;
    HMODULE compiler=LoadLibraryExW(L"d3dcompiler_43.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!compiler)return false;
    auto base=reinterpret_cast<const unsigned char*>(compiler);
    auto header=reinterpret_cast<const IMAGE_NT_HEADERS64*>(base+reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
    compilerStamp=header->FileHeader.TimeDateStamp;
    auto create=GetProcAddress(compiler,"D3DCreateBlob");
    auto compile=GetProcAddress(compiler,"D3DCompile");
    if(!create||!compile)return false;
    std::memcpy(&makeBlob,&create,sizeof create);
    diagnostics::graphics=+[](){
        return " shader_hits="+std::to_string(hits.load())+" shader_stored="+std::to_string(stores.load())+
            " shader_fallback="+std::to_string(passed.load())+" shader_changed="+std::to_string(revisions.load())+
            " shader_macros="+std::to_string(macroHits.load())+" shader_dependencies="+std::to_string(dependencyHits.load())+
            " shader_warnings="+std::to_string(warningHits.load());
    };
    return MH_CreateHook(reinterpret_cast<void*>(compile),reinterpret_cast<void*>(compileShader),
                         reinterpret_cast<void**>(&compileGame))==MH_OK;
}
void shader_stats(Log log){
    log("shader inputs macros=%llu dependencies=%llu warning_hits=%llu changed=%llu",
        macroHits.load(),dependencyHits.load(),warningHits.load(),revisions.load());
    log("shader session accepted=%llu published=%llu refused=%llu",sharedHits.load(),published.load(),denied.load());
    log("shaders hits=%llu stored=%llu passed=%llu bytes=%llu",hits.load(),stores.load(),passed.load(),bytes.load());
}
}
