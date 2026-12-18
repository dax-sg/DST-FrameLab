#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <initializer_list>

namespace dst768513::ram {
using View=std::string_view;
enum class Type : uint8_t { script, translation, shader };
struct Stats {
    uint64_t local=0,shared=0,saved=0,rejected=0,published=0,bytes=0;
    bool connected=false;
};
std::string digest(View bytes);
std::string key(Type,std::initializer_list<View>);
std::string fetch(Type,const std::string&);
bool put(Type,const std::string&,View);
Stats stats();
}
