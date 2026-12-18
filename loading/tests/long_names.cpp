#include "../src/long_names.hpp"
#include <thread>
#include <cstdio>
#include <atomic>
using namespace dst768513;
#define VERIFY(x) do{ if(!(x)){std::fprintf(stderr,"long names failure at %d: %s\n",__LINE__,#x);return 2;} }while(false)
static bool touch(const fs::path& p){
    path_index::FileHandle f(CreateFileW(win_path(p).c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
    return f.h!=INVALID_HANDLE_VALUE;
}
static std::string ansi(const fs::path& path){
    std::string out(32768,'\0');
    int n=WideCharToMultiByte(CP_ACP,0,path.c_str(),-1,out.data(),static_cast<int>(out.size()),nullptr,nullptr);
    if(n<=1)return {};
    out.resize(n-1);return out;
}
int main(){
    SetEnvironmentVariableW(L"LOADPROF_NO_LONG_PATH",nullptr);
    SetEnvironmentVariableW(L"LOADPROF_CHECK_LONG_PATH",nullptr);
    auto old=fs::current_path();
    auto root=old/("long-names-"+std::to_string(GetCurrentProcessId()));
    auto data=root/"data",mods=root/"mods",file=data/"test filename.tex",mod=mods/"test.lua";
    auto ugc=root/"content"/"322330",ugcFile=ugc/"100"/"modmain.lua";
    auto chinese=mods/L"\u6843\u82b1"/L"\u82b1.lua";
    auto alternate=root/"elsewhere";
    VERIFY(fs::create_directory(root)&&fs::create_directory(data)&&fs::create_directory(mods));
    VERIFY(touch(file)&&touch(mod));
    VERIFY(fs::create_directories(ugcFile.parent_path())&&touch(ugcFile));
    VERIFY(fs::create_directories(chinese.parent_path())&&touch(chinese));
    VERIFY(fs::create_directory(alternate));
    SetEnvironmentVariableW(L"LOADPROF_WORKSHOP_DIR",ugc.c_str());
    auto deep=data/std::string(116,'a'),leaf=deep/std::string(116,'b'),asset=leaf/"sample.tex";
    VERIFY(CreateDirectoryW(win_path(deep).c_str(),nullptr)&&CreateDirectoryW(win_path(leaf).c_str(),nullptr)&&touch(asset));
    auto in=ansi(file),other=ansi(mod),large=ansi(asset);
    char out[1024]{};
    VERIFY(prepare_long_names(data));
    auto state=long_names::state.load();
    VERIFY(game_long_name(in.c_str(),out,sizeof(out))==in.size()&&in==out);
    VERIFY(game_long_name(other.c_str(),out,sizeof(out))==other.size()&&other==out);
    auto outside=ansi(root);
    VERIFY(game_long_name(outside.c_str(),out,sizeof(out))==outside.size()&&outside==out);
    VERIFY(state->entries.size()==2);
    SetLastError(123);
    VERIFY(game_long_name(in.c_str(),out,sizeof(out))==in.size()&&in==out&&GetLastError()==123);
    VERIFY(state->hits==1);
    VERIFY(game_long_name(in.c_str(),nullptr,0)==GetLongPathNameA(in.c_str(),nullptr,0));
    VERIFY(game_long_name(in.c_str(),out,3)==GetLongPathNameA(in.c_str(),out,3));
    strcpy(out,in.c_str());
    VERIFY(game_long_name(out,out,sizeof(out))==in.size()&&in==out);
    char alias[MAX_PATH]{};
    if(GetShortPathNameA(in.c_str(),alias,MAX_PATH)&&in!=alias){
        char native[1024]{};
        DWORD n=GetLongPathNameA(alias,native,sizeof(native));
        VERIFY(game_long_name(alias,out,sizeof(out))==n&&(!n||!std::strcmp(out,native)));
    }
    std::atomic<int> errors{0};
    std::vector<std::thread> threads;
    for(int i=0;i<6;++i)threads.emplace_back([&](){
        char buf[1024];
        for(int j=0;j<1000;++j)if(game_long_name(in.c_str(),buf,sizeof(buf))!=in.size()||in!=buf)++errors;
    });
    for(auto& thread:threads)thread.join();
    VERIFY(!errors&&state->hits>=6002);
    auto workshopName=ansi(ugcFile);
    VERIFY(game_long_name(workshopName.c_str(),out,sizeof(out))==workshopName.size()&&workshopName==out);
    VERIFY(state->entries.contains(workshopName));
    auto localized=ansi(chinese);
    if(long_names::decode(localized)==chinese){
        VERIFY(game_long_name(localized.c_str(),out,sizeof(out))==localized.size()&&localized==out);
        VERIFY(state->entries.contains(localized));
    }
    fs::current_path(data);
    auto relativeFile=ansi(file.filename());
    VERIFY(game_long_name(relativeFile.c_str(),out,sizeof(out))==relativeFile.size()&&relativeFile==out);
    VERIFY(game_long_name(relativeFile.c_str(),out,sizeof(out))==relativeFile.size()&&state->relativeHits==1);
    fs::current_path(alternate);
    VERIFY(!game_long_name(relativeFile.c_str(),out,sizeof(out)));
    fs::current_path(data);
    VERIFY(game_long_name(relativeFile.c_str(),out,sizeof(out))==relativeFile.size()&&state->relativeHits==2);
    fs::current_path(old);
    VERIFY(DeleteFileW(ugcFile.c_str())&&WaitForSingleObject(state->workshop.changes.h,1000)==WAIT_OBJECT_0);
    VERIFY(!game_long_name(workshopName.c_str(),out,sizeof(out))&&!state->entries.contains(workshopName));
    VERIFY(touch(ugcFile)&&WaitForSingleObject(state->workshop.changes.h,1000)==WAIT_OBJECT_0);
    VERIFY(game_long_name(workshopName.c_str(),out,sizeof(out))==workshopName.size());
    VERIFY(state->entries.contains(workshopName)&&state->rebuilds>=2);
    // Mutate a sibling repeatedly while readers query an unchanged file.
    threads.clear();
    for(int i=0;i<6;++i)threads.emplace_back([&](){
        char buf[1024];
        for(int j=0;j<2000;++j)if(game_long_name(in.c_str(),buf,sizeof(buf))!=in.size()||in!=buf)++errors;
    });
    auto churn=data/"churn.tex";
    for(int i=0;i<32;++i){
        if(!touch(churn)||!DeleteFileW(churn.c_str()))++errors;
        Sleep(1);
    }
    for(auto& thread:threads)thread.join();
    VERIFY(game_long_name(in.c_str(),out,sizeof(out))==in.size()&&in==out);
    VERIFY(!errors&&state->rebuilds>2);
    VERIFY(game_long_name(large.c_str(),out,sizeof(out))==large.size()&&large==out);
    fs::current_path(data);
    auto relative=ansi(asset.lexically_relative(data));
    std::replace(relative.begin(),relative.end(),'\\','/');
    VERIFY(game_long_name(relative.c_str(),out,sizeof(out))==relative.size()&&relative==out);
    fs::current_path(old);
    SetEnvironmentVariableW(L"LOADPROF_CHECK_LONG_PATH",L"1");
    VERIFY(prepare_long_names(data));
    state=long_names::state.load();
    VERIFY(game_long_name(in.c_str(),out,sizeof(out))==in.size());
    VERIFY(game_long_name(in.c_str(),out,sizeof(out))==in.size()&&state->checks==1);
    // Force a stale record to exercise the diagnostic override independently
    // of the normal directory change notification.
    auto absent=ansi(data/"absent.tex");
    state->entries.emplace(absent,&state->data);
    DWORD expected=GetLongPathNameA(absent.c_str(),out,sizeof(out)),nativeError=GetLastError();
    VERIFY(!expected&&game_long_name(absent.c_str(),out,sizeof(out))==expected&&GetLastError()==nativeError);
    VERIFY(state->mismatches==1&&!state->entries.contains(absent));
    VERIFY(DeleteFileW(file.c_str())&&WaitForSingleObject(state->data.changes.h,1000)==WAIT_OBJECT_0);
    DWORD result=GetLongPathNameA(in.c_str(),out,sizeof(out));DWORD error=GetLastError();
    VERIFY(game_long_name(in.c_str(),out,sizeof(out))==result&&GetLastError()==error);
    SetEnvironmentVariableW(L"LOADPROF_NO_LONG_PATH",L"1");
    VERIFY(!prepare_long_names(data));
    VERIFY(game_long_name(other.c_str(),out,sizeof(out))==other.size());
    state.reset();
    SetEnvironmentVariableW(L"LOADPROF_NO_LONG_PATH",nullptr);
    VERIFY(DeleteFileW(win_path(asset).c_str())&&RemoveDirectoryW(win_path(leaf).c_str())&&RemoveDirectoryW(win_path(deep).c_str()));
    VERIFY(fs::remove(ugcFile)&&fs::remove(ugcFile.parent_path())&&fs::remove(ugc)&&fs::remove(ugc.parent_path()));
    VERIFY(fs::remove(chinese)&&fs::remove(chinese.parent_path())&&fs::remove(alternate));
    VERIFY(fs::remove(mod)&&fs::remove(mods)&&fs::remove(data)&&fs::remove(root));
    std::puts("PASS long names, UGC, relative paths, 18000 threaded calls, diagnostics, invalidation and re-index");
    return 0;
}
