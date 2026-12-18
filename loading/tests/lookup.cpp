// Standalone mock Steam library. Does not load the game or access subscriptions.
#include "../src/lookup.hpp"
#include <cstdio>
#include <stdexcept>
#include <utility>

using namespace dst768513;
static unsigned passed=0,issues=0;
#define VERIFY(x) do{ if(!(x)){std::fprintf(stderr,"lookup failure line %d: %s\n",__LINE__,#x);return 2;} ++passed; }while(false)

struct Fixture {
    fs::path root=fs::current_path()/("lookup-test-"+std::to_string(GetCurrentProcessId()));
    std::vector<std::pair<fs::path,bool>> created;
    Fixture(){
        if(!CreateDirectoryW(win_path(root).c_str(),nullptr))throw std::runtime_error("test root");
        created.emplace_back(root,true);
    }
    void dir(const fs::path& path){
        if(path==root||path_index::ordinary_dir(path))return;
        dir(path.parent_path());
        if(!CreateDirectoryW(win_path(path).c_str(),nullptr))throw std::runtime_error("test directory");
        created.emplace_back(path,true);
    }
    void file(const fs::path& path,std::string_view contents="--"){
        dir(path.parent_path());
        path_index::FileHandle h(CreateFileW(win_path(path).c_str(),GENERIC_WRITE,0,nullptr,
                                  CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
        if(h.h==INVALID_HANDLE_VALUE)throw std::runtime_error("test file");
        created.emplace_back(path,false);
        DWORD written=0;
        if(!WriteFile(h.h,contents.data(),static_cast<DWORD>(contents.size()),&written,nullptr)||
           written!=contents.size())throw std::runtime_error("write fixture");
    }
    void mod(const fs::path& path,bool manifest){
        file(path/"modmain.lua");
        file(path/"modinfo.lua");
        if(manifest)file(path/"mod.manifest",std::string_view("MNFS\x01\0\0\0\x01\0\0\0test",16));
    }
    ~Fixture(){
        SetEnvironmentVariableW(L"LOADPROF_NO_LONG_PATH",nullptr);
        for(auto i=created.rbegin();i!=created.rend();++i){
            const auto path=win_path(i->first);
            if(i->second)RemoveDirectoryW(path.c_str());
            else DeleteFileW(path.c_str());
        }
    }
};
int main()try{
    SetEnvironmentVariableW(L"LOADPROF_EXISTS_INDEX",L"1");
    SetEnvironmentVariableW(L"LOADPROF_WORKSHOP_DIR",nullptr);
    SetEnvironmentVariableW(L"LOADPROF_NO_LONG_PATH",nullptr);
    SetEnvironmentVariableW(L"LOADPROF_CHECK_LONG_PATH",L"1");
    VERIFY(data_key(".\\scripts\\.\\components/example.lua")=="scripts/components/example.lua");
    for(auto bad:{"../x","scripts/../foo","scripts/..\\foo","//share/a","E:drive","/x",".",
                  "a//b","NUL.txt","aux","scriptS/COM1.lua","C:\\foo","a:b","file ","trailing.",
                  "scripts/*","a/?","foo~1/bar","x/.","a/","a/..","a/./../b"})VERIFY(data_key(bad).empty());
    VERIFY(data_key(std::string("a\0x",3)).empty());
    VERIFY(data_key(std::string(4096,'a')).empty());
    VERIFY(data_key(std::string(256,'a')).empty());
    VERIFY(data_key(std::string("scripts/\xff.lua")).empty());
    VERIFY(data_key("scripts/COM\xc2\xb9.lua").empty());
    VERIFY(!path_index::valid_id("01")&&!path_index::valid_id("0")&&
           !path_index::valid_id("123a")&&!path_index::valid_id("18446744073709551616"));
    Fixture f;
    auto steam=f.root/L"steamapps";
    auto game=steam/"common"/"Test Game";
    auto mods=game/"mods";
    auto data=game/"data";
    auto workshop=steam/"workshop"/"content"/"322330";
    auto other=f.root/L"\u6837\u4f8b"/L"UGC";
    f.mod(workshop/"123",true);
    f.file(workshop/"123"/"scripts"/"components"/"available.lua");
    f.file(workshop/"123"/"images"/"one.tex");
    f.mod(workshop/"124",false);
    f.file(workshop/"124"/"mod.manifest","corrupt");
    f.mod(workshop/"125",true);
    f.mod(mods/"workshop-125",true);
    f.mod(workshop/"126",true);
    f.file(workshop/"126"/"1_legacy.bin");
    f.mod(workshop/"127",true);
    f.file(game/"cached_mods"/"127_0"/"download.cache");
    f.mod(workshop/"128",true);
    f.mod(other/"234",true);
    f.mod(mods/"Local",false);
    f.dir(mods/"Local"/"anim");
    f.file(mods/"Local"/"scripts"/"components"/"test.lua");
    f.file(data/"images"/"colour_cubes"/"colour.tex");
    f.file(data/"fx"/"weather.tex");
    f.file(data/"fx"/"ignored.txt");
    f.file(data/"movies"/"movie.ogv");
    auto chinese=path_index::utf8(L"\u6a21\u7ec4 \u4e00");
    auto flower=path_index::utf8(L"\u82b1");
    f.mod(mods/L"\u6a21\u7ec4 \u4e00",false);
    f.file(mods/L"\u6a21\u7ec4 \u4e00"/L"scripts"/L"\u82b1.lua");
    f.file(workshop/"123"/"scripts"/L"\u82b1"/L"\u00c9.lua");
    f.file(data/"images"/L"\u82b1"/L"\u82b1.tex");
    auto deep=std::string("levels/")+std::string(116,'a')+"/"+std::string(104,'b')+"/texture.tex";
    f.file(data/deep);
    {
        Lookup x;
        x.init(data);
        x.pathIssue=[](const wchar_t*,const wchar_t*,DWORD){++issues;};
        VERIFY(x.workshop==workshop);
        VERIFY(x.present("images\\colour_cubes\\.\\colour.tex"));
        VERIFY(x.present("./movies/movie.ogv"));
        VERIFY(x.present("fx/weather.tex"));
        VERIFY(x.present(deep));
        VERIFY(!x.present("images/absent.tex"));
        VERIFY(!x.present("fx/ignored.txt"));
        VERIFY(!x.present("fx/CONIN$.tex")&&!x.present("fx/conout$.tex"));
        VERIFY(!x.present("movies/../modmain.lua")&&!x.present("../mods/Local/modmain.lua"));
        VERIFY(x.missing("./..\\mods\\Local\\scripts\\.\\components\\unknown.lua","Local","scripts/components/unknown.lua"));
        VERIFY(!x.missing("../mods/Local/scripts/components/TEST.lua","Local"));
        VERIFY(!x.missing("../mods/Local/anim/fallback.zip","Local"));
        VERIFY(!x.missing("../mods/Local/scripts/../../x","Local"));
        VERIFY(x.missing("../mods/workshop-123/scripts/components/missing.lua","workshop-123",
                         "scripts\\components\\missing.lua"));
        VERIFY(x.missing("..\\mods\\workshop-123\\images\\missing.tex",""));
        VERIFY(x.missing("../mods/workshop-123/levels/tiles/ocean.xml","workshop-123"));
        VERIFY(!x.missing("../mods/workshop-123/scripts/components/available.lua","workshop-123"));
        VERIFY(!x.missing("../mods/workshop-123/scripts/components/AVAILABLE.LUA","workshop-123"));
        VERIFY(!x.missing("../mods/workshop-123/scripts/unknown.txt","workshop-123"));
        VERIFY(!x.missing("../mods/workshop-123/images/one.tex",""));
        VERIFY(!x.missing("../mods/workshop-123/images/no.tex","workshop-124"));
        VERIFY(!x.missing("../mods/workshop-123/images/no.tex","workshop-123","images/one.tex"));
        VERIFY(!x.missing("../mods/workshop-123/../images/no.tex","workshop-123"));
        VERIFY(!x.missing("../mods/workshop-123/modmain.lua","workshop-123"));
        VERIFY(!x.missing("../mods/workshop-123/unknown/x.dat","workshop-123"));
        VERIFY(!x.missing("../mods/workshop-1234/scripts/x.lua",""));
        VERIFY(!x.missing("../mods/workshop-123a/scripts/x.lua",""));
        for(int id=124;id<=127;++id)VERIFY(!x.missing("../mods/workshop-"+std::to_string(id)+"/scripts/a.lua",""));
        VERIFY(x.workshopNegative==3&&x.negative==1&&x.positive==4);
        VERIFY(x.longChecks==8&&x.longMismatch==0&&issues==0);
        // Force an inaccurate observation to verify diagnostic fallback.
        VERIFY(!x.checked(x.loose,"images/fake.tex"));
        VERIFY(x.longMismatch==1&&issues==1);
        f.file(workshop/"123"/"scripts"/"components"/"missing.lua");
        VERIFY(WaitForSingleObject(x.roots.at("workshop-123")->notice.h,1000)==WAIT_OBJECT_0);
        VERIFY(!x.missing("../mods/workshop-123/scripts/components/missing.lua","workshop-123"));
        VERIFY(x.missing("../mods/workshop-123/scripts/components/still-absent.lua","workshop-123"));
        VERIFY(x.missing("../mods/workshop-128/scripts/no.lua","workshop-128"));
        f.mod(mods/"workshop-128",false);
        VERIFY(WaitForSingleObject(x.modNotice.h,1000)==WAIT_OBJECT_0);
        VERIFY(!x.missing("../mods/workshop-128/scripts/no.lua","workshop-128"));
        VERIFY(!x.missing("../mods/workshop-128/scripts/no.lua","workshop-128"));
        VERIFY(x.missing("../mods/workshop-123/scripts/no.lua","workshop-123")&&x.rebuilds>=1);
        f.file(data/"fx"/"new.tex");
        VERIFY(WaitForSingleObject(x.loose.notice.h,1000)==WAIT_OBJECT_0);
        VERIFY(!x.present("fx/weather.tex"));
        VERIFY(x.present("fx/weather.tex")&&x.present("fx/new.tex"));
        VERIFY(x.present("images/"+flower+"/"+flower+".tex"));
        VERIFY(x.missing("../mods/"+chinese+"/scripts/new.lua",chinese));
        VERIFY(!x.missing("../mods/"+chinese+"/scripts/"+flower+".lua",chinese));
        VERIFY(x.missing("../mods/workshop-123/scripts/"+flower+"/other.lua","workshop-123"));
        VERIFY(!x.missing("../mods/workshop-123/scripts/"+flower+"/\xc3\xa9.lua","workshop-123"));
        VERIFY(x.longMismatch==1);
    }
    {
        SetEnvironmentVariableW(L"LOADPROF_CHECK_LONG_PATH",L"0");
        Lookup x;x.init(data);
        VERIFY(x.present("fx/weather.tex"));
        VERIFY(x.missing("../mods/workshop-123/scripts/new.lua","workshop-123"));
        VERIFY(!x.missing("../mods/workshop-123/scripts/components/missing.lua","workshop-123"));
        VERIFY(x.longChecks==0);
        x.budget.pages=path_index::Budget::maxPages;
        VERIFY(!x.missing("../mods/workshop-123/images/new.tex","workshop-123"));
        VERIFY(!x.present("movies/movie.ogv"));
        SetEnvironmentVariableW(L"LOADPROF_CHECK_LONG_PATH",L"1");
    }
    {
        constexpr unsigned count=Lookup::maxRoots+32;
        SetEnvironmentVariableW(L"LOADPROF_CHECK_LONG_PATH",L"0");
        for(unsigned i=0;i<count;++i){
            auto dir=workshop/std::to_string(10000+i);
            f.mod(dir,true);
            f.file(dir/"scripts"/"present.lua");
        }
        Lookup x;x.init(data);
        for(unsigned i=0;i<count;++i){
            auto id="workshop-"+std::to_string(10000+i);
            VERIFY(x.missing("../mods/"+id+"/scripts/absent.lua",id));
            VERIFY(!x.missing("../mods/"+id+"/scripts/present.lua",id));
        }
        VERIFY(x.roots.size()==Lookup::maxRoots&&x.evictions==32);
        VERIFY(x.budget.pages==Lookup::maxRoots*2&&x.budget.names==Lookup::maxRoots*5);
        VERIFY(x.missing("../mods/workshop-10000/scripts/reopen.lua","workshop-10000"));
        for(size_t i=0;i<10000;++i){
            auto id="workshop-"+std::to_string(10100+i%400);
            VERIFY(x.missing("../mods/"+id+"/scripts/another.lua",id));
        }
        VERIFY(x.evictions==33&&x.budget.names==Lookup::maxRoots*5);
        SetEnvironmentVariableW(L"LOADPROF_CHECK_LONG_PATH",L"1");
    }
    {
        SetEnvironmentVariableW(L"LOADPROF_WORKSHOP_DIR",other.c_str());
        Lookup x;x.init(data);
        VERIFY(x.workshop==other);
        VERIFY(!x.missing("../mods/workshop-123/scripts/no.lua",""));
        VERIFY(x.missing("../mods/workshop-234/scripts/no.lua","workshop-234"));
        f.dir(game/"cached_mods"/"234_0");
        VERIFY(WaitForSingleObject(x.legacyNotice.h,1000)==WAIT_OBJECT_0);
        VERIFY(!x.missing("../mods/workshop-234/scripts/no.lua","workshop-234"));
    }
    {
        SetEnvironmentVariableW(L"LOADPROF_WORKSHOP_DIR",L"..\\invalid");
        SetEnvironmentVariableW(L"LOADPROF_NO_LONG_PATH",L"1");
        Lookup x;x.init(data);
        VERIFY(x.workshop.empty()&&!x.missing("../mods/workshop-123/scripts/no.lua",""));
        VERIFY(!x.present(deep));
        VERIFY(x.present("fx/weather.tex")&&x.longChecks==0);
    }
    {
        SetEnvironmentVariableW(L"LOADPROF_EXISTS_INDEX",L"0");
        Lookup x;x.init(data);
        VERIFY(!x.enabled&&!x.present("fx/weather.tex")&&!x.missing("../mods/Local/images/no.tex",""));
    }
    std::printf("PASS %u lookup assertions (nested assets, local/UGC, manifests, path checks, invalidation)\n",passed);
    return 0;
}catch(const std::exception& error){
    std::fprintf(stderr,"lookup exception %s\n",error.what());return 2;
}
