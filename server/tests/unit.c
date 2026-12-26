#define FL_UNIT 1
#define FL_UNIT_PLAN 1
/* Tests compile the actual plugin source. Nothing is installed into a game. */
#include "../src/framelab.c"
#ifdef FL_BUNDLED_LOADING
static int mock_loading_owns_zip;
int fl_loading_owns_zip(void) {return mock_loading_owns_zip;}
#endif
#include "upstream.inc"
#include "../../core/tests/cache_p17.inc"
#include "stability117.inc"
#include "stability124.inc"
#include "spatial130.inc"
#include "order130.inc"
#include "treepairs140.inc"
#include "group140.inc"
#include "motion144.inc"
#include "spatial144.inc"
#include "sort144.inc"
#include "pairs144.inc"

static void test_options(void) {
    wchar_t folder[MAX_PATH],file[MAX_PATH];
    DWORD n=GetTempPathW(MAX_PATH,folder);
    if (!n || n>=MAX_PATH || !GetTempFileNameW(folder,L"flb",0,file)) {
        CHECK(0,"transient ini");return;
    }
    fl_context.process.client=1;
#ifdef FL_BUNDLED_LOADING
    for(int client=0;client<=1;++client){
        fl_context.process.client=client;
        mock_loading_owns_zip=0;
        int original=fl_config_at(file);
        CHECK((original&FL_ZIP)!=0,"FrameLab script loader is retained by default");
        mock_loading_owns_zip=1;
        CHECK(fl_config_at(file)==(original&~FL_ZIP),"V6 takes only script loading ownership");
        CHECK(WritePrivateProfileStringW(L"FrameLab",L"Features",L"262145",file),"override for V6");
        CHECK(fl_config_at(file)==1,"V6 ownership after Features override");
        mock_loading_owns_zip=0;
        CHECK(fl_config_at(file)==(FL_ZIP|1),"disabled V6 leaves the override intact");
        CHECK(WritePrivateProfileStringW(L"FrameLab",L"Features",NULL,file),"clear V6 override");
    }
    fl_context.process.client=1;
#endif
    CHECK(fl_config_at(file)==268435199 && !fl_physics_mode && fl_net_budget==5,"client safe default");
    CHECK(!fl_trace_cache && !fl_tag_index,"server-only defaults");
    CHECK(!fl_filter_enabled && !fl_roster_enabled,"no client AI shortcuts");
    fl_context.process.client=0;
    CHECK(fl_config_at(file)==33554175 && fl_trace_cache && fl_tag_index,"dedicated safe default");
#define SETOPT(key,v) CHECK(WritePrivateProfileStringW(L"FrameLab",L##key,L##v,file),"test option")
    CHECK(fl_status_enabled && fl_pairs_enabled && fl_groups_enabled,"dedicated feature defaults");
    CHECK(fl_filter_enabled && fl_roster_enabled,"guarded AI enabled by default");
    SETOPT("BrainQueue","0");
    CHECK(fl_config_at(file)>0 && fl_filter_enabled && !fl_roster_enabled,"disable queue alone");
    SETOPT("BrainQueue","-1");
    CHECK(fl_config_at(file)<0,"invalid queue value");
    SETOPT("BrainQueue","1");
    SETOPT("FindEntityFilter","0");
    CHECK(fl_config_at(file)>0 && !fl_filter_enabled && fl_roster_enabled,"disable find alone");
    SETOPT("FindEntityFilter","2");
    CHECK(fl_config_at(file)<0,"invalid find value");
    SETOPT("FindEntityFilter","1");
    SETOPT("FindEntities","0");
    CHECK(fl_config_at(file)>0 && !fl_filter_enabled && fl_roster_enabled,"find needs spatial support");
    SETOPT("FindEntities","1");
    SETOPT("FastMethods","0");
    CHECK(fl_config_at(file)>0 && !fl_filter_enabled && !fl_roster_enabled,"AI depends on leaf methods");
    SETOPT("FastMethods","1");
    SETOPT("BehaviourStatus","0");
    SETOPT("BulletTree","0");
    SETOPT("TagGroups","0");
    CHECK(fl_config_at(file)>0 && !fl_status_enabled && !fl_pairs_enabled && !fl_groups_enabled,"three independent opt outs");
    SETOPT("BehaviourStatus","3");
    CHECK(fl_config_at(file)<0,"invalid status flag");
    SETOPT("BehaviourStatus","1");
    SETOPT("BulletTree","3");
    CHECK(fl_config_at(file)<0,"invalid tree flag");
    SETOPT("BulletTree","1");
    SETOPT("TagGroups","3");
    CHECK(fl_config_at(file)<0,"invalid group flag");
    SETOPT("TagGroups","1");
    SETOPT("TraceCache","0");
    CHECK(fl_config_at(file)==33554175 && !fl_trace_cache && fl_tag_index,"host trace settings");
    SETOPT("TagIndex","0");
    CHECK(fl_config_at(file)==33554175 && !fl_tag_index,"disable tag filter");
    SETOPT("TraceCache","2");
    CHECK(fl_config_at(file)<0,"invalid trace setting");
    SETOPT("TraceCache","1");
    SETOPT("TagIndex","1");
    SETOPT("BulletStepMode","2");
    CHECK(fl_config_at(file)==33554431 && fl_physics_mode==2,"explicit upstream cap");
    SETOPT("Bullet","0");
    CHECK(!(fl_config_at(file)&(511|FL_DEFER|FL_DESER|FL_SLAB|FL_CACHE)),"safe cache prerequisite");
    SETOPT("LuaDispatch","0");
    CHECK(!(fl_config_at(file)&(FL_LUNA|FL_DIRECT)),"safe method prerequisite");
    SETOPT("ClientPacketBudgetMs","0");
    fl_context.process.client=1;
    CHECK(!(fl_config_at(file)&FL_FIFO),"disable packet limit");
    SETOPT("ClientPacketBudgetMs","7");
    CHECK((fl_config_at(file)&FL_FIFO) && fl_net_budget==7,"packet time");
    SETOPT("BulletStepMode","3");
    CHECK(fl_config_at(file)<0,"out of range step mode");
    SETOPT("BulletStepMode","1");
    SETOPT("FindEntities","true");
    CHECK(fl_config_at(file)<0,"reject non-numeric option");
    SETOPT("FindEntities","1");
    SETOPT("Features","0");
    CHECK(fl_config_at(file)==0,"sampling only");
    CHECK(!fl_filter_enabled && !fl_roster_enabled,"AI in monitor mode");
    CHECK(!fl_pairs_enabled && !fl_status_enabled && !fl_groups_enabled,"honor disabled prerequisites");
    SETOPT("Features","-1");
    CHECK(fl_config_at(file)<0,"invalid feature set");
#undef SETOPT
    fl_context.process.client=0;
    fl_net_budget=5;
    fl_physics_mode=0;
    CHECK(DeleteFileW(file),"INI cleanup");
}
static void test_physics_modes(void) {
    const float a=1.f/60.f,b=1.f/30.f;
    float mem[256]={0},*acc=mem+(0x170/4);
    *acc=.25f;
    CHECK(fl_limit_steps(0,mem,b,4,a,0,0)==4 && *acc==.25f,"stock physics intact");
    CHECK(fl_limit_steps(1,mem,b,4,a,0,0)==4 && *acc==.25f,"retain 60 Hz debt");
    CHECK(fl_limit_steps(1,mem,b,4,b,0,0)==4 && *acc==.25f,"retain 30 Hz debt");
    CHECK(fl_limit_steps(2,mem,b,4,a,0,0)==4 && *acc==.25f,"retain dedicated backlog");
    CHECK(fl_limit_steps(2,mem,b,4,b,1,1)==4 && *acc==.25f,"retain client backlog");
    *acc=0;
    CHECK(fl_limit_steps(1,mem,b,4,.015f,0,0)==4,"unknown rate intact");
    CHECK(fl_limit_steps(1,mem,b,4,a,0,0)==2,"two complete 60 Hz steps");
    CHECK(fl_limit_steps(1,mem,b,4,b,0,0)==1,"one 30 Hz step");
    CHECK(fl_limit_steps(2,mem,b,4,a,0,0)==4,"dedicated requires two");
    CHECK(fl_limit_steps(2,mem,b,4,a,1,0)==2,"local authority");
    CHECK(fl_limit_steps(2,mem,b,4,a,1,1)==4,"preserve remote prediction");
    CHECK(fl_limit_steps(2,mem,a,4,a,1,1)==1,"one complete remote step");
    CHECK(fl_limit_steps(2,NULL,b,4,a,0,0)==4,"no world");
    CHECK(fl_limit_steps(2,mem,NAN,4,a,0,0)==4,"unexpected time");
    CHECK(fl_limit_steps(2,mem,b,0,a,0,0)==0,"variable dt");
    *acc=NAN;
    CHECK(fl_limit_steps(2,mem,a,4,a,0,0)==4 && isnan(*acc),"invalid accumulator untouched");
    /* Compare min(requested, limit) against the game's caller-supplied cap.
       Includes double speed, large catch-up and fractional frame carry. */
    int cases=0,loss=0;
    const float deltas[]={a/2,a,b,b*2,b*4,b*8};
    for(int side=0;side<3;side++) for(int mode=0;mode<3;mode++)
    for(int hz=0;hz<2;hz++) for(int cap=1;cap<=8;cap++)
    for(int t=0;t<6;t++) for(int c=0;c<=12;c++){
        float fixed=hz?b:a,carry=fixed*c/4.f,dt=deltas[t];
        *acc=carry;
        int lim=fl_limit_steps(mode,mem,dt,cap,fixed,side!=0,side==2);
        int want=(int)((carry+dt)/fixed);
        if(*acc!=carry || lim>cap || (want<lim?want:lim)!=(want<cap?want:cap) ||
           ((t>=3 || carry>=fixed) && lim!=cap)) ++loss;
        ++cases;
    }
    printf("Physics precision: %d cases, %d differences\n",cases,loss);
    CHECK(!loss && cases==11232,"no additional substeps lost");
}
static void test_pace(void) {
    FlPacer p={0};
    int world=0,other=0;
    float now=0.f;
    double seconds=0,passed=0;
    uint32_t rng=0x13de526;
    for (int i=0;i<100000;i++) {
        float dt=(float)(xorshift32(&rng)%26500+1000)*1.e-6f;
        if (i%23==0) dt=0.093f;
        float step=fl_pace(&p,&world,dt,1.f,now,now,0);
        seconds+=dt;
        passed+=step;
        now+=step;
        if (now>=FL_TICK) now-=FL_TICK;
        CHECK(now>=0 && now<FL_TICK,"one tick maximum");
        CHECK(step>0 && step<=FL_TICK,"step sane");
        CHECK(fabs(seconds-passed-p.backlog-p.discarded)<0.00002,"time accounted");
    }
    CHECK(p.discarded==0 && p.throttled>0 && p.drained>0,"recoverable burst");
    for (int i=0;i<200;i++) fl_pace(&p,&world,.10f,1,0,0,0);
    CHECK(p.backlog<=FL_BUFFER && p.discarded==0 && p.recoveries>0,"persistent overload bounded");
    const int rates[]={60,30,29,25,20,15,10,8,5};
    for (unsigned r=0;r<sizeof(rates)/sizeof(rates[0]);r++) {
        FlPacer a={0};
        const float dt=1.f/rates[r];
        double input=0.,sent=0.;
        for (int j=0;j<10*rates[r];j++) {
            const float step=fl_pace(&a,&world,dt,1.f,0,0,0);
            input+=dt;sent+=step;
            CHECK(step>0 && step<=FL_STOCK_CAP && step<=dt+FL_TICK,"bounded catch-up");
            CHECK(a.backlog>=0 && a.backlog<=FL_BUFFER+1.e-6 && !a.discarded,"no growth or clipping");
            CHECK(fabs(input-sent-a.capped-a.backlog)<1.e-6,"stock budget conserved");
        }
        CHECK(fabs(input-sent-a.capped)<1.e-6,"steady input debt paid");
        CHECK((a.recoveries!=0)==(rates[r]<30),"overload detected");
        CHECK((a.capped>0)==(dt>FL_STOCK_CAP),"stock cap separate");
        printf("pacer %d Hz in=%.6f passed=%.6f pending=%.6f lost=%.6f capped=%.6f\n",
               rates[r],input,sent,a.backlog,a.discarded,a.capped);
        for(int j=0;j<60;j++) fl_pace(&a,&world,1.f/60,1,0,0,0);
        CHECK(!a.catching_up && a.backlog<1.e-7,"recovered after overload");
    }
    FlPacer mixed={0};
    for (int i=0;i<120000;i++) {
        const float dt=(xorshift32(&rng)%500000+1)*1.e-6f;
        const double debt=mixed.backlog;
        float d=fl_pace(&mixed,&world,dt,1,0,0,0);
        CHECK(d>0 && d<=FL_STOCK_CAP && mixed.backlog>=0 && mixed.backlog<=FL_BUFFER+1.e-6,
              "random sustained debt bounded");
        CHECK(fabs(debt+(dt>FL_STOCK_CAP?FL_STOCK_CAP:dt)-d-mixed.backlog)<1.e-9,
              "no tick lost across transitions");
    }
    fl_reset_pace(&p,&world);
    fl_pace(&p,&world,.08f,1,0,0,0);
    CHECK(fl_pace(&p,&world,.08f,1,0,0,1)==.08f && p.backlog==0 && p.cancelled>0,"pause");
    CHECK(!p.catching_up && !p.stalled && !p.stable,"pause resets control");
    fl_pace(&p,&world,.11f,1,0,0,0);
    CHECK(fl_pace(&p,&other,.01f,1,0,0,0)==.01f && p.backlog==0,"different sim");
    CHECK(fl_pace(&p,&other,.06f,.5f,0,0,0)==.06f,"slow motion preserved");
    CHECK(fl_pace(&p,&other,.06f,2.f,0,0,0)==.06f,"fast forward preserved");
    CHECK(fl_pace(&p,&other,0.f,1,0,0,0)==0,"zero delta");
    CHECK(isnan(fl_pace(&p,&other,NAN,1,0,0,0)),"bad delta unchanged");
    CHECK(fl_pace(&p,&other,.04f,1,0,FL_TICK,0)==.04f,"static reset");
    const float residual=nextafterf(FL_TICK,0.f);
    float d=fl_pace(&p,&other,FL_TICK,1,residual,0,0);
    CHECK(residual+d<2.f*FL_TICK,"roundoff guard");
}

