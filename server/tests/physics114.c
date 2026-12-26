/* Tests adapted from StarveJIT 1.1.4 by f1sherb0y and contributors.
   MIT. See licenses/StarveJIT.txt. Use FrameLab code and a trusted DS VM. */
#define FL_UNIT 1
#define FL_PACKET_TEST 1
#include "../src/framelab.c"
static lua_State *(*lab_new)(void);
static void (*lab_close)(lua_State *);
static void (*lab_libs)(lua_State *);
static int (*lab_loadstring)(lua_State *,const char *);
static int setup_vm(const wchar_t *path){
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
  fl_context.vm.abi=1; fl_context.vm.owner=L; fl_context.vm.thread=GetCurrentThreadId();fl_context.process.state=1;
  return L;
}
#define luaL_newstate lab_create
#define luaL_openlibs lab_libs
#define lua_close lab_close
#define luaL_loadstring lab_loadstring
typedef struct SjSrvUtPhysMockFns {
  void (*fol_set_offset)(void *comp, const float v[3]);
  void (*phys_set_pos)(void *comp, const float pos[3], uint8_t flag);
  void (*phys_clr_hist)(void *comp);
  void (*phys_set_active)(void *comp, uint8_t en);
  void (*phys_set_dontrem)(void *comp, uint8_t en);
  void (*phys_set_shape)(void *comp, int32_t shape_type, float r, float h);
  void (*phys_orig_update_active)(void *comp, uint8_t notify_lua);
  int   update_active_hooked;
} SjSrvUtPhysMockFns;

static SjWin64EngineRvas g_srv_ut_mock_rvas;

SJ_SRV_API void sj_srv_ut_setup_phys_mocks(const SjSrvUtPhysMockFns *fns)
{
  sj_srv_pw_ro_reset();
  g_srv_phys_suppress_wake_lua = 0;
  g_srv_phys_in_direct_bridge = 0;
  if (!fns) {
    g_srv_rvas = &g_sj_win64_rvas_srv_active;
    g_srv_base = 0;
    g_orig_srv_phys_update_active = NULL;
    g_srv_phys_update_active_hooked = 0;
    return;
  }
  memset(&g_srv_ut_mock_rvas, 0, sizeof(g_srv_ut_mock_rvas));
  g_srv_ut_mock_rvas.direct.fn_fol_set_offset = (uintptr_t)fns->fol_set_offset;
  g_srv_ut_mock_rvas.direct.fn_phys_set_pos   = (uintptr_t)fns->phys_set_pos;
  g_srv_ut_mock_rvas.direct.fn_phys_clr_hist  = (uintptr_t)fns->phys_clr_hist;
  g_srv_ut_mock_rvas.direct.fn_phys_set_active  = (uintptr_t)fns->phys_set_active;
  g_srv_ut_mock_rvas.direct.fn_phys_set_dontrem = (uintptr_t)fns->phys_set_dontrem;
  g_srv_ut_mock_rvas.direct.fn_phys_set_shape   = (uintptr_t)fns->phys_set_shape;
  g_srv_rvas = &g_srv_ut_mock_rvas;
  g_srv_base = 0;
  g_orig_srv_phys_update_active = fns->phys_orig_update_active;
  g_srv_phys_update_active_hooked = fns->update_active_hooked ? 1 : 0;
}

SJ_SRV_API void sj_srv_ut_call_phys_update_active_hook(void *comp, uint8_t notify_lua)
{
  sj_srv_phys_update_active_hook(comp, notify_lua);
}

SJ_SRV_API int sj_srv_ut_phys_can_skip_wake_readonly(const uint8_t *comp)
{
  return sj_srv_phys_can_skip_wake_readonly(comp);
}

SJ_SRV_API int32_t sj_srv_ut_dir_fol_set_offset(void *proxy, double x, double y, double z)
{
  return sj_srv_dir_fol_set_offset(proxy, x, y, z);
}

SJ_SRV_API int32_t sj_srv_ut_dir_phys_teleport(void *proxy, double x, double y, double z)
{
  return sj_srv_dir_phys_teleport(proxy, x, y, z);
}

SJ_SRV_API int32_t sj_srv_ut_dir_phys_set_active(void *proxy, int32_t b)
{
  return sj_srv_dir_phys_set_active(proxy, b);
}

SJ_SRV_API int32_t sj_srv_ut_dir_phys_set_dontrem(void *proxy, int32_t b)
{
  return sj_srv_dir_phys_set_dontrem(proxy, b);
}

SJ_SRV_API int32_t sj_srv_ut_dir_phys_set_sphere(void *proxy, double r)
{
  return sj_srv_dir_phys_set_sphere(proxy, r);
}

SJ_SRV_API int32_t sj_srv_ut_dir_phys_set_capsule(void *proxy, double r, double h)
{
  return sj_srv_dir_phys_set_capsule(proxy, r, h);
}

SJ_SRV_API int32_t sj_srv_ut_dir_phys_set_cylinder(void *proxy, double r, double h)
{
  return sj_srv_dir_phys_set_cylinder(proxy, r, h);
}
static int g_tests_run=0,g_tests_failed=0;
#define CHECK(cond, msg) do { g_tests_run++; if (!(cond)) {fprintf(stderr, "FAIL [%d] %s\n",__LINE__,msg); ++g_tests_failed;} } while(0)
static void   *g_sb_fol_comp = NULL;
static float   g_sb_fol_v[3] = { 0.0f, 0.0f, 0.0f };
static int     g_sb_fol_calls = 0;

static void sb_mock_fol_set_offset(void *comp, const float v[3])
{
  g_sb_fol_calls++;
  g_sb_fol_comp = comp;
  g_sb_fol_v[0] = v[0];
  g_sb_fol_v[1] = v[1];
  g_sb_fol_v[2] = v[2];
}

