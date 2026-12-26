// Exact compile input for the offline Lua differential, in memory, no file output.
#include "function_index.hpp"
#include "directory_index.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <io.h>
#include <fcntl.h>
#include <string>
using namespace dst768513;
int main(int argc,char** argv) {
    std::string scratch="unchanged",fake(10369,'x');
    if(names::build("",fake,scratch)||names::build(names::bundle,fake,scratch)||
       names::build(names::bundle,"bad text",scratch)||scratch!="unchanged")return 1;
    if(argc==1)return 0;
    if(argc==2&&!std::strcmp(argv[1],"--directory")){
        _setmode(_fileno(stdin),_O_BINARY);_setmode(_fileno(stdout),_O_BINARY);
        std::string source(41568,'\0');
        if(std::fread(source.data(),1,source.size(),stdin)!=source.size()||std::getc(stdin)!=EOF)return 11;
        if(fl11::directory::build("",source,scratch))return 12;
        source[1]^=1;
        if(fl11::directory::build(names::bundle,source,scratch)||scratch!="unchanged")return 13;
        source[1]^=1;
        if(!fl11::directory::build(names::bundle,source,scratch,std::getenv("FL11_TEST_TRACE")!=nullptr))return 14;
        if(std::count(source.begin(),source.end(),'\n')!=std::count(scratch.begin(),scratch.end(),'\n'))return 15;
        return std::fwrite(scratch.data(),1,scratch.size(),stdout)==scratch.size()?0:16;
    }
    if(argc!=2||std::strcmp(argv[1],"--pipe"))return 2;
    _setmode(_fileno(stdin),_O_BINARY);_setmode(_fileno(stdout),_O_BINARY);
    if(std::fread(fake.data(),1,fake.size(),stdin)!=fake.size()||std::getc(stdin)!=EOF)return 3;
    if(names::build(std::string(32,'\0'),fake,scratch)||scratch!="unchanged")return 4;
    if(!names::build(names::bundle,fake,scratch))return 5;
    if(std::count(fake.begin(),fake.end(),'\n')!=std::count(scratch.begin(),scratch.end(),'\n'))return 6;
    return std::fwrite(scratch.data(),1,scratch.size(),stdout)==scratch.size()?0:7;
}
