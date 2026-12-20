// Compile with build_select.cpp, -DFL_PROFILE_TEST -municode and -lbcrypt.
// Role and binary identity checks only. Never start the given executable.
#include "../loading/src/build_select.hpp"
#include <cwchar>
#include <cstdio>
int wmain(int argc, wchar_t** argv){
    if(argc!=4)return 2;
    bool client=std::wcscmp(argv[1],L"client")==0;
    if(!client&&std::wcscmp(argv[1],L"server"))return 2;
    int actual=flprofile::identify(argv[2],client);
    int wrong=flprofile::identify(argv[2],!client);
    std::printf("selected=%d wrong_role=%d\n",actual,wrong);
    return actual==std::wcstol(argv[3],nullptr,10)&&!wrong?0:1;
}