static void test_activation(void) {
    CHECK(ds_plugin_sdk_version()==1,"sdk v1");
    CHECK(fl_known_game(0)<0 && fl_known_game(1)<0,"reject foreign processes");
    CHECK(!fl_known_host(),"reject unrelated hosts");
    CHECK(!ds_plugin_register_v1(NULL),"null service registry");
    ds_plugin_registration_v1 empty={0};
    CHECK(!ds_plugin_register_v1(&empty),"partial service registry");
    lua_State owner={0}, generator={0};
    fl_context.process.state=1; fl_context.vm.owner=&owner; fl_context.vm.abi=1; fl_context.process.client=0;
    SjMsvcBuildEntry cached={0};
    cached.build_ptr=&owner;
    sj_srv_anim_cache_store_build(&owner,&cached,&cached+1,0,0);
    int retained=0;
    CHECK(fl_space_open(&fl_space,&owner),"open world");
    fl_lua_event(0,NULL);
    CHECK(fl_context.vm.owner==&owner && fl_context.vm.abi==1,"new temporary worldgen state");
    fl_lua_event(2,&generator);
    fl_lua_event(1,&generator);
    CHECK(fl_context.vm.owner==&owner && fl_context.vm.abi==1,"unrelated close leaves game VM intact");
    CHECK(sj_srv_anim_cache_lookup_build(&owner,&cached,&cached+1,0,&retained)==&owner &&
          retained && fl_space.owner==&owner,"worldgen close preserves the owner");
    fl_lua_event(1,&owner);
    CHECK(!sj_srv_anim_cache_lookup_build(&owner,&cached,&cached+1,0,&retained) &&
          !retained && !fl_space.owner && !fl_space.bytes,"world teardown releases both caches");
    size_t freed=fl_space.released;
    fl_lua_event(1,&owner);
    CHECK(freed==fl_space.released && !fl_space.owner,"second close is inert");
    CHECK(fl_space_open(&fl_space,&generator),"next world can bind");
    fl_context.vm.owner=&generator;fl_context.vm.abi=1;
    fl_lua_event(1,&owner);
    CHECK(fl_space.owner==&generator && fl_context.vm.owner==&generator,"late close cannot retire the next owner");
    fl_lua_event(1,&generator);
    CHECK(fl_context.vm.owner==NULL && !fl_context.vm.abi,"closing actual game VM invalidates its registration");
    fl_context.process.state=0;
    CHECK(fl_plan_all(-1)==-5 && fl_plan_all(64)==-5 && fl_plan_all(32)==-5,"invalid configurations");
    uint8_t memory[128]={0},after[64]={1};
    g_srv_base=(uintptr_t)memory;
    g_srv_rvas=&g_sj_win64_rvas_srv_active;
    CHECK(!fl_stage(memory,after,65),"oversized change");
    CHECK(!fl_stage((void*)(g_srv_base+g_srv_rvas->access_end-1),after,3),"outside known image");
    CHECK(fl_stage(memory,after,4) && !fl_stage(memory+1,after,1),"overlap rejected");
    memory[1]=9;
    CHECK(!fl_commit() && memory[0]==0 && memory[1]==9,"mismatch preflight leaves data alone");
    fl_drop_plan();
    BYTE *page=VirtualAlloc(NULL,8192,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    if (page) {
        g_srv_base=(uintptr_t)page;
        DWORD old;
        CHECK(VirtualProtect(page,4096,PAGE_READONLY,&old),"set readonly");
        CHECK(fl_stage(page+4094,"abcd",4) && fl_count==2,"two-page data");
        CHECK(fl_stage(page+12,"ef",2),"shared page");
        CHECK(fl_commit() && !memcmp(page+4094,"abcd",4) && !memcmp(page+12,"ef",2),"staged publication");
        MEMORY_BASIC_INFORMATION info;
        CHECK(VirtualQuery(page,&info,sizeof(info)) && info.Protect==PAGE_READONLY,"data page protection restored");
        CHECK(VirtualQuery(page+4096,&info,sizeof(info)) && info.Protect==PAGE_READWRITE,"second page restored");
        fl_drop_plan();
        VirtualFree(page,0,MEM_RELEASE);
    } else CHECK(0,"test allocation");
}
/* Check both tables from the two local EXEs as data. The fake image is
 * never executed or published. Only game-specific plan validation runs. */
static int file_check(const wchar_t *path,int client) {
    FILE *f=_wfopen(path,L"rb");
    if (!f) return 0;
    fseek(f,0,SEEK_END);
    long bytes=ftell(f);
    rewind(f);
    uint8_t *file=malloc(bytes);
    if (!file || fread(file,1,bytes,f)!=(size_t)bytes) return 0;
    fclose(f);
    g_srv_rvas=client?&g_sj_win64_rvas_cli_active:&g_sj_win64_rvas_srv_active;
    if (bytes<(long)sizeof(IMAGE_DOS_HEADER)) return 0;
    const IMAGE_DOS_HEADER *dos=(const IMAGE_DOS_HEADER*)file;
    if (dos->e_magic!=IMAGE_DOS_SIGNATURE || dos->e_lfanew<0 ||
        (size_t)dos->e_lfanew+sizeof(IMAGE_NT_HEADERS64)>(size_t)bytes) return 0;
    IMAGE_NT_HEADERS64 *pe=(IMAGE_NT_HEADERS64*)(file+dos->e_lfanew);
    if (pe->Signature!=IMAGE_NT_SIGNATURE || pe->FileHeader.Machine!=IMAGE_FILE_MACHINE_AMD64 ||
        pe->FileHeader.SizeOfOptionalHeader!=sizeof(IMAGE_OPTIONAL_HEADER64) ||
        pe->OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
        (size_t)dos->e_lfanew+sizeof(*pe)+pe->FileHeader.NumberOfSections*sizeof(IMAGE_SECTION_HEADER)>(size_t)bytes) return 0;
    const uint32_t size=pe->OptionalHeader.SizeOfImage;
    if (size<g_srv_rvas->access_end || size>(256u<<20)) return 0;
    uint8_t *image=VirtualAlloc(NULL,size,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    if (!image) return 0;
    g_srv_base=(uintptr_t)image;
    CHECK(fl_map_readable(g_srv_base,g_srv_rvas->access_end),"live profile extent readable");
    DWORD saved,ignored;
    CHECK(VirtualProtect(image+4096,4096,PAGE_NOACCESS,&saved),"simulate missing page");
    CHECK(!fl_map_readable(g_srv_base,g_srv_rvas->access_end),"reject hole before reading signatures");
    CHECK(VirtualProtect(image+4096,4096,saved,&ignored),"restore synthetic page");
    CHECK(!fl_map_readable(g_srv_base,(size_t)size+1),"reject reads outside mapped allocation");
    IMAGE_SECTION_HEADER *section=IMAGE_FIRST_SECTION(pe);
    for (int i=0;i<pe->FileHeader.NumberOfSections;i++,section++) {
        if (section->SizeOfRawData && (size_t)section->VirtualAddress+section->SizeOfRawData<=size &&
            (size_t)section->PointerToRawData+section->SizeOfRawData<=(uint32_t)bytes)
            memcpy(image+section->VirtualAddress,file+section->PointerToRawData,section->SizeOfRawData);
    }
    /* Relocate only DIR64 data in an inert image. Never call a game function here. */
    IMAGE_DATA_DIRECTORY reloc=pe->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
    if(!reloc.Size || reloc.VirtualAddress>=size || reloc.Size>size-reloc.VirtualAddress) return 0;
    for(uint32_t offset=0;offset<reloc.Size;) {
        const IMAGE_BASE_RELOCATION *block=(const IMAGE_BASE_RELOCATION*)(image+reloc.VirtualAddress+offset);
        if(reloc.Size-offset<sizeof(*block) || block->SizeOfBlock<sizeof(*block) || block->SizeOfBlock>reloc.Size-offset) return 0;
        const uint16_t *items=(const uint16_t*)(block+1);
        for (size_t n=0;n<(block->SizeOfBlock-sizeof(*block))/2;n++) {
            if ((items[n]>>12)!=IMAGE_REL_BASED_DIR64) continue;
            uintptr_t pos=(uintptr_t)block->VirtualAddress+(items[n]&0xfffu);
            if (pos>size-8) return 0;
            uintptr_t ptr;
            memcpy(&ptr,image+pos,8);
            ptr+=g_srv_base-pe->OptionalHeader.ImageBase;
            memcpy(image+pos,&ptr,8);
        }
        offset+=block->SizeOfBlock;
    }
    g_srv_log=fl_log;
    free(file);
    uint8_t *copy=malloc(size);
    memcpy(copy,image,size);
    CHECK(fl_meter_signature(),"mandatory site matches");
    uintptr_t *slot=(uintptr_t*)(image+g_srv_rvas->bullet.ddw_vtable);
    *slot^=1;
    CHECK(!fl_meter_signature() && !fl_count,"moved vtable target refused before staging");
    *slot^=1;
    fl_audit_begin(client);
    int state=fl_plan_all(FL_ALL);
    fl_audit_end(state);
    printf("DST profile " FL_BUILD_TEXT " %s preflight=%d sites=%d\n",client?"host":"server",state,fl_count);
    CHECK(state==1 && fl_count>65,"all planned sites matched");
    const uint8_t *entry=image+g_srv_rvas->spatial.em_upd_ent_pos;
    CHECK(fl_em_site && fl_em_site->address==entry && fl_em_site->length==FL_EM_ENTRY_SIZE &&
          !fl_em_is_ours(entry),"joined movement requires an installed manager, not a pending one");
    CHECK(g_srv_spawn_prefab_ok,"stock error reporting entry verified");
    fl_drop_plan();
    image[g_srv_rvas->direct.fn_sim_call_lua]^=1;
    CHECK(fl_plan_all(FL_ALL)==1 && !g_srv_spawn_prefab_ok,"changed error reporter disables only fast spawn");
    fl_drop_plan();
    image[g_srv_rvas->direct.fn_sim_call_lua]^=1;
    CHECK(fl_plan_all(FL_ALL)==1 && g_srv_spawn_prefab_ok,"restored reporting path");
    CHECK(memcmp(image,copy,size)==0,"planning has no game side effects");
    fl_drop_plan();
    CHECK(fl_plan_all(FL_ALL & ~32)==1 && !fl_em_site && !fl_em_is_ours(entry),
          "movement optimization disabled means no joined dispatch");
    fl_drop_plan();
    if(!client){
        const unsigned calls[]={FL_RVA_TREE_CALL_A,FL_RVA_TREE_CALL_B,FL_RVA_TREE_CALL_C,FL_RVA_TREE_CALL_D};
        for(unsigned n=0;n<4;++n) {
            unsigned last=calls[n]+4;
            image[last]^=1;
            CHECK(fl_plan_all(FL_ALL)==-73,"unexpected traversal call declined");
            fl_drop_plan();
            image[last]^=1;
            CHECK(!memcmp(image,copy,size),"inconsistent traversal leaves a clean image");
        }
        fl_pairs_enabled=0;
        CHECK(fl_plan_all(FL_ALL)==1 && fl_count==103,"original pair traversal on opt-out");
        fl_drop_plan();
        fl_pairs_enabled=1;
        CHECK(fl_plan_all(FL_ALL)==1 && fl_count==107,"four verified server-only traversal calls");
        fl_drop_plan();
    }else{
        fl_pairs_enabled=0;
        CHECK(fl_plan_all(FL_ALL)==1 && fl_count==119,"client planning unchanged");
        fl_drop_plan();
        fl_pairs_enabled=1;
    }
    /* Test the shipped role against an inert relocated image. Flip one bit
     * in each planned byte in turn. A failed plan must publish nothing. */
    if (client==0) {
        const int flags=client?268435199:33554175;
        CHECK(fl_plan_all(flags)==1 && fl_count>65,"default signature plan");
        FlChange sites[256];
        int count=fl_count,attempts=0;
        memcpy(sites,fl_plan,sizeof(sites));
        fl_drop_plan();
        g_srv_log=NULL;
        for (int j=0;j<count;j++) {
            for (size_t off=0;off<sites[j].length;off++) {
                uint8_t *at=sites[j].address+off;
                *at^=1;
                int result=fl_plan_all(flags);
                if (result>=0) fprintf(stderr,"Accepted changed site %d byte %zu\n",j,off);
                CHECK(result<0,"modified site rejected");
                fl_drop_plan();
                *at^=1;
                CHECK(!fl_count && !g_srv_island && g_fastanim_tls_idx==TLS_OUT_OF_INDEXES &&
                      !memcmp(copy,image,size),"rejection preserved image and released plan");
                attempts++;
            }
        }
        /* Sites belonging only to a disabled feature are irrelevant. */
        image[g_srv_rvas->bullet.phys_setshape_dup+26]^=1;
        CHECK(fl_plan_all(flags&~8)==1,"disabled shape optimization does not block other sites");
        fl_drop_plan();
        image[g_srv_rvas->bullet.phys_setshape_dup+26]^=1;
        g_srv_log=fl_log;
        CHECK(fl_plan_all(flags)==1 && fl_count==count,"clean plan after negative tests");
        fl_drop_plan();
        printf("Compatibility regression: %d sites, %d one-bit changes\n",count,attempts);
    }
    /* Metadata and resources are not inputs to the signature plan. */
    image[0x80]^=1;
    CHECK(fl_plan_all(FL_ALL)==1 && fl_count>65,"unrelated metadata change accepted");
    fl_drop_plan();
    image[0x80]^=1;
    uintptr_t reg=0;
    for (unsigned i=0;i<SJ_DST_WIN64_LUNA_NCLASSES && !reg;i++)
        reg=g_srv_rvas->luna[i].reg_table_rva;
    CHECK(reg && reg<g_srv_rvas->access_end-sizeof(SjLunaReg),"has a registration table");
    SjLunaReg *row=(SjLunaReg*)(image+reg);
    const char *original_name=row->name;
    row->name=NULL;
    CHECK(fl_plan_all(FL_ALL)==-9 && !fl_count,"empty method table rejected");
    fl_drop_plan();
    row->name=(const char*)(image+size);
    CHECK(fl_plan_all(FL_ALL)==-9 && !fl_count,"invalid method table stopped before patching");
    fl_drop_plan();
    row->name=original_name;
    const int groups[]={255|FL_DEFER|FL_DESER|FL_SLAB|FL_CACHE,512,FL_MATH,FL_ENT,
         FL_SPATIAL|FL_CACHE,FL_LUNA|FL_DIRECT,FL_DIRECT,FL_ZIP,FL_ANIM,FL_PROXY,
         FL_NET|FL_VIS,FL_NV,FL_BLOOM,FL_UNIFORM,FL_FIFO};
    const int all=client?268435199:33554175;
    for(size_t i=0;i<sizeof(groups)/sizeof(groups[0]);i++) {
        int selected=all&~groups[i];
        int subset=fl_plan_all(selected);
        if (subset!=1) fprintf(stderr,"subset %zu: state=%d\n",i,subset);
        CHECK(subset==1,"each config group optional");
        fl_drop_plan();
    }
    CHECK(fl_plan_all(0)==1 && fl_count==2,"only measurement hooks");
    fl_drop_plan();
    image[g_srv_rvas->direct.fn_fol_stop+15]^=1;
    CHECK(fl_plan_all(FL_ALL)==-29,"FollowSymbol mismatch at final signature byte");
    fl_drop_plan();
    image[g_srv_rvas->bullet.sync_motion_states]^=1;
    CHECK(fl_plan_resilient(FL_ALL)==1 && fl_retry_count==2 &&
          fl_disabled_mask==(128|FL_DIRECT) && (fl_context.process.flags&FL_SPATIAL) && (fl_context.process.flags&FL_NET) &&
          !(fl_context.process.flags&FL_DIRECT) && !g_srv_direct_verified && !g_srv_phys_update_active_hooked,
          "two independent faults only disable the affected groups");
    fl_drop_plan();
    image[g_srv_rvas->bullet.sync_motion_states]^=1;
    image[g_srv_rvas->direct.fn_fol_stop+15]^=1;
    image[g_srv_rvas->bullet.step_sim]^=1;
    CHECK(fl_plan_resilient(FL_ALL)==-10 && !fl_count,"shared meter is mandatory");
    CHECK(!fl_meter_signature(),"changed mandatory bytes refused before staging");
    CHECK(fl_plan_all(767)==-10,"incompatible physics is refused");
    fl_drop_plan();
    image[g_srv_rvas->bullet.step_sim]^=1;
    image[g_srv_rvas->bullet.sync_motion_states]^=1;
    CHECK(fl_plan_all(767)==-17 && fl_count>10,"late conflict refused");
    fl_drop_plan();
    image[g_srv_rvas->bullet.sync_motion_states]^=1;
    CHECK(memcmp(image,copy,size)==0,"conflict left original code");
    VirtualFree(image,0,MEM_RELEASE);
    free(copy);
    return 1;
}
#if FL_GAME_BUILD != 765779
#include "layout768513.inc"
#endif

#include "../../profiles/regression.inc"
/* Concurrent first publication, all four size classes and cross-thread free.
 * Hold distinct live allocations until every producer has completed. */
enum { slab_threads=8, slab_items=1536 };
static void *slab_live[slab_threads][slab_items];
static DWORD WINAPI slab_worker(void *arg) {
    unsigned id=(unsigned)(uintptr_t)arg;
    for (unsigned i=0;i<slab_items;i++) {
        size_t n=64u<<((i+id)&3u);
        unsigned char *p=sj_srv_bt_slab_alloc(n,64);
        if(!p || ((uintptr_t)p&63u))return 1;
        memset(p,(unsigned char)(1+id),n);
        slab_live[id][i]=p;
    }
    return 0;
}
static void test_slab_workers(void) {
    HANDLE threads[slab_threads]={0};
    for(unsigned i=0;i<slab_threads;i++){
        threads[i]=CreateThread(NULL,0,slab_worker,(void *)(uintptr_t)i,0,NULL);
        CHECK(threads[i]!=NULL,"slab launch");
    }
    for(unsigned i=0;i<slab_threads;i++)if(threads[i]){
        DWORD code=1;
        if(WaitForSingleObject(threads[i],10000)!=WAIT_OBJECT_0)exit(3);
        CHECK(GetExitCodeThread(threads[i],&code)&&!code,"slab worker");
        CloseHandle(threads[i]);
    }
    for(unsigned i=0;i<slab_threads;i++)for(unsigned j=0;j<slab_items;j++){
        const unsigned cls=(j+i)&3u;
        unsigned char *p=slab_live[i][j];
        uintptr_t off=(uintptr_t)p-(uintptr_t)sj_srv_bt_slab_ensure_arena();
        CHECK(p && (off>>SJ_BT_SLAB_CLASS_SHIFT)==cls &&
              p[0]==i+1 && p[(64u<<cls)-1]==i+1,"slab ownership and size");
        sj_srv_bt_slab_free(p);
    }
    for(unsigned i=0;i<4;i++){
        size_t n=64u<<i, used=g_bt_class[i].bump;
        void *p=sj_srv_bt_slab_alloc(n,64);
        CHECK(p&&used==g_bt_class[i].bump&&used<=g_bt_class[i].committed,"slab reuse");
        sj_srv_bt_slab_free(p);
    }
    void *foreign=sj_srv_bt_slab_alloc(1024,128);
    CHECK(foreign&&!((uintptr_t)foreign&127),"non-slab fallback");
    sj_srv_bt_slab_free(foreign);
    puts("Bullet arena: 8 workers, 12288 live slots, cross-thread frees, reuse and fallback");
}
int wmain(int argc,wchar_t **argv) {
    if(argc==4 && !wcscmp(argv[3],L"--audit-plan")) {fl_audit_requested=1; --argc;}
    setvbuf(stdout,NULL,_IONBF,0);
    test_slab_workers();
    fl_upstream_tests();
    fl_test_p17();
    fl_guard_tests();
    fl_groups_enabled=1;
    test_index_130();
    test_order130();
    CHECK(fl_ai_prefix(NULL)==0 && fl_ai_roster(NULL)==-1,"AI must decline an absent VM");
    uint64_t prior_hints=fl_brain_hints;
    fl_prefetch_brains(NULL);
    CHECK(prior_hints==fl_brain_hints,"no prefetch on an absent VM");
    test_treepairs();
    test_groups_140();
    test_motion144();
    test_spatial144();
    test_sort144();
    test_pairs144();
    test_stability117();
    test_stability124();
#if FL_GAME_BUILD != 765779
    test_layout768513();
#endif
    test_options();
    test_physics_modes();
    test_pace();
    test_activation();
    fl_pairs_enabled=1;
    if(argc==2 && !wcscmp(argv[1],L"--kernels")){
        printf("%d kernel checks, %d failed (no executable checks requested)\n",g_tests_run,g_tests_failed);
        return g_tests_failed?1:0;
    }
    CHECK(argc==3,"supply the server and client images to run the signature tests");
    if (argc==3) {
        CHECK(file_check(argv[1],0),"read server");
        CHECK(file_check(argv[2],1),"read client");
    }
    printf("%d kernel/preflight checks, %d failed\n",g_tests_run,g_tests_failed);
    return g_tests_failed?1:0;
}