static int   g_sb_tp_pos_calls = 0;
static int   g_sb_tp_clr_calls = 0;
static float g_sb_tp_last_pos[3] = { 0.0f, 0.0f, 0.0f };

static void sb_mock_phys_set_pos(void *comp, const float pos[3], uint8_t flag)
{
  (void)comp;
  (void)flag;
  g_sb_tp_pos_calls++;
  g_sb_tp_last_pos[0] = pos[0];
  g_sb_tp_last_pos[1] = pos[1];
  g_sb_tp_last_pos[2] = pos[2];
}

static void sb_mock_phys_clr_hist(void *comp)
{
  (void)comp;
  g_sb_tp_clr_calls++;
}

static int     g_sb_orig_upd_calls = 0;
static uint8_t g_sb_orig_upd_last_notify = 0xffu;
static int     g_sb_orig_upd_lua_wakes = 0;
static int     g_sb_orig_upd_lua_sleeps = 0;
static uint8_t g_sb_fake_bp_handle[64];
static uint8_t g_sb_new_body_storage[0x120];
static int     g_sb_set_active_calls = 0;
static int     g_sb_set_dontrem_calls = 0;
static int     g_sb_set_shape_calls = 0;
static int32_t g_sb_last_shape_type = -1;
static float   g_sb_last_shape_r = 0.0f;
static float   g_sb_last_shape_h = 0.0f;

/* Simulates Klei cPhysicsComponent::UpdateActiveState (srv 0x09a040 / cli 0x0a5850) */
static void sb_mock_orig_update_active(void *comp_v, uint8_t notify_lua)
{
  uint8_t *comp = (uint8_t *)comp_v;
  uint8_t *body = *(uint8_t **)(comp + 0xb8);
  int want;
  g_sb_orig_upd_calls++;
  g_sb_orig_upd_last_notify = notify_lua;
  if (!body) return;
  want = sj_srv_phys_should_be_active(comp);
  if (want) {
    if (*(void **)(body + 0xc8) != NULL) return;
    *(void **)(body + 0xc8) = g_sb_fake_bp_handle;
    if (notify_lua) g_sb_orig_upd_lua_wakes++;
  } else {
    if (*(void **)(body + 0xc8) == NULL) return;
    *(void **)(body + 0xc8) = NULL;
    if (notify_lua) g_sb_orig_upd_lua_sleeps++;
  }
}

/* Simulates Klei cPhysicsComponent::SetActive (srv 0x09a480 / cli 0x0a5cc0) */
static void sb_mock_phys_set_active(void *comp_v, uint8_t en)
{
  uint8_t *comp = (uint8_t *)comp_v;
  g_sb_set_active_calls++;
  if (comp[0xe4] == en) return;
  comp[0xe4] = en;
  sj_srv_ut_call_phys_update_active_hook(comp, 1u);
}

/* Simulates Klei cPhysicsComponent::SetDontRemoveOnSleep (srv 0x09a4b0 / cli 0x0a5cf0) */
static void sb_mock_phys_set_dontrem(void *comp_v, uint8_t en)
{
  uint8_t *comp = (uint8_t *)comp_v;
  g_sb_set_dontrem_calls++;
  comp[0xe5] = en;
  sj_srv_ut_call_phys_update_active_hook(comp, 1u);
}

/* Simulates Klei cPhysicsComponent::SetShape (srv 0x09b610 / cli 0x0a6f50) */
static void sb_mock_phys_set_shape(void *comp_v, int32_t shape_type, float r, float h)
{
  uint8_t *comp = (uint8_t *)comp_v;
  uint8_t *old_body = *(uint8_t **)(comp + 0xb8);
  uint8_t notify_lua = (!old_body || *(void **)(old_body + 0xc8) != NULL) ? 1u : 0u;
  g_sb_set_shape_calls++;
  g_sb_last_shape_type = shape_type;
  g_sb_last_shape_r = r;
  g_sb_last_shape_h = h;
  memset(g_sb_new_body_storage, 0, sizeof(g_sb_new_body_storage));
  *(void **)(comp + 0xb8) = g_sb_new_body_storage; /* new body has bpHandle == NULL */
  sj_srv_ut_call_phys_update_active_hook(comp, notify_lua);
}

static int g_sb_jit_interp_fallbacks = 0;

static int sb_mock_jit_thunk(lua_State *L)
{
  g_sb_jit_interp_fallbacks++;
  (void)L;
  return 0;
}

