/* Game pointers and caches belong to a process, not to a header layout. */
#pragma once
#if LJ_HASGCARENA
#define FL_GLOBAL extern
#define FL_INIT(...)
#define FL_ROUTE(op,obj,L,idx) ((void)0)
#pragma clang diagnostic ignored "-Wunused-function"
#pragma clang diagnostic ignored "-Wunused-variable"
#else
#define FL_GLOBAL
#define FL_INIT(...) = __VA_ARGS__
#ifdef FL_UNIT
#define FL_ROUTE(op,obj,L,idx) ((void)0)
#else
int fl_arena_entry(int,void*,lua_State*,int);
#define FL_ROUTE(op,obj,L,idx) do { if (fl_context.vm.abi==2) return fl_arena_entry((op),(obj),(L),(idx)); } while(0)
#endif
#endif
