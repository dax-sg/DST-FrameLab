#pragma once
// Shared client simulation layout. Runtime selection is gated by the reviewed Win64 profiles.
#include "dstfast.hpp"
#include <cstdint>
namespace dst768513 {
struct Entities;
struct Collision;
struct Simulation {
    void* methods;
    char pad1[0x78-8];
    Entities* entities;
    char pad2[0xb0-0x80];
    lua_State* lua;
    char pad3[0x228-0xb8];
    Collision* collision;
};
static_assert(offsetof(Simulation,entities)==0x78 && offsetof(Simulation,lua)==0xb0
              && offsetof(Simulation,collision)==0x228);
struct RoadManager;
struct Mesh;
struct Game {
    Lua51 lua;
    void (*pushlstring)(lua_State*,const char*,size_t);
    void (*flush)(Entities*);
    RoadManager* (*roads)(Entities*);
    void (*release_buffer)(void*,int);
    void (*destroy)(Mesh*);
    void (*dispose)(void*);
    void (*reset_error)();
};
using Begin= int(*)(Simulation*,const Game*);
bool enable(Log,Begin,Begin);
}
