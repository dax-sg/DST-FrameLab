#pragma once
#include <stdint.h>
struct lua_State;
typedef struct {
    int client, state, flags, compat, render_fast;
} FlProcessOptions;
typedef struct {
    struct lua_State *owner;
    uint32_t thread;
    int abi;
    uint64_t generation;
} FlVmBinding;
typedef struct {
    FlProcessOptions process;
    FlVmBinding vm;
} FlNativeContext;