static void test_stream_b_follower_abi_and_phys_opt64a(void)
{
  SjSrvUtPhysMockFns mf;
  uint8_t proxy[0x30], comp[0x100], tr[0x200], ent[0x200], sim[0x100], em[0x2a0], body[0x120];
  uint8_t parent_dummy[0x40];

  printf("[35] Testing STARVEJIT-N (Follower::SetOffset ABI) & STARVEJIT-G (Opt 64A Physics)...\n");

  memset(&mf, 0, sizeof(mf));
  mf.fol_set_offset          = sb_mock_fol_set_offset;
  mf.phys_set_pos            = sb_mock_phys_set_pos;
  mf.phys_clr_hist           = sb_mock_phys_clr_hist;
  mf.phys_set_active         = sb_mock_phys_set_active;
  mf.phys_set_dontrem        = sb_mock_phys_set_dontrem;
  mf.phys_set_shape          = sb_mock_phys_set_shape;
  mf.phys_orig_update_active = sb_mock_orig_update_active;
  mf.update_active_hooked    = 1;
  sj_srv_ut_setup_phys_mocks(&mf);

  memset(proxy, 0, sizeof(proxy));
  memset(comp, 0, sizeof(comp));
  memset(tr, 0, sizeof(tr));
  memset(ent, 0, sizeof(ent));
  memset(sim, 0, sizeof(sim));
  memset(em, 0, sizeof(em));
  memset(body, 0, sizeof(body));
  *(void **)(proxy + 0x08) = comp;

  /* --- 35A: STARVEJIT-N Follower::SetOffset const float v[3] pointer ABI --- */
  g_sb_fol_calls = 0;
  g_sb_fol_comp = NULL;
  CHECK(sj_srv_ut_dir_fol_set_offset(proxy, 1.5, -2.25, 3.75) == 0,
        "Follower::SetOffset returns 0");
  CHECK(g_sb_fol_calls == 1 && g_sb_fol_comp == (void *)comp,
        "Follower::SetOffset passes comp in RCX");
  CHECK(g_sb_fol_v[0] == 1.5f && g_sb_fol_v[1] == -2.25f && g_sb_fol_v[2] == 3.75f,
        "Follower::SetOffset passes const float v[3] via RDX with exact values");

  /* --- 35B: STARVEJIT-G Physics::Teleport !isfinite guard --- */
  *(void **)(comp + 0x68) = tr;
  *(void **)(tr + 0x18)   = ent;
  *(void **)(ent + 0xf0)  = sim;
  *(void **)(sim + 0x78)  = em;
  ent[0x1c9] = 1;  /* registered */
  em[FL_EM_SLEEP]  = 1;  /* sleep enabled */
  /* Local position is still zero after detaching. The small movement is
     measured relative to the current world position. */
  *(float *)(tr + 0x50) = 10.0f;
  *(float *)(tr + 0x54) = 0.0f;
  *(float *)(tr + 0x58) = 20.0f;

  g_sb_tp_pos_calls = 0;
  g_sb_tp_clr_calls = 0;
  /* A follower may synchronously call back into Lua. Deopt before writes. */
  *(void **)(ent + 0xe0) = tr;
  CHECK(sj_srv_ut_dir_phys_teleport(proxy, 10.25, 0.0, 20.25)==-1 &&
        !g_sb_tp_pos_calls && !g_sb_tp_clr_calls,"followers protect physics teleport");
  *(void **)(proxy + 0x08) = tr;
  CHECK(sj_srv_dir_tr_set_pos(proxy,10,0,20)==-1,"follower position");
  CHECK(sj_srv_dir_tr_set_rot(proxy,20)==-1,"follower rotation");
  CHECK(sj_srv_dir_tr_set_scale(proxy,1,1,1)==-1,"follower scale");
  CHECK(sj_srv_dir_tr_set_facing_model(proxy,3)==-1,"follower facing");
  CHECK(sj_srv_dir_tr_update(proxy)==-1,"follower update");
  *(void **)(proxy + 0x08) = comp;
  *(void **)(ent + 0xe0) = NULL;
  CHECK(!fl_transform_has_followers(ent) && fl_transform_has_followers(NULL),"detached and missing entities");
  CHECK(sj_srv_ut_dir_phys_teleport(proxy, 10.25, 0.0, 20.25) == 0,
        "Teleport finite small delta succeeds");
  CHECK(g_sb_tp_pos_calls == 1 && g_sb_tp_clr_calls == 1 &&
        g_sb_tp_last_pos[0] == 10.25f && g_sb_tp_last_pos[2] == 20.25f,
        "Teleport invokes SetPos + ClearHistory with exact coords");

  /* Non-finite coordinates MUST deopt cleanly even when em_sleep_on == 0 */
  em[FL_EM_SLEEP] = 0;
  {
    double nan_v = 0.0 / 0.0;
    double pinf_v = 1.0 / 0.0;
    double ninf_v = -1.0 / 0.0;
    CHECK(sj_srv_ut_dir_phys_teleport(proxy, nan_v, 0.0, 0.0) == -1, "Teleport NaN x -> -1");
    CHECK(sj_srv_ut_dir_phys_teleport(proxy, 0.0, pinf_v, 0.0) == -1, "Teleport +Inf y -> -1");
    CHECK(sj_srv_ut_dir_phys_teleport(proxy, 0.0, 0.0, ninf_v) == -1, "Teleport -Inf z -> -1");
    CHECK(sj_srv_ut_dir_phys_teleport(proxy, 1e300, 0.0, 0.0) == -1,
          "Teleport double overflowing float to +Inf -> -1");
    CHECK(g_sb_tp_pos_calls == 1 && g_sb_tp_clr_calls == 1,
          "Non-finite Teleport never invokes C++ SetPos/ClearHistory");
  }

  /* --- 35C: Exhaustive sj_srv_phys_direct_action_decide truth table (32 cases) --- */
  {
    int hb, iw, wa, nl, ws;
    for (hb = 0; hb <= 1; hb++)
      for (iw = 0; iw <= 1; iw++)
        for (wa = 0; wa <= 1; wa++)
          for (nl = 0; nl <= 1; nl++)
            for (ws = 0; ws <= 1; ws++) {
              int got = sj_srv_phys_direct_action_decide(hb, iw, wa, nl, ws);
              int exp;
              if (!hb) exp = 0;
              else if (wa) exp = (iw || !nl) ? 0 : (ws ? 1 : -1);
              else         exp = (!iw || !nl) ? 0 : -1;
              CHECK(got == exp, "sj_srv_phys_direct_action_decide exhaustive truth table");
            }
  }

  /* --- 35D: Win64 MSVC struct offset predicate proofs (should_be_active / is_in_world_now) --- */
  memset(comp, 0, sizeof(comp));
  memset(ent, 0, sizeof(ent));
  memset(body, 0, sizeof(body));
  *(void **)(comp + 0x18) = ent;
  *(void **)(comp + 0xb8) = body;
  comp[0xe4] = 1; /* m_active = true */
  CHECK(sj_srv_phys_should_be_active(comp) == 1, "active awake root entity -> active");
  CHECK(sj_srv_phys_is_in_world_now(comp) == 0, "bpHandle NULL -> not in world");
  *(void **)(body + 0xc8) = g_sb_fake_bp_handle;
  CHECK(sj_srv_phys_is_in_world_now(comp) == 1, "body+0xc8 non-NULL -> in world");
  comp[0xe4] = 0;
  CHECK(sj_srv_phys_should_be_active(comp) == 0, "comp+0xe4==0 -> inactive");
  comp[0xe4] = 1;
  ent[0x1c4] = 1; /* sleeping */
  CHECK(sj_srv_phys_should_be_active(comp) == 0, "ent+0x1c4!=0 & ref==0 & dontrem==0 -> inactive");
  comp[0xe5] = 1; /* dontRemoveOnSleep */
  CHECK(sj_srv_phys_should_be_active(comp) == 1, "comp+0xe5!=0 overrides sleep");
  comp[0xe5] = 0;
  *(uint16_t *)(comp + 0xe6) = 1; /* keepActiveRefCount > 0 */
  CHECK(sj_srv_phys_should_be_active(comp) == 1, "comp+0xe6>0 overrides sleep");
  *(void **)(ent + 0xa0) = parent_dummy; /* m_parent != NULL */
  CHECK(sj_srv_phys_should_be_active(comp) == 0, "ent+0xa0!=NULL forces inactive");
  *(void **)(ent + 0xa0) = NULL;
  ent[0x1c4] = 0;
  *(uint16_t *)(comp + 0xe6) = 0;

  /* --- 35E: sj_srv_pw_ro_chain_decide_step kernel --- */
  CHECK(sj_srv_pw_ro_chain_decide_step(1, 0, 0, 0, 6) == 0, "has_key -> fallback");
  CHECK(sj_srv_pw_ro_chain_decide_step(0, 0, 0, 0, 6) == 1, "no mt -> nil proven");
  CHECK(sj_srv_pw_ro_chain_decide_step(0, 1, 0, 0, 6) == 1, "mt without __index -> nil proven");
  CHECK(sj_srv_pw_ro_chain_decide_step(0, 1, 1, 0, 6) == 2, "table __index -> step 2");
  CHECK(sj_srv_pw_ro_chain_decide_step(0, 1, 2, 0, 6) == 3, "Class(props) __index -> step 3");
  CHECK(sj_srv_pw_ro_chain_decide_step(0, 1, 3, 0, 6) == 0, "unknown fn __index -> fallback");
  CHECK(sj_srv_pw_ro_chain_decide_step(0, 1, 1, 5, 6) == 0, "depth limit -> fallback");

  /* --- 35F: End-to-End Opt 64A / Opt 64A-Fix with Real LuaJIT lua_State --- */
  {
    lua_State *L = luaL_newstate();
    const char *mf_src =
      "Ents = {}\n"
      "function OnPhysicsWake(guid)\n"
      "  local inst = Ents[guid]\n"
      "  if inst then\n"
      "    if inst.OnPhysicsWake then inst:OnPhysicsWake() end\n"
      "    for k, v in pairs(inst.components) do\n"
      "      if v.OnPhysicsWake then v:OnPhysicsWake() end\n"
      "    end\n"
      "  end\n"
      "end\n";
    /* Put __index at EXACT line 28 matching scripts/class.lua:28! */
    const char *cls_src =
      "\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n"
      "local function __index(t, k)\n"
      "  local p = rawget(t, '_')[k]\n"
      "  if p ~= nil then return p[1] end\n"
      "  return getmetatable(t)[k]\n"
      "end\n"
      "function MakePropComp(base_methods, props)\n"
      "  local mt = base_methods or {}\n"
      "  mt.__index = __index\n"
      "  return setmetatable({ _ = props or {} }, mt)\n"
      "end\n";
    int rc;

    CHECK(L != NULL, "luaL_newstate succeeded");
    luaL_openlibs(L);
    char stock_chunk[2048];
    memset(stock_chunk,'\n',757);
    strcpy(stock_chunk+757,mf_src); /* stock function starts at line 759 */
    rc = luaL_loadbuffer(L, stock_chunk, strlen(stock_chunk), "@scripts/mainfunctions.lua");
    CHECK(rc == 0 && lua_pcall(L, 0, 0, 0) == 0, "loaded mock mainfunctions.lua");
    rc = luaL_loadbuffer(L, cls_src, strlen(cls_src), "@scripts/class.lua");
    CHECK(rc == 0 && lua_pcall(L, 0, 0, 0) == 0, "loaded mock class.lua (line 28 __index)");

    /* Wire ent -> sim -> L (Win64 offsets: ent+0xf0 = sim, sim+0xb0 = L, ent+0x08 = guid) */
    *(void **)(ent + 0xf0) = sim;
    *(void **)(sim + 0xb0) = L;
    *(uint32_t *)(ent + 0x08) = 1001u;
    *(void **)(comp + 0x18) = ent;
    *(void **)(comp + 0xb8) = body;
    *(void **)(body + 0xc8) = NULL;
    comp[0xe4] = 1;
    comp[0xe5] = 0;
    *(uint16_t *)(comp + 0xe6) = 0;
    ent[0x1c4] = 0;
    *(void **)(ent + 0xa0) = NULL;

    /* Before first normal UpdateActiveState, g_srv_pw_ro_L is NULL -> wake_skip == 0 -> SetSphere deopts (-1) */
    g_sb_set_shape_calls = 0;
    *(void **)(comp + 0xb8) = NULL;
    CHECK(sj_srv_ut_dir_phys_set_sphere(proxy, 1.0) == -1 && g_sb_set_shape_calls == 0,
          "Cold state before pinning deopts SetSphere cleanly");

    /* Create entity 1001 with plain + Class(props) components (none defining OnPhysicsWake) */
    CHECK(luaL_dostring(L,
      "local BaseMT = {}; BaseMT.__index = BaseMT\n"
      "local PlainComp = setmetatable({}, BaseMT)\n"
      "local PropComp  = MakePropComp({ foo = 1 }, { bar = { 42 } })\n"
      "Ents[1001] = { components = { plain = PlainComp, prop = PropComp } }\n"
      "Ents[1002] = { components = {}, OnPhysicsWake = function() end }\n"
      "local WakeMT = { OnPhysicsWake = function() end }; WakeMT.__index = WakeMT\n"
      "Ents[1003] = { components = { w = setmetatable({}, WakeMT) } }\n"
      "Ents[1004] = { components = { p = MakePropComp({ OnPhysicsWake = function() end }, {}) } }\n"
      "Ents[1005] = { components = { p = MakePropComp({}, { OnPhysicsWake = { function() end } }) } }\n"
      "local CustomMT = { __index = function() return nil end }\n"
      "Ents[1006] = { components = { c = setmetatable({}, CustomMT) } }\n") == 0,
      "populated test entities in Ents");

    /* Trigger ONE normal (non-Direct-Bridge) UpdateActiveState -> pins g_srv_pw_ro_* & class_idx
       AND proves Opt 20A skips OnPhysicsWake on entity 1001! */
    *(void **)(comp + 0xb8) = body;
    *(void **)(body + 0xc8) = NULL;
    g_sb_orig_upd_calls = 0;
    g_sb_orig_upd_lua_wakes = 0;
    sj_srv_ut_call_phys_update_active_hook(comp, 1u);
    CHECK(g_sb_orig_upd_calls == 1 && g_sb_orig_upd_last_notify == 0u && g_sb_orig_upd_lua_wakes == 0,
          "Normal wake pins g_srv_pw_ro_* + class_idx and suppresses no-op OnPhysicsWake");
    CHECK(sj_srv_ut_phys_can_skip_wake_readonly(comp) == 1,
          "Read-only proof succeeds for entity 1001 (plain + Class(props) components)");

    CHECK(!fl_stock_chunk("@mods/example/mainfunctions.lua","mainfunctions.lua") &&
          !fl_stock_chunk("@scripts/notclass.lua","class.lua"),"lookalike script names rejected");
    CHECK(luaL_dostring(L,"local p=Ents[1001].components.prop; saved=p._; p._=p")==0 &&
          !sj_srv_phys_can_skip_wake_readonly(comp),"self-referencing props cannot recurse");
    CHECK(luaL_dostring(L,"Ents[1001].components.prop._=setmetatable({}, {__index=function() error('unreadable') end})")==0 &&
          !sj_srv_phys_can_skip_wake_readonly(comp),"custom props never consulted through Lua");
    CHECK(luaL_dostring(L,"local p=Ents[1001].components.prop; p._=saved; mt=getmetatable(p); mt.__metatable=false")==0 &&
          !sj_srv_phys_can_skip_wake_readonly(comp),"locked metatable");
    CHECK(luaL_dostring(L,"mt.__metatable=nil; setfenv(OnPhysicsWake,{Ents={}})")==0 &&
          !sj_srv_phys_can_skip_wake_readonly(comp),"callback environment changed");
    CHECK(luaL_dostring(L,"setfenv(OnPhysicsWake,_G); prevpairs=pairs; pairs=function() error('no') end")==0 &&
          !sj_srv_phys_can_skip_wake_readonly(comp),"replaced pairs");
    CHECK(luaL_dostring(L,"pairs=prevpairs; setfenv(mt.__index,{})")==0 &&
          !sj_srv_phys_can_skip_wake_readonly(comp),"class environment changed");
    CHECK(luaL_dostring(L,"setfenv(mt.__index,_G); oldEnts=Ents; Ents={}")==0 &&
          !sj_srv_phys_can_skip_wake_readonly(comp),"changed entity table");
    CHECK(luaL_dostring(L,"Ents=oldEnts; oldwake=OnPhysicsWake; OnPhysicsWake=function() end")==0 &&
          !sj_srv_phys_can_skip_wake_readonly(comp),"changed callback");
    CHECK(luaL_dostring(L,"OnPhysicsWake=oldwake")==0 && sj_srv_phys_can_skip_wake_readonly(comp),
          "restored closures and plain property store");
    /* Now test ALL 5 Physics Direct-Bridge methods on proven-safe entity 1001! */
    /* 1) SetSphere / SetCapsule / SetCylinder stay 100% on Direct-Bridge with notify_lua=0 */
    g_sb_set_shape_calls = 0;
    g_sb_orig_upd_lua_wakes = 0;
    CHECK(sj_srv_ut_dir_phys_set_sphere(proxy, 0.5) == 0 && g_sb_set_shape_calls == 1 &&
          g_sb_last_shape_type == 2 && g_sb_last_shape_r == 0.5f && g_sb_orig_upd_lua_wakes == 0,
          "SetSphere succeeds on IR_CALLXS with zero Lua re-entry");
    CHECK(sj_srv_ut_dir_phys_set_capsule(proxy, 0.75, 1.5) == 0 && g_sb_set_shape_calls == 2 &&
          g_sb_last_shape_type == 1 && g_sb_last_shape_r == 0.75f && g_sb_last_shape_h == 1.5f &&
          g_sb_orig_upd_lua_wakes == 0,
          "SetCapsule succeeds on IR_CALLXS with zero Lua re-entry");
    CHECK(sj_srv_ut_dir_phys_set_cylinder(proxy, 1.25, 2.0) == 0 && g_sb_set_shape_calls == 3 &&
          g_sb_last_shape_type == 3 && g_sb_last_shape_r == 1.25f && g_sb_last_shape_h == 2.0f &&
          g_sb_orig_upd_lua_wakes == 0,
          "SetCylinder succeeds on IR_CALLXS with zero Lua re-entry");

    /* 2) SetActive(true) when already active (comp[0xe4]==1) -> immediate no-op without calling C++ */
    g_sb_set_active_calls = 0;
    CHECK(sj_srv_ut_dir_phys_set_active(proxy, 1) == 0 && g_sb_set_active_calls == 0,
          "SetActive unchanged flag is zero-cost no-op");

    /* 3) SetActive(false) while in_world -> sleep transition -> MUST deopt (-1) for OnPhysicsSleep! */
    CHECK(sj_srv_ut_dir_phys_set_active(proxy, 0) == -1 && g_sb_set_active_calls == 0,
          "SetActive(false) in_world deopts for OnPhysicsSleep");

    /* 4) SetActive(true) transitioning inactive->active on proven-safe entity 1001 -> stays fast (0)! */
    comp[0xe4] = 0;
    *(void **)(*(uint8_t **)(comp + 0xb8) + 0xc8) = NULL;
    g_sb_orig_upd_lua_wakes = 0;
    CHECK(sj_srv_ut_dir_phys_set_active(proxy, 1) == 0 && g_sb_set_active_calls == 1 &&
          g_sb_orig_upd_lua_wakes == 0 && sj_srv_phys_is_in_world_now(comp) == 1,
          "SetActive(true) wake on proven-safe entity stays on IR_CALLXS with notify_lua=0");

    /* 5) SetDontRemoveOnSleep(true) waking a sleeping entity -> stays fast (0) on safe entity 1001 */
    ent[0x1c4] = 1; /* sleeping */
    comp[0xe5] = 0;
    *(void **)(*(uint8_t **)(comp + 0xb8) + 0xc8) = NULL;
    g_sb_set_dontrem_calls = 0;
    g_sb_orig_upd_lua_wakes = 0;
    CHECK(sj_srv_ut_dir_phys_set_dontrem(proxy, 1) == 0 && g_sb_set_dontrem_calls == 1 &&
          g_sb_orig_upd_lua_wakes == 0 && sj_srv_phys_is_in_world_now(comp) == 1,
          "SetDontRemoveOnSleep(true) wake on proven-safe entity stays on IR_CALLXS");

    /* SetDontRemoveOnSleep(false) sleeping an active sleeping-ent -> deopts (-1) for OnPhysicsSleep */
    CHECK(sj_srv_ut_dir_phys_set_dontrem(proxy, 0) == -1 && g_sb_set_dontrem_calls == 1,
          "SetDontRemoveOnSleep(false) sleep transition deopts (-1)");
    ent[0x1c4] = 0;
    comp[0xe5] = 0;

    /* 6) SetActive & SetDontRemoveOnSleep with body == NULL -> always safe direct C++ call */
    *(void **)(comp + 0xb8) = NULL;
    comp[0xe4] = 0;
    g_sb_set_active_calls = 0;
    g_sb_set_dontrem_calls = 0;
    CHECK(sj_srv_ut_dir_phys_set_active(proxy, 1) == 0 && g_sb_set_active_calls == 1,
          "SetActive with body==NULL calls C++ directly");
    CHECK(sj_srv_ut_dir_phys_set_dontrem(proxy, 1) == 0 && g_sb_set_dontrem_calls == 1,
          "SetDontRemoveOnSleep with body==NULL calls C++ directly");

    /* 7) Entities 1002..1006 MUST ALL fail wake-skip and deopt (-1) cleanly! */
    *(void **)(comp + 0xb8) = body;
    *(void **)(body + 0xc8) = NULL;
    comp[0xe4] = 1;
    *(uint32_t *)(ent + 0x08) = 1002u; /* inst.OnPhysicsWake */
    CHECK(sj_srv_ut_phys_can_skip_wake_readonly(comp) == 0, "inst.OnPhysicsWake blocks skip");
    *(void **)(comp + 0xb8) = NULL; /* notify_lua = 1 */
    CHECK(sj_srv_ut_dir_phys_set_sphere(proxy, 1.0) == -1, "SetSphere deopts for inst.OnPhysicsWake");

    *(uint32_t *)(ent + 0x08) = 1003u; /* component __index table OnPhysicsWake */
    CHECK(sj_srv_ut_phys_can_skip_wake_readonly(comp) == 0, "comp MT OnPhysicsWake blocks skip");
    CHECK(sj_srv_ut_dir_phys_set_capsule(proxy, 1.0, 2.0) == -1, "SetCapsule deopts for comp MT OnPhysicsWake");

    *(uint32_t *)(ent + 0x08) = 1004u; /* Class(props) base MT OnPhysicsWake */
    CHECK(sj_srv_ut_phys_can_skip_wake_readonly(comp) == 0, "Class(props) MT OnPhysicsWake blocks skip");
    CHECK(sj_srv_ut_dir_phys_set_cylinder(proxy, 1.0, 2.0) == -1, "SetCylinder deopts for Class(props) MT");

    *(uint32_t *)(ent + 0x08) = 1005u; /* Class(props) _["OnPhysicsWake"] */
    CHECK(sj_srv_ut_phys_can_skip_wake_readonly(comp) == 0, "Class(props) _ prop OnPhysicsWake blocks skip");

    *(uint32_t *)(ent + 0x08) = 1006u; /* unknown custom fn __index */
    CHECK(sj_srv_ut_phys_can_skip_wake_readonly(comp) == 0, "unknown fn __index blocks skip");

    /* 8) SetShape with old_body != NULL && old_body->bp == NULL -> notify_lua=0 -> stays fast EVEN on 1002! */
    *(uint32_t *)(ent + 0x08) = 1002u;
    *(void **)(comp + 0xb8) = body;
    *(void **)(body + 0xc8) = NULL;
    g_sb_set_shape_calls = 0;
    g_sb_orig_upd_lua_wakes = 0;
    CHECK(sj_srv_ut_dir_phys_set_sphere(proxy, 2.0) == 0 && g_sb_set_shape_calls == 1 &&
          g_sb_orig_upd_lua_wakes == 0,
          "SetShape with old_body->bp==NULL has notify_lua=0 -> stays fast even if OnPhysicsWake defined");

    /* 9) Ents[guid] == nil -> proven no-op -> stays fast! */
    *(uint32_t *)(ent + 0x08) = 9999u;
    CHECK(sj_srv_ut_phys_can_skip_wake_readonly(comp) == 1, "Ents[guid]==nil is proven no-op");

    /* 10) Mod dynamically overrides _G.OnPhysicsWake -> immediately detected! */
    *(uint32_t *)(ent + 0x08) = 1001u;
    CHECK(sj_srv_ut_phys_can_skip_wake_readonly(comp) == 1, "entity 1001 skip before mod hook");
    CHECK(luaL_dostring(L, "local orig = OnPhysicsWake; OnPhysicsWake = function(g) return orig(g) end") == 0,
          "mod hooks _G.OnPhysicsWake");
    CHECK(sj_srv_ut_phys_can_skip_wake_readonly(comp) == 0,
          "Mod hook on _G.OnPhysicsWake immediately disables skip");

    /* Restore stock OnPhysicsWake & verify mod hooking _G.Ents metatable disables skip */
    CHECK(luaL_dostring(L, "local _, orig = debug.getupvalue(OnPhysicsWake, 1); OnPhysicsWake = orig") == 0,
          "restored stock OnPhysicsWake");
    CHECK(sj_srv_ut_phys_can_skip_wake_readonly(comp) == 1, "restored stock re-enables skip");
    CHECK(luaL_dostring(L, "setmetatable(Ents, { __index = function() end })") == 0,
          "mod attaches metatable to Ents");
    CHECK(sj_srv_ut_phys_can_skip_wake_readonly(comp) == 0,
          "Ents metatable immediately disables skip");
    CHECK(luaL_dostring(L, "setmetatable(Ents, nil)") == 0, "cleared Ents metatable");
    CHECK(sj_srv_ut_phys_can_skip_wake_readonly(comp) == 1, "skip active again");

    /* 11) Fail-closed when UpdateActiveState is NOT hooked */
    mf.update_active_hooked = 0;
    sj_srv_ut_setup_phys_mocks(&mf);
    comp[0xe4] = 0;
    *(void **)(comp + 0xb8) = body;
    *(void **)(body + 0xc8) = NULL;
    CHECK(sj_srv_ut_dir_phys_set_active(proxy, 0) == 0,
          "SetActive unchanged still no-ops even if UpdateActiveState unhooked");
    CHECK(sj_srv_ut_dir_phys_set_active(proxy, 1) == -1,
          "SetActive changing flag with body!=NULL fails closed (-1) if unhooked");
    CHECK(sj_srv_ut_dir_phys_set_dontrem(proxy, 1) == -1,
          "SetDontRemoveOnSleep with body!=NULL fails closed (-1) if unhooked");
    CHECK(sj_srv_ut_dir_phys_set_sphere(proxy, 1.0) == -1,
          "SetSphere fails closed (-1) if UpdateActiveState unhooked");

    /* 12) Live Tier-2 JIT IR_CALLXS proof with SetSphere + Follower:SetOffset! */
#ifdef STARVEJIT_HAS_DIRECT_CFUNC
    {
      SJDirectCFuncDesc d;
      uint8_t *ud;
      void *fake_tag = (void *)(uintptr_t)0x5b5b5b5bu;

      mf.update_active_hooked = 1;
      sj_srv_ut_setup_phys_mocks(&mf);
      comp[0xe4] = 1;
      *(void **)(comp + 0xb8) = body;
      *(void **)(body + 0xc8) = NULL;
      sj_srv_ut_call_phys_update_active_hook(comp, 1u); /* re-pin L */
      CHECK(sj_srv_ut_phys_can_skip_wake_readonly(comp) == 1, "re-pinned L for JIT test");

      luaL_newmetatable(L, "SBPhys");
      lua_pushvalue(L, -1); lua_setfield(L, -2, "__index");
      lua_pushlightuserdata(L, (void *)(uintptr_t)0x9001u); lua_pushcclosure(L, sb_mock_jit_thunk, 1);
      lua_setfield(L, -2, "SetSphere");
      lua_pushlightuserdata(L, (void *)(uintptr_t)0x9002u); lua_pushcclosure(L, sb_mock_jit_thunk, 1);
      lua_setfield(L, -2, "SetOffset");
      lua_pop(L, 1);

      memset(&d, 0, sizeof(d));
      d.lua_cfunc        = sb_mock_jit_thunk;
      d.match_uv0_lud    = 1;
      d.expected_uv0_lud = (void *)(uintptr_t)0x9001u;
      d.native_fn        = (void *)sj_srv_ut_dir_phys_set_sphere;
      d.nlua_args        = 2;
      d.nnative_args     = 2;
      d.arg_kinds[0]     = SJ_DARG_SELF_THIS;
      d.arg_kinds[1]     = SJ_DARG_NUM;
      d.ret_kind         = SJ_DRET_VOID;
      d.ud_mt_name       = "SBPhys";
      d.min_ud_len       = 0x18;
      d.tag_ofs          = 0x08;
      d.this_ofs         = 0x00;
      d.expected_tag     = fake_tag;
      CHECK(starvejit_register_direct_cfunc(L, &d) == 0, "registered SetSphere Direct-Bridge");

      d.expected_uv0_lud = (void *)(uintptr_t)0x9002u;
      d.native_fn        = (void *)sj_srv_ut_dir_fol_set_offset;
      d.nlua_args        = 4;
      d.nnative_args     = 4;
      d.arg_kinds[1]     = SJ_DARG_NUM;
      d.arg_kinds[2]     = SJ_DARG_NUM;
      d.arg_kinds[3]     = SJ_DARG_NUM;
      CHECK(starvejit_register_direct_cfunc(L, &d) == 0, "registered SetOffset Direct-Bridge");

      ud = (uint8_t *)lua_newuserdata(L, 0x18);
      memset(ud, 0, 0x18);
      *(void **)(ud + 0x00) = proxy;
      *(void **)(ud + 0x08) = fake_tag;
      luaL_getmetatable(L, "SBPhys");
      lua_setmetatable(L, -2);
      lua_setglobal(L, "SBP");

      g_sb_jit_interp_fallbacks = 0;
      g_sb_set_shape_calls = 0;
      g_sb_fol_calls = 0;
      g_sb_orig_upd_lua_wakes = 0;
      CHECK(luaL_dostring(L,
        "for i = 1, 1000 do\n"
        "  SBP:SetSphere(0.5)\n"
        "  SBP:SetOffset(1.0, 2.0, 3.0)\n"
        "end\n") == 0,
        "1000-iter SetSphere + SetOffset JIT loop ran cleanly");
      CHECK(g_sb_jit_interp_fallbacks < 400 && g_sb_set_shape_calls > 600 &&
            g_sb_fol_calls > 600 && g_sb_orig_upd_lua_wakes == 0,
            "Tier-2 JIT stayed on IR_CALLXS for SetSphere & SetOffset with zero Lua re-entry!");
      CHECK(g_sb_fol_v[0] == 1.0f && g_sb_fol_v[1] == 2.0f && g_sb_fol_v[2] == 3.0f,
            "JIT-compiled SetOffset delivered exact v[3] via RDX!");

      /* Mid-session: attach inst.OnPhysicsWake -> MUST cleanly deopt to interpreter fallback! */
      g_sb_jit_interp_fallbacks = 0;
      g_sb_set_shape_calls = 0;
      CHECK(luaL_dostring(L,
        "Ents[1001].OnPhysicsWake = function() end\n"
        "for i = 1, 20 do\n"
        "  SBP:SetSphere(0.75)\n"
        "end\n") == 0,
        "Post-hook SetSphere deopt loop ran cleanly");
      CHECK(g_sb_jit_interp_fallbacks == 20 && g_sb_set_shape_calls == 0,
            "All 20 SetSphere calls deopted cleanly once inst.OnPhysicsWake was attached!");
    }
#endif

    /* 13) ABA safety: sj_dst_opt_win64_server_on_lua_close clears g_srv_pw_ro_* */
    sj_dst_opt_win64_server_on_lua_close(L);
    CHECK(sj_srv_ut_phys_can_skip_wake_readonly(comp) == 0,
          "on_lua_close clears g_srv_pw_ro_* for ABA safety");
    lua_close(L);
  }

  sj_srv_ut_setup_phys_mocks(NULL);
}
static int reports;
static uint8_t mock_stock_reporter(void *sim,int nargs,int results)
{
  lua_State *L=*(lua_State **)((uint8_t *)sim+0xb0);
  ++reports;
  CHECK(nargs==1 && results==0 && lua_gettop(L)==4,"stock error stack shape");
  int rc=lua_pcall(L,nargs,results,0);
  CHECK(rc!=0 && lua_type(L,-1)==LUA_TSTRING && strstr(lua_tostring(L,-1),"spawn-marker")!=NULL,
        "original spawn error reaches stock reporter");
  lua_pop(L,1);
  return 0;
}
static void test_spawn_forwarding(void)
{
  uint8_t sim[0x200]={0},state[0x40]={0};
  void *handle=sim;
  lua_State *L=luaL_newstate();
  SjSrvUtPhysMockFns mf={0};
  sj_srv_ut_setup_phys_mocks(&mf);
  luaL_openlibs(L);
  *(lua_State **)(sim+0xb0)=L;
  *(void **)(sim+0xb8)=state;
  CHECK(luaL_dostring(L,"n=0; function SpawnPrefabFromSim(s) n=n+1; error('spawn-marker') end; "
                       "return function(err) return err end")==0,"spawn fixture");
  *(int32_t *)(sim+0x1a4)=luaL_ref(L,LUA_REGISTRYINDEX);
  g_srv_ut_mock_rvas.direct.fn_sim_call_lua=(uintptr_t)mock_stock_reporter;
  lua_pushnil(L);
  lua_pushliteral(L,"missing");
  g_srv_spawn_prefab_ok=0;
  CHECK(sj_srv_sim_spawn_prefab_luna(&handle,L)==-1 && lua_gettop(L)==2 && !reports,"no unverified reporter");
  g_srv_spawn_prefab_ok=1;
  CHECK(sj_srv_sim_spawn_prefab_luna(&handle,L)==1 && lua_gettop(L)==1 && lua_isnil(L,1) &&
        reports==1,"one error report and nil");
  lua_settop(L,0);
  CHECK(luaL_dostring(L,"assert(n==1); function SpawnPrefabFromSim(s) n=n+1; return 123 end")==0,
        "no repeated spawn");
  lua_pushnil(L);
  lua_pushliteral(L,"test");
  CHECK(sj_srv_sim_spawn_prefab_luna(&handle,L)==1 && reports==1,"successful handler does not report");
  lua_settop(L,0);
  CHECK(luaL_dostring(L,"assert(n==2)")==0,"latest global callback used once");
  g_srv_spawn_prefab_ok=0;
  sj_srv_ut_setup_phys_mocks(NULL);
  fl_context.vm.owner=NULL;
  lua_close(L);
}
int wmain(int argc,wchar_t **argv)
{
  setvbuf(stdout,NULL,_IONBF,0);
  if(argc!=2 || !setup_vm(argv[1])) {puts("test VM unavailable");return 2;}
  test_stream_b_follower_abi_and_phys_opt64a();
  test_spawn_forwarding();
  printf("FrameLab Follower and physics: %d assertions, %d failures\n",g_tests_run,g_tests_failed);
  return g_tests_failed?1:0;
}
