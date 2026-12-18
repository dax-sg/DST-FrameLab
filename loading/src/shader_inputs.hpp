#pragma once
#include <d3dcompiler.h>
#include <string>
#include <array>
#include <vector>
#include <cstring>
#include <string_view>

namespace dst768513::effects {
inline bool stable(std::string_view text){
    return text.find("__TIME__")==text.npos&&text.find("__DATE__")==text.npos&&
           text.find("__TIMESTAMP__")==text.npos;
}
inline bool options(std::string& key,const D3D_SHADER_MACRO* macros,bool includes,bool messages){
    if(!macros&&!includes&&messages)return true; // legacy verified input
    key.append("\0V5",3);key.push_back(includes);key.push_back(messages);key.push_back(macros!=nullptr);
    if(!macros)return true;
    size_t n=0;
    for(unsigned i=0;i<128;++i){
        if(!macros[i].Name)return true;
        for(auto value:{macros[i].Name,macros[i].Definition}){
            auto len=value?strnlen(value,65536):0;
            if(len>=65536||(n+=len+5)>65536||(value&&!stable({value,len})))return false;
            const auto size=value?uint32_t(len):UINT32_MAX;
            key.append(reinterpret_cast<const char*>(&size),sizeof size);
            if(len)key.append(value,len);
        }
    }
    return false;
}
struct Step {
    std::string path,contents;
    D3D_INCLUDE_TYPE type{};
    int parent=-1,close=-1;
};
struct History {
    std::vector<Step> steps;
    size_t cost=0;
};
// Record the actual include graph, not paths guessed relative to the CWD.
// A warm pass calls Open/Close in the original order. On a changed response,
// feed the already requested prefix into the compiler exactly once, then let
// the original provider take over for the rest of this compilation.
class Include final:public ID3DInclude {
    static constexpr int limit=128;
    ID3DInclude* provider;
    const void* source;
    struct Answer {const void* ptr{};UINT n{};HRESULT hr{};bool opened=false;};
    std::array<Answer,limit> replies{};
    std::array<const void*,limit> live{};
    const History* prior=nullptr;
    int issued=0,replayed=0;
    int index(const void* p)const{
        if(!p)return -1;
        if(p==source)return -2;
        for(int i=int(history.steps.size())-1;i>=0;--i)if(live[i]==p)return i;
        return -3;
    }
    bool append(LPCSTR name,UINT n){
        if(!valid||history.steps.size()>=limit||n>(1u<<20)||!name)return false;
        const auto len=strnlen(name,4096);
        if(len>=4096)return false;
        history.cost+=sizeof(Step)+len+n;
        return history.cost<=2u<<20;
    }
public:
    History history;
    bool valid=true;
    Include(ID3DInclude* owner,const void* main):provider(owner),source(main){}
    Include(const Include&)=delete;
    bool complete()const{
        if(!valid||issued!=replayed)return false;
        for(auto p:live)if(p)return false;
        return true;
    }
    bool match(const History& old){
        prior=&old;
        for(auto& item:old.steps){
            auto& slot=replies[issued++];
            if(item.close>=0){
                auto& result=replies[item.close];
                slot.hr=provider->Close(result.ptr);
                result.opened=false;
                if(slot.hr!=S_OK)return false;
            }else{
                auto parent=item.parent>=0?replies[item.parent].ptr:item.parent==-2?source:nullptr;
                slot.hr=provider->Open(item.type,item.path.c_str(),parent,&slot.ptr,&slot.n);
                slot.opened=SUCCEEDED(slot.hr)&&slot.ptr;
                if(slot.hr!=S_OK||!slot.ptr||slot.n!=item.contents.size()||
                   std::memcmp(slot.ptr,item.contents.data(),slot.n))return false;
            }
        }
        return true;
    }
    HRESULT STDMETHODCALLTYPE Open(D3D_INCLUDE_TYPE type,LPCSTR name,LPCVOID parent,LPCVOID* p,UINT* n) override{
        HRESULT hr;
        if(replayed<issued){
            auto& step=prior->steps[replayed];
            auto& result=replies[replayed++];
            hr=result.hr;
            if(FAILED(hr))return hr;
            *p=result.opened||!result.ptr?result.ptr:step.contents.data();
            *n=result.n;
        }else hr=provider->Open(type,name,parent,p,n);
        if(hr!=S_OK||!p||!*p||!n||!*n){valid=false;return hr;}
        try{
            const auto parentId=index(parent);
            if(!append(name,*n)||parentId==-3||index(*p)!=-3||
               !stable({static_cast<const char*>(*p),*n})){valid=false;return hr;}
            const auto j=history.steps.size();
            history.steps.push_back({name,{static_cast<const char*>(*p),*n},type,parentId,-1});
            live[j]=*p;
        }catch(...){valid=false;}
        return hr;
    }
    HRESULT STDMETHODCALLTYPE Close(LPCVOID p) override{
        HRESULT hr;
        if(replayed<issued)hr=replies[replayed++].hr;
        else hr=provider->Close(p);
        try{
            const auto j=index(p);
            if(hr!=S_OK||j<0||!append("",0)){valid=false;return hr;}
            live[j]=nullptr;
            Step end;end.close=j;history.steps.push_back(std::move(end));
        }catch(...){valid=false;}
        return hr;
    }
};
}
