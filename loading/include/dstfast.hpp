#pragma once
// Windows x64. Interfaces recovered from the 1.2 binaries are distinguished
// from the explicit entry points introduced for this reconstruction.
#include <cstddef>
#include <cstdint>
using std::size_t;
struct lua_State;
using CFunction = int (*)(lua_State*);
using Writer = int (*)(lua_State*,const void*,size_t,void*);
using Log = void (*)(const char*,...);
using Inventory = const char* (*)();

struct PluginInfo { const char *id, *title, *version; };
struct HostV2 {
    uint32_t abi;
    const char *filename, *plugin_dir, *bin_dir;
    Log log;
    Inventory inventory;
};
static_assert(sizeof(void*)==8 && sizeof(PluginInfo)==24 && sizeof(HostV2)==48);
static_assert(offsetof(HostV2,log)==32 && offsetof(HostV2,inventory)==40);
using GetInfo = const PluginInfo* (*)();
using Init = int (*)(const HostV2*);

// Reconstructed names/signatures shared by fastjump.dll and loadprof.dll.
extern "C" const PluginInfo* dst_plugin_get_info();
extern "C" int dst_plugin_init(const HostV2*);

// Extensions below belong to this project. Register known modules explicitly.
// The host owns the DLL handles and must keep them alive for the life of the VM.
struct Registration {const char* filename; GetInfo info; Init init;};
enum Status : int { OK=0, INVALID=-1, FAILURE=-2, NOT_FOUND=-3, TOO_SMALL=-4,
                    BAD_DATA=-5, BUSY=-6, SCRIPT_ERROR=-7 };
struct Lua51 {
    int (*gettop)(lua_State*);
    void (*settop)(lua_State*,int);
    int (*loadbuffer)(lua_State*,const char*,size_t,const char*);
    int (*pcall)(lua_State*,int,int,int);
    void (*pushcclosure)(lua_State*,CFunction,int);
    void (*pushstring)(lua_State*,const char*);
    const char* (*tolstring)(lua_State*,int,size_t*);
    int (*dump)(lua_State*,Writer,void*);
};
struct WorldAPI {
    CFunction flush_entities, clear_roads, clear_collision_meshes, clear_lua_error;
    const char *debug, *address_status;
};
struct LoadAPI {
    // Optional. load and store must be provided as a pair. See scripts/po_cache.lua.
    CFunction po_load, po_store, tailcall_note;
};
struct ZipCache;
struct ScriptCache;
struct ZipStats {uint64_t entries, cached, bytes, hits, misses, errors;};
extern "C" {
int dst_manager_start(const char* bin_dir,const char* plugin_dir,Log,
                      const Registration*,size_t);
const char* dst_manager_inventory();
int dst_manager_show(lua_State*,const Lua51*);
int dst_fastjump_attach(lua_State*,const Lua51*,const WorldAPI*);
int dst_loadprof_attach(lua_State*,const Lua51*,const LoadAPI*,int* is_jit);

// Immutable ZIP snapshot. Close only after all reads/prefetch calls have joined.
ZipCache* dst_zip_open(const wchar_t* path,uint64_t byte_budget);
void dst_zip_close(ZipCache*);
int dst_zip_prefetch(ZipCache*,const char* const* names,size_t count,unsigned threads);
int dst_zip_read(ZipCache*,const char* name,void* out,size_t capacity,size_t* needed);
int dst_zip_stats(ZipCache*,ZipStats*);

// Per-VM compiled chunk cache. Successful load pushes an unexecuted Lua function.
ScriptCache* dst_script_open(lua_State*,const Lua51*,size_t byte_budget);
void dst_script_close(ScriptCache*);
int dst_script_load(ScriptCache*,const char* name,const char* source,size_t size,int* hit);
}
#define DST_EXPORT extern "C" __declspec(dllexport)
