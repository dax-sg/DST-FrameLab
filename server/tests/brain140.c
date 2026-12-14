/* Use the pinned ordinary VM in a standalone unit process. */
#define FL_UNIT 1
#include "../src/framelab.c"
static lua_State *(*lab_new)(void);
static void (*lab_close)(lua_State *);
static void (*lab_libs)(lua_State *);
static int (*lab_loadstring)(lua_State *,const char *);
static int setup_vm(const wchar_t *path){
  if (fl_hash_file(path,"02b0e173c623950fc4d54fc5575d3d70adf8c41e31b438d3279ddc3047cca046")!=1) return 0;
  HMODULE h=LoadLibraryExW(path,NULL,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
  if(!h || !fl_resolve_api(h)) return 0;
  lab_new=(void*)GetProcAddress(h,"luaL_newstate");
  lab_close=(void*)GetProcAddress(h,"lua_close");
  lab_libs=(void*)GetProcAddress(h,"luaL_openlibs");
  lab_loadstring=(void*)GetProcAddress(h,"luaL_loadstring");
  return lab_new && lab_close && lab_libs && lab_loadstring;
}
static lua_State *lab_create(void){
  lua_State *L=lab_new();
  if (!L || !fl_vm_layout(L)) return NULL;
  fl_abi=1; fl_owner=L; fl_owner_thread=GetCurrentThreadId();fl_state=1;
  return L;
}

static int try_status(lua_State *L) {
    int success=fl_tree_save(L);
    lua_pushboolean(L,success);
    return 1;
}
static int evaluate(lua_State *L,const char *code) {
    if(lab_loadstring(L,code) || lua_pcall(L,0,0,0)) {
        fprintf(stderr,"Lua error: %s\n",lua_tolstring(L,-1,NULL));
        return 0;
    }
    return 1;
}
int wmain(int argc,wchar_t **argv){
    if(argc!=2 || !setup_vm(argv[1]))return 1;
    FILE *f=fopen("tests/brain140.lua","rb");
    static char src[32768];
    if(!f)return 2;
    size_t len=fread(src,1,sizeof(src),f);
    if(!len || len==sizeof(src) || ferror(f))return 3;
    fclose(f);
    for(int j=0;j<2;j++){
        lua_State *L=lab_create();
        if(!L)return 4;
        lab_libs(L);
        lua_pushcclosure(L,try_status,0);
        lua_setfield(L,LUA_GLOBALSINDEX,"try_status");
        if(!evaluate(L,j?"jit.off()":"jit.on()") || !evaluate(L,src))return 5;
        lab_close(L);
        fl_owner=NULL;
    }
    printf("Behavior status passed, calls=%llu hits=%llu nodes=%llu writes=%llu\n",
            fl_tree_calls,fl_tree_hits,fl_tree_nodes,fl_tree_writes);
    return !(fl_tree_hits>0 && fl_tree_calls>fl_tree_hits && fl_tree_nodes>fl_tree_writes && fl_tree_writes>0);
}
