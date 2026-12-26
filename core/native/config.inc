/* A single module-relative INI. Nothing in a save or bin64 is edited. */
extern IMAGE_DOS_HEADER __ImageBase;
#ifdef FL_BUNDLED_LOADING
extern int fl_loading_owns_zip(void);
#endif
static int fl_physics_mode;
static int fl_trace_cache;
#if FL_ROLE_CLIENT
static int fl_batch_allowed;
#else
static int fl_filter_enabled,fl_roster_enabled;
static int fl_status_enabled,fl_pairs_enabled;
#endif
static int fl_net_budget=5;
static int fl_option(const wchar_t *file,const wchar_t *key,int fallback,int maximum) {
    if(!file)return fallback;
    wchar_t value[24];
    if (!GetPrivateProfileStringW(L"FrameLab",key,L"",value,24,file)) return fallback;
    wchar_t *end=NULL;
    long parsed=wcstol(value,&end,10);
    return end && !*end && end!=value && parsed>=0 && parsed<=maximum ? (int)parsed : -1;
}
static int fl_config_at(const wchar_t *path) {
    static const struct { const wchar_t *option; int bits; } rows[]={
        {L"Bullet",255|FL_DEFER|FL_DESER|FL_SLAB},
        {L"FramePacing",512},
        {L"MatrixAndHash",FL_MATH},
        {L"EntityUpdates",FL_ENT},
        {L"FindEntities",FL_SPATIAL|FL_CACHE},
        {L"LuaDispatch",FL_LUNA},
        {L"FastMethods",FL_DIRECT},
        {L"ScriptCache",FL_ZIP},
        {L"Animation",FL_ANIM},
        {L"ProxyCalls",FL_PROXY},
        {L"ReplicaSerialization",FL_NET|FL_VIS},
        {L"NetworkVariables",FL_NV},
        {L"BloomCull",FL_BLOOM},
        {L"ShaderUniforms",FL_UNIFORM}
    };
    int flags=0;
    for (size_t i=0;i<sizeof(rows)/sizeof(rows[0]);i++) {
        int on=fl_option(path,rows[i].option,1,1);
        if (on<0) return -1;
        if (on) flags|=rows[i].bits;
    }
#if FL_ROLE_CLIENT
    fl_context.process.render_fast=fl_option(path,L"FastRender",1,1);
    if (fl_context.process.render_fast<0) return -1;
    fl_batch_allowed=fl_option(path,L"AnimationBatch",1,1);
    if(fl_batch_allowed<0)return -1;
#else
    fl_filter_enabled=fl_option(path,L"FindEntityFilter",1,1);
    fl_roster_enabled=fl_option(path,L"BrainQueue",1,1);
    if(fl_filter_enabled<0 || fl_roster_enabled<0)return -1;
    fl_groups_enabled=fl_option(path,L"TagGroups",1,1);
    if (fl_groups_enabled<0) return -1;
    fl_pairs_enabled=fl_option(path,L"BulletTree",1,1);
    fl_status_enabled=fl_option(path,L"BehaviourStatus",1,1);
    if(fl_pairs_enabled<0 || fl_status_enabled<0)return -1;
#endif
    fl_trace_cache=fl_option(path,L"TraceCache",1,1);
    fl_tag_index=fl_option(path,L"TagIndex",1,1);
    if (fl_trace_cache<0 || fl_tag_index<0) return -1;
    fl_net_budget=fl_option(path,L"ClientPacketBudgetMs",5,100);
    fl_physics_mode=fl_option(path,L"BulletStepMode",0,2);
    if (fl_net_budget<0 || fl_physics_mode<0) return -1;
    if (fl_net_budget) flags|=FL_FIFO;
    if (!(flags&FL_LUNA)) flags&=~FL_DIRECT;
    if (!(flags&32)) flags&=~FL_CACHE;
    if (fl_physics_mode && (flags&1)) flags|=256;
    /* The isolated regression runner can request an exact subset. */
    flags=fl_option(path,L"Features",flags,FL_ALL);
    if(flags<0) return -1;
#if FL_ROLE_CLIENT
    if(!fl_context.process.client || !(flags&FL_ANIM) || !(flags&FL_UNIFORM)) fl_batch_allowed=0;
    if(!fl_context.process.client || !(flags&FL_LUNA)) fl_trace_cache=0;
    if(!fl_context.process.client || !(flags&FL_LUNA) || !(flags&FL_SPATIAL) || !(flags&FL_CACHE)) fl_tag_index=0;
    if(!fl_context.process.client || !(flags&(FL_BLOOM|FL_UNIFORM))) fl_context.process.render_fast=0;
#else
    if(fl_context.process.client || !(flags&FL_LUNA) || !(flags&FL_DIRECT)) {
        fl_filter_enabled=0;
        fl_roster_enabled=0;
    }
    if(!(flags&FL_SPATIAL))fl_filter_enabled=0;
    if(fl_context.process.client || !(flags&1))fl_pairs_enabled=0;
    if(fl_context.process.client || !(flags&FL_LUNA))fl_status_enabled=0;
    if(fl_context.process.client || !(flags&FL_LUNA)) fl_trace_cache=0;
    if(fl_context.process.client || !(flags&FL_SPATIAL) || !(flags&FL_CACHE)) fl_tag_index=0;
    if(!fl_tag_index) fl_groups_enabled=0;
#endif
    if(!fl_context.process.client) flags&=~(FL_BLOOM|FL_UNIFORM|FL_FIFO);
#ifdef FL_BUNDLED_LOADING
    /* Apply after the Features override as both loaders share a script entry. */
    if((flags&FL_ZIP) && ((fl_context.process.compat&FL_COMPAT_EXTERNAL_LOAD) || fl_loading_owns_zip())) flags&=~FL_ZIP;
#endif
    return flags;
}
static int fl_config(void) {
    wchar_t path[2048];
    DWORD n=GetModuleFileNameW((HMODULE)&__ImageBase,path,2048);
    if (!n || n>=2016) return -1;
    wchar_t *p=wcsrchr(path,L'\\');
    if (!p) return -1;
    wcscpy(p+1,L"framelab.ini");
    /* Normal Workshop installs have no optional INI. One existence
       check replaces the repeated profile reads for this startup. */
    if(GetFileAttributesW(path)==INVALID_FILE_ATTRIBUTES && GetLastError()==ERROR_FILE_NOT_FOUND)
        return fl_config_at(NULL);
    return fl_config_at(path);
}
