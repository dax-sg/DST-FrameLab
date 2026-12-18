#include "../src/shaders.cpp"
#include <iostream>
#include <cstdlib>
#include <string>
using namespace dst768513;
static unsigned checks=0;
#define CHECK(s) do{if(!(s)){std::cerr<<"shader line "<<__LINE__<<" "<<#s<<"\n";return 2;}++checks;}while(0)
struct Provider final : ID3DInclude {
    unsigned opens{},closes{},bad{};
    bool fail{};
    std::string outer="#include \"inner.h\"\n";
    std::string inner="#define RED 0.25\n";
    HRESULT STDMETHODCALLTYPE Open(D3D_INCLUDE_TYPE t,LPCSTR name,LPCVOID parent,LPCVOID* p,UINT* n)override{
        if(t!=D3D_INCLUDE_LOCAL)++bad;
        ++opens;
        const auto nested=strcmp(name,"outer.h")!=0;
        if(nested&&(fail||strcmp(name,"inner.h")!=0))return E_FAIL;
        if(nested&&parent!=outer.data())++bad;
        auto& value=nested?inner:outer;
        *p=value.data();*n=UINT(value.size());return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Close(LPCVOID p)override{
        ++closes;
        if(p!=outer.data()&&p!=inner.data())++bad;
        return S_OK;
    }
};
struct Result{ HRESULT hr;Data code,notes;bool operator==(const Result&)const=default;};
static Result compile(const char* src,const D3D_SHADER_MACRO* opts=nullptr,ID3DInclude* files=nullptr,bool stock=false,bool warn=true){
    Blob* code=nullptr;
    Blob* msg=nullptr;
    auto rc=(stock?compileGame:compileShader)(src,strlen(src),"fixture.hlsl",opts,files,"main","ps_3_0",0,0,&code,warn?&msg:nullptr);
    auto out=Result{rc,copyCode(code),copyCode(msg)};
    if(code)code->Release();
    if(msg)msg->Release();
    return out;
}
int main(){
    auto dll=LoadLibraryExW(L"d3dcompiler_43.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    CHECK(dll);
    auto f=GetProcAddress(dll,"D3DCompile"),g=GetProcAddress(dll,"D3DCreateBlob");
    CHECK(f&&g);
    memcpy(&compileGame,&f,sizeof f);memcpy(&makeBlob,&g,sizeof g);
    auto simple="float4 main():COLOR{return float4(1,0,0,1);}";
    auto one=compile(simple);
    CHECK(one.hr==S_OK&&one==compile(simple)&&one==compile(simple,nullptr,nullptr,true));
    const D3D_SHADER_MACRO m[]={{"RED","0.25"},{nullptr,nullptr}},n[]={{"RED","0.75"},{nullptr,nullptr}};
    const char* src="float4 main():COLOR{return float4(RED,0,0,1);}";
    auto a=compile(src,m),b=compile(src,n);
    CHECK(a.hr==S_OK&&b.hr==S_OK&&a.code!=b.code&&compile(src,m)==a&&compile(src,n)==b);
    CHECK(macroHits==2&&b==compile(src,n,nullptr,true));
    const D3D_SHADER_MACRO r1[]={{"A",nullptr},{"B","x"},{nullptr,nullptr}},r2[]={{"B","x"},{"A",nullptr},{nullptr,nullptr}},r3[]={{"A",""},{"B","x"},{nullptr,nullptr}};
    std::string x,y,z;
    CHECK(effects::options(x,r1,false,true)&&effects::options(y,r2,false,true)&&effects::options(z,r3,false,true));
    CHECK(x!=y&&x!=z&&y!=z);
    const auto file="#include \"outer.h\"\nfloat4 main():COLOR{return float4(RED,0,0,1);}";
    Provider p;
    auto cold=compile(file,nullptr,&p);
    CHECK(cold.hr==S_OK&&p.opens==2&&p.closes==2&&!p.bad);
    CHECK(cold==compile(file,nullptr,&p)&&p.opens==4&&p.closes==4&&!p.bad);
    CHECK(dependencyHits==1);
    p.inner="#define RED 0.875\n";
    auto changed=compile(file,nullptr,&p);
    CHECK(changed.hr==S_OK&&changed.code!=cold.code&&p.opens==6&&p.closes==6&&!p.bad&&revisions==1);
    CHECK(changed==compile(file,nullptr,&p)&&dependencyHits==2);
    CHECK(changed==compile(file,nullptr,&p,true));
    p.fail=true;
    auto failed=compile(file,nullptr,&p);
    CHECK(FAILED(failed.hr)&&!failed.notes.empty()&&p.opens==12&&p.closes==11&&!p.bad);
    p.fail=false;
    p.outer="#define RED 1\n";
    auto flat=compile(file,nullptr,&p);
    CHECK(flat.hr==S_OK&&p.opens==13&&p.closes==12&&!p.bad);
    CHECK(flat==compile(file,nullptr,&p)&&dependencyHits==3);
    const auto warn="float4 main(float4 v:TEXCOORD0):COLOR{float c=v;return c;}";
    auto warning=compile(warn);
    CHECK(warning.hr==S_OK&&!warning.notes.empty()&&warning==compile(warn)&&warningHits==1);
    CHECK(warning==compile(warn,nullptr,nullptr,true));
    CHECK(compile(warn,nullptr,nullptr,false,false).notes.empty());
    auto old=hits.load();
    CHECK(FAILED(compile("invalid program").hr)&&FAILED(compile("invalid program").hr)&&old==hits);
    CHECK(bytes<=budget&&!effects::stable("__TIME__")&&!effects::stable("__DATE__"));
    std::printf("PASS %u D3DCompiler_43 checks, variants=%llu dependency=%llu invalidations=%llu warnings=%llu\n",
        checks,macroHits.load(),dependencyHits.load(),revisions.load(),warningHits.load());
}
