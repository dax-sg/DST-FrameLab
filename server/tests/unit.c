#define FL_UNIT 1
/* Tests compile the actual plugin source. Nothing is installed into a game. */
#include "../src/framelab.c"
#include "upstream.inc"
#include "stability117.inc"
#include "stability124.inc"
#include "spatial130.inc"
#include "order130.inc"
#include "treepairs140.inc"
#include "group140.inc"

static void test_options(void) {
    wchar_t folder[MAX_PATH],file[MAX_PATH];
    DWORD n=GetTempPathW(MAX_PATH,folder);
    if (!n || n>=MAX_PATH || !GetTempFileNameW(folder,L"flb",0,file)) {
        CHECK(0,"transient ini");return;
    }
    fl_client=1;
    CHECK(fl_config_at(file)==268435199 && !fl_physics_mode && fl_net_budget==5,"client safe default");
    CHECK(!fl_trace_cache && !fl_tag_index,"server-only defaults");
    fl_client=0;
    CHECK(fl_config_at(file)==33554175 && fl_trace_cache && fl_tag_index,"dedicated safe default");
#define SETOPT(key,v) CHECK(WritePrivateProfileStringW(L"FrameLab",L##key,L##v,file),"test option")
    CHECK(fl_status_enabled && fl_pairs_enabled && fl_groups_enabled,"dedicated feature defaults");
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
    fl_client=1;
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
    CHECK(!fl_pairs_enabled && !fl_status_enabled && !fl_groups_enabled,"honor disabled prerequisites");
    SETOPT("Features","-1");
    CHECK(fl_config_at(file)<0,"invalid feature set");
#undef SETOPT
    fl_client=0;
    fl_net_budget=5;
    fl_physics_mode=0;
    CHECK(DeleteFileW(file),"INI cleanup");
}
static void test_physics_modes(void) {
    const float a=1.f/60.f,b=1.f/30.f;
    float mem[256]={0},*acc=mem+(0x170/4);
    *acc=.25f;
    CHECK(fl_limit_steps(0,mem,b,4,a,0,0)==4 && *acc==.25f,"stock physics intact");
    CHECK(fl_limit_steps(1,mem,b,4,a,0,0)==2 && *acc==.25f,"two 60 Hz steps");
    CHECK(fl_limit_steps(1,mem,b,4,b,0,0)==1 && *acc==.25f,"one 30 Hz step");
    CHECK(fl_limit_steps(1,mem,b,4,.015f,0,0)==4,"unknown rate intact");
    CHECK(fl_limit_steps(2,mem,b,4,a,0,0)==1 && *acc==a,"strict dedicated mode");
    *acc=.25f;
    CHECK(fl_limit_steps(2,mem,b,4,b,1,1)==4 && *acc==.25f,"unrelated client step");
    CHECK(fl_limit_steps(2,mem,b,4,a,1,0)==2 && *acc==a,"local authority");
    CHECK(fl_limit_steps(2,mem,b,4,a,1,1)==1,"remote client");
    CHECK(fl_limit_steps(2,NULL,b,4,a,0,0)==4,"no world");
    CHECK(fl_limit_steps(2,mem,NAN,4,a,0,0)==4,"unexpected time");
    CHECK(fl_limit_steps(2,mem,b,0,a,0,0)==0,"variable dt");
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
    CHECK(p.backlog<=FL_BUFFER && p.discarded>0,"persistent overload bounded");
    CHECK(fl_pace(&p,&world,.08f,1,0,0,1)==.08f && p.backlog==0 && p.cancelled>0,"pause");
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
    fl_state=1; fl_owner=&owner; fl_abi=1; fl_client=0;
    fl_lua_event(0,NULL);
    CHECK(fl_owner==&owner && fl_abi==1,"new temporary worldgen state");
    fl_lua_event(2,&generator);
    fl_lua_event(1,&generator);
    CHECK(fl_owner==&owner && fl_abi==1,"unrelated close leaves game VM intact");
    fl_lua_event(1,&owner);
    CHECK(fl_owner==NULL && !fl_abi,"closing actual game VM invalidates its registration");
    fl_state=0;
    CHECK(fl_plan_all(-1)==-5 && fl_plan_all(64)==-5 && fl_plan_all(32)==-5,"invalid configurations");
    uint8_t memory[128]={0},after[64]={1};
    g_srv_base=(uintptr_t)memory;
    g_srv_rvas=&g_sj_win64_rvas_srv_765779;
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
    g_srv_rvas=client?&g_sj_win64_rvas_cli_765779:&g_sj_win64_rvas_srv_765779;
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
    int state=fl_plan_all(FL_ALL);
    printf("DST profile 765779 %s preflight=%d sites=%d\n",client?"host":"server",state,fl_count);
    CHECK(state==1 && fl_count>65,"all planned sites matched");
    CHECK(memcmp(image,copy,size)==0,"planning has no game side effects");
    fl_drop_plan();
    if(!client){
        const unsigned calls[]={0x3919f5u,0x391a09u,0x391bf3u,0x391c11u};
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
    image[g_srv_rvas->direct.fn_fol_stop+15]^=1;
    image[g_srv_rvas->bullet.step_sim]^=1;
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
int wmain(int argc,wchar_t **argv) {
    setvbuf(stdout,NULL,_IONBF,0);
    fl_upstream_tests();
    fl_groups_enabled=1;
    test_index_130();
    test_order130();
    test_treepairs();
    test_groups_140();
    test_stability117();
    test_stability124();
    test_options();
    test_physics_modes();
    test_pace();
    test_activation();
    fl_pairs_enabled=1;
    CHECK(argc==3,"supply the server and client images to run the signature tests");
    if (argc==3) {
        CHECK(file_check(argv[1],0),"read server");
        CHECK(file_check(argv[2],1),"read client");
    }
    printf("%d kernel/preflight checks, %d failed\n",g_tests_run,g_tests_failed);
    return g_tests_failed?1:0;
}
