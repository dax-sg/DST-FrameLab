/* Win64 data adapted from StarveJIT v1.2.12 (b238f7c6), MIT.
 * FrameLab keeps separate mass properties and motion-state entries. */
/* Derived from f1sherb0y/StarveJIT, v1.1.4, commit 6f3672b, MIT.
 * Copyright (c) 2026 f1sherb0y (StarveJIT contributors).
 * Changes by FrameLab: adapted for the fesily plugin ABI, shared startup plan,
 * VM-specific guards, fallback paths, instrumentation. See licenses/StarveJIT.txt.
 */
#ifndef SJ_DST_WIN64_RVAS_H
#define SJ_DST_WIN64_RVAS_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define SJ_DST_WIN64_SRV_TS_768999      0x6b29dc1eu
#define SJ_DST_WIN64_CLI_TS_768999      0x6b29dc29u
#define SJ_DST_WIN64_LUNA_PROXY_COUNT   18u
#define SJ_DST_WIN64_LUNA_NV_COUNT      15u
#define SJ_DST_WIN64_LUNA_NCLASSES      33u

/* Indices into SjWin64EngineRvas::luna[] */
enum SjWin64LunaClassIdx {
  SJ_WIN64_LUNA_ENTITY       =  0,
  SJ_WIN64_LUNA_TRANSFORM    =  1,
  SJ_WIN64_LUNA_PHYSICS      =  2,
  SJ_WIN64_LUNA_ANIMSTATE    =  3,
  SJ_WIN64_LUNA_NETWORK      =  4,
  SJ_WIN64_LUNA_MAP          =  5,
  SJ_WIN64_LUNA_SIM          =  6,
  SJ_WIN64_LUNA_SOUND        =  7,
  SJ_WIN64_LUNA_LIGHT        =  8,
  SJ_WIN64_LUNA_LIGHTW       =  9,
  SJ_WIN64_LUNA_DYNSHAD      = 10,
  SJ_WIN64_LUNA_MINIMAP      = 11,
  SJ_WIN64_LUNA_FOLLOWER     = 12,
  SJ_WIN64_LUNA_NETPROXY     = 13,
  SJ_WIN64_LUNA_PATHFINDER   = 14,
  SJ_WIN64_LUNA_GCREEP       = 15,
  SJ_WIN64_LUNA_GCREEPENT    = 16,
  SJ_WIN64_LUNA_ROADMGR      = 17,
  SJ_WIN64_LUNA_NV_FLOAT     = 18,
  SJ_WIN64_LUNA_NV_BYTE      = 19,
  SJ_WIN64_LUNA_NV_SHORTINT  = 20,
  SJ_WIN64_LUNA_NV_USHORTINT = 21,
  SJ_WIN64_LUNA_NV_INT       = 22,
  SJ_WIN64_LUNA_NV_UINT      = 23,
  SJ_WIN64_LUNA_NV_BOOL      = 24,
  SJ_WIN64_LUNA_NV_HASH      = 25,
  SJ_WIN64_LUNA_NV_STRING    = 26,
  SJ_WIN64_LUNA_NV_ENTITY    = 27,
  SJ_WIN64_LUNA_NV_BYTEARR   = 28,
  SJ_WIN64_LUNA_NV_TINYBYTE  = 29,
  SJ_WIN64_LUNA_NV_SMALLBYTE = 30,
  SJ_WIN64_LUNA_NV_SMBYTEARR = 31,
  SJ_WIN64_LUNA_NV_USHORTARR = 32,
};

typedef struct SjWin64LunaClassRva {
  const char *class_name;
  uintptr_t   thunk_rva;     /* Luna<T>::thunk (16B universal prologue) */
  uintptr_t   tag_rva;       /* Luna<T>::className tag slot in .data */
  uintptr_t   reg_table_rva; /* NULL-terminated 24B Luna<T>::RegType[] base */
  uintptr_t   vtbl_rva;      /* Concrete NetVar vtable RVA (0 if N/A) */
} SjWin64LunaClassRva;

/* Phase 1 — Opt 11: Mmap ZIP & Reusable LLP64 Zlib 1.2.3 */
typedef struct SjWin64Rvas_Zip {
  uintptr_t kleiloadlua;
  uintptr_t zlib_inflate_reset;
  uintptr_t zlib_inflate_init2;
  uintptr_t zlib_inflate;
  uintptr_t zlib_inflate_end;
} SjWin64Rvas_Zip;

/* Phase 1 — Opt 12: cAnimManager::FindBuild & FindAnim Caches */
typedef struct SjWin64Rvas_Anim {
  uintptr_t find_anim;
  uintptr_t find_build;
  uintptr_t get_facing;
} SjWin64Rvas_Anim;

/* Phase 1 — Opts 2/3/4/5/6/15/28/30/32: Core Loop, StringHash & EntityManager */
typedef struct SjWin64Rvas_Core {
  uintptr_t sim_update_gc;
  uintptr_t mat4_mul;
  uintptr_t mat4_transpose;
  uintptr_t string_hash;
  uintptr_t entmgr_postupdate;
  uintptr_t comp_postupdate_noop;
  uintptr_t vtbl_soundemitter;
  uintptr_t fn_soundemitter_pu;
  uintptr_t vtbl_follower;
  uintptr_t fn_follower_pu;
  uintptr_t entmgr_get_by_guid;
  uintptr_t em_update;
  uintptr_t em_wallupdate;
  uintptr_t em_flush_pending;
} SjWin64Rvas_Core;

/* Phase 2 — Opts 7/8/26/29: SpatialHash, cTagSet & FindEntities v5.5 */
typedef struct SjWin64Rvas_Spatial {
  uintptr_t query_cached;
  uintptr_t query_raw;
  uintptr_t cell_circle;
  uintptr_t vis_cached;
  uintptr_t vis_raw;
  uintptr_t sim_find_entities;
  uintptr_t em_find_entities;
  uintptr_t tagset_ctor;
  uintptr_t tagset_dtor;
  uintptr_t tagset_has_tag;
  uintptr_t tagset_add_tag;
  uintptr_t tagset_rem_tag;
  uintptr_t parse_tag_table;
  uintptr_t vec_reserve;
  uintptr_t vec_insert_n;
  uintptr_t klei_free;
  uintptr_t ent_upd_cached_pos;
  uintptr_t em_upd_ent_pos;
  uintptr_t sh_upd_ent_pos;
} SjWin64Rvas_Spatial;

/* Phase 2 — Opts 1A-1E & 17-22/25: Bullet Physics & Transform Sync */
typedef struct SjWin64Rvas_Bullet {
  uintptr_t cache_vtable;
  uintptr_t cache_dtor;
  uintptr_t cache_add;
  uintptr_t cache_remove;
  uintptr_t cache_rm_contain;
  uintptr_t cache_clean_pair;
  uintptr_t cache_clean_proxy;
  uintptr_t cache_find_pair;
  uintptr_t g_overlapping;
  uintptr_t dbvt_ctor_defer;
  uintptr_t dbvt_reset_defer;
  uintptr_t phys_deser_typo;
  uintptr_t ddw_vtable;
  uintptr_t step_sim;
  uintptr_t aligned_alloc_ptr;
  uintptr_t aligned_free_ptr;
  uintptr_t aligned_alloc_def;
  uintptr_t aligned_free_def;
  uintptr_t apply_damping;
  uintptr_t predict_integrated;
  uintptr_t create_pred_cont;
  uintptr_t uf_sort_islands;
  uintptr_t integ_transforms;
  uintptr_t proceed_to_tr;
  uintptr_t set_mass_props;
  uintptr_t update_inertia;
  uintptr_t update_act_state;
  uintptr_t disable_deact_b;
  uintptr_t deact_time_f32;
  uintptr_t phys_setshape_dup;
  uintptr_t comp_shape_vtbl;
  uintptr_t comp_get_aabb;
  uintptr_t comp_calc_iner;
  uintptr_t comp_get_margin;
  uintptr_t pred_uncon;
  uintptr_t dbvt_clean_site;
  uintptr_t dbvt_clean_end;
  uintptr_t phys_set_cmask_cpp;
  uintptr_t phys_set_collides_cpp;
  uintptr_t phys_set_cgroup_cpp;
  uintptr_t phys_add_to_world;
  uintptr_t phys_rem_from_world;
  uintptr_t phys_update_active;
  uintptr_t dbvt_bp_vtbl;
  uintptr_t sync_motion_states;
  uintptr_t sync_single_motion;
  uintptr_t phys_motion_vtbl;
  uintptr_t phys_threaded_flag;
  uintptr_t tr_setpos_inner;
  uintptr_t tr_set_listener;
} SjWin64Rvas_Bullet;

/* Phase 3 — Opt 16: Fast Scalar & net_string Lua set/set_local */
typedef struct SjWin64Rvas_Nv {
  uintptr_t set_local_thunk;
  uintptr_t set_thunk;
  uintptr_t mark_dirty;
  uintptr_t nm_get_ent_by_netid;
} SjWin64Rvas_Nv;

/* Phase 3 — Opt 13: Fast C++ Proxy Hot Paths */
typedef struct SjWin64Rvas_Proxies {
  uintptr_t ent_has_any_tag;
  uintptr_t ent_has_all_tags;
  uintptr_t phys_set_cmask_proxy;
  uintptr_t ent_set_parent_proxy;
  uintptr_t ent_set_parent_cpp;
  uintptr_t pf_is_clear_proxy;
  uintptr_t pf_world_to_tile;
  uintptr_t pf_is_clear_cpp;
  uintptr_t sim_find_ents_reg;
  uintptr_t em_find_ents_reg;
  uintptr_t map_get_tcoords_proxy;
  uintptr_t map_get_txy_proxy;
  uintptr_t lua_toarrayornil;
  uintptr_t lual_checkinteger;
} SjWin64Rvas_Proxies;

/* Phase 3 — Opts 10/24/32: Direct-Bridge C++ Leaf Callees & Constants */
typedef struct SjWin64Rvas_Direct {
  uintptr_t fn_hs_intern;
  uintptr_t fn_hs_ctor;
  uintptr_t fn_color4_ctor;
  uintptr_t fn_ent_set_vis;
  uintptr_t fn_ent_set_aabb;
  uintptr_t fn_ent_set_prefab;
  uintptr_t fn_ent_add_tag;
  uintptr_t fn_ent_remove_tag;
  uintptr_t fn_ent_set_pristine;
  uintptr_t fn_ent_retire;
  uintptr_t fn_ent_can_pred_mvmt;
  uintptr_t fn_ent_on_spawned;
  uintptr_t fn_tr_set_pos;
  uintptr_t fn_tr_set_rot;
  uintptr_t fn_tr_set_scale;
  uintptr_t fn_tr_get_facingrot;
  uintptr_t fn_tr_set_facingmodel;
  uintptr_t fn_tr_clr_hist;
  uintptr_t fn_tr_update;
  uintptr_t fn_tr_set_on_plat;
  uintptr_t fn_phys_set_pos;
  uintptr_t fn_phys_set_vel;
  uintptr_t fn_phys_set_mvel;
  uintptr_t fn_phys_set_mvelovr;
  uintptr_t fn_phys_clr_mvelovr;
  uintptr_t fn_phys_stop;
  uintptr_t fn_phys_set_damp;
  uintptr_t fn_phys_set_cmask;
  uintptr_t fn_phys_set_cgroup;
  uintptr_t fn_phys_set_mass;
  uintptr_t fn_phys_set_tmass0;
  uintptr_t fn_phys_set_collides;
  uintptr_t fn_phys_set_active;
  uintptr_t fn_phys_set_dontrem;
  uintptr_t fn_phys_set_frict;
  uintptr_t fn_phys_set_restit;
  uintptr_t fn_phys_clr_hist;
  uintptr_t fn_phys_set_shape;
  uintptr_t fn_phys_get_vel;
  uintptr_t fn_phys_get_mspeed;
  uintptr_t fn_anim_play;
  uintptr_t fn_anim_push;
  uintptr_t fn_anim_set_build;
  uintptr_t fn_anim_buildhassym;
  uintptr_t fn_anim_set_bank;
  uintptr_t fn_anim_set_bankplay;
  uintptr_t fn_anim_set_layer;
  uintptr_t fn_anim_set_scale;
  uintptr_t fn_anim_set_dtest;
  uintptr_t fn_anim_set_dwrite;
  uintptr_t fn_anim_set_dbias;
  uintptr_t fn_anim_done;
  uintptr_t fn_anim_hide;
  uintptr_t fn_anim_show;
  uintptr_t fn_anim_hide_sym;
  uintptr_t fn_anim_show_sym;
  uintptr_t fn_anim_set_paused;
  uintptr_t fn_anim_set_pct;
  uintptr_t fn_anim_set_hue;
  uintptr_t fn_anim_set_sat;
  uintptr_t fn_anim_set_bri;
  uintptr_t fn_anim_set_time;
  uintptr_t fn_anim_set_frame;
  uintptr_t fn_anim_set_dtmult;
  uintptr_t fn_anim_set_raytest;
  uintptr_t fn_anim_clr_allsym;
  uintptr_t fn_anim_clr_sym;
  uintptr_t fn_anim_set_finoff;
  uintptr_t fn_anim_set_sortord;
  uintptr_t fn_anim_set_orient;
  uintptr_t fn_anim_set_bloom;
  uintptr_t fn_anim_set_haunted;
  uintptr_t fn_anim_set_lightovr;
  uintptr_t fn_anim_set_floatp;
  uintptr_t fn_anim_use_ptfilt;
  uintptr_t fn_anim_make_fdirty;
  uintptr_t fn_anim_get_len;
  uintptr_t fn_anim_get_time;
  uintptr_t fn_anim_get_nframes;
  uintptr_t fn_anim_get_frame;
  uintptr_t fn_anim_ovr_shade;
  uintptr_t fn_anim_set_erosion;
  uintptr_t fn_anim_set_hat_off;
  uintptr_t fn_anim_set_csbo;
  uintptr_t fn_anim_set_addcol;
  uintptr_t fn_anim_set_multcol;
  uintptr_t fn_anim_ovr_multcol;
  uintptr_t fn_net_get_client;
  uintptr_t fn_netmgr_listing;
  uintptr_t fn_map_get_tile_xy;
  uintptr_t fn_map_get_tile;
  uintptr_t fn_map_is_vground;
  uintptr_t fn_map_is_notvalid;
  uintptr_t fn_map_get_nodeid_pt;
  uintptr_t fn_map_get_tilenode;
  uintptr_t fn_map_get_tcenter3;
  uintptr_t fn_map_tile_visited;
  uintptr_t fn_map_get_tcoords;
  uintptr_t fn_map_get_txy;
  uintptr_t fn_light_enable;
  uintptr_t fn_light_set_rad;
  uintptr_t fn_light_set_falloff;
  uintptr_t fn_light_set_intens;
  uintptr_t fn_light_set_colour;
  uintptr_t fn_light_en_climod;
  uintptr_t fn_lw_time_in_light;
  uintptr_t fn_lw_time_in_dark;
  uintptr_t fn_lw_set_lthresh;
  uintptr_t fn_lw_set_mthresh;
  uintptr_t fn_lw_set_dthresh;
  uintptr_t fn_gc_on_creep;
  uintptr_t fn_rm_is_on_road;
  uintptr_t fn_pf_has_wall;
  uintptr_t fn_pf_get_status;
  uintptr_t fn_pf_kill_search;
  uintptr_t fn_pf_pos_to_cell;
  uintptr_t fn_pf_has_hoppable;
  uintptr_t fn_pf_add_wall;
  uintptr_t fn_pf_rem_wall;
  uintptr_t fn_ds_set_size;
  uintptr_t fn_ds_enable;
  uintptr_t fn_mm_set_icon;
  uintptr_t fn_mm_set_prio;
  uintptr_t fn_mm_set_enabled;
  uintptr_t fn_snd_kill;
  uintptr_t fn_snd_killall;
  uintptr_t fn_snd_play1;
  uintptr_t fn_snd_play2;
  uintptr_t fn_snd_set_vol;
  uintptr_t fn_snd_playing;
  uintptr_t fn_snd_set_mute;
  uintptr_t fn_snd_setparam;
  uintptr_t fn_fol_set_offset;
  uintptr_t fn_fol_stop;
  uintptr_t fn_fol_is_following;
  uintptr_t fn_em_create_ent;
  uintptr_t fn_klei_alloc;
  uintptr_t fn_ent_proxy_ctor;
  uintptr_t ent_proxy_ctr;
  uintptr_t fn_nm_reference;
  uintptr_t fn_sim_call_lua;
  uintptr_t const_deg2rad;
  uintptr_t const_ticktime;
  uintptr_t const_anim_noframe;
  uintptr_t g_empty_debug_str;
  uintptr_t iat_clock;
} SjWin64Rvas_Direct;

/* Phase 4 — Opts 14/23/31 (+ Unified Client Opt 2): Replication & RM3 */
typedef struct SjWin64Rvas_Rm3 {
  uintptr_t send_ser_if_chg;
  uintptr_t netcomp_serialize;
  uintptr_t netcomp_postser;
  uintptr_t ent_serialize_fn;
  uintptr_t ent_postser_fn;
  uintptr_t ent_serialize_tags;
  uintptr_t bs_write_bits;
  uintptr_t bs_reset;
  uintptr_t bs_add_bits_realloc;
  uintptr_t bs_write_bs;
  uintptr_t bs_netorder_guard;
  uintptr_t bs_netorder_flag;
  uintptr_t ssic_bsw_1;
  uintptr_t ssic_bsw_2;
  uintptr_t ssic_bsw_3;
  uintptr_t ssic_bsw_4;
  uintptr_t vtbl_netcomp_rm3;
  uintptr_t comp_getnet_this;
  uintptr_t comp_getnet_null;
  uintptr_t comp_uses32_false;
  uintptr_t comp_uses32_true;
  uintptr_t vtbl_comp_dynshadow;
  uintptr_t vtbl_comp_dynshadow2;
  uintptr_t vtbl_comp_follower;
  uintptr_t vtbl_comp_light;
  uintptr_t vtbl_comp_minimap;
  uintptr_t vtbl_comp_transform;
  uintptr_t vtbl_comp_soundemit;
  uintptr_t vtbl_comp_animstate;
  uintptr_t vtbl_comp_physics;
  uintptr_t vtbl_comp_shardcli;
  uintptr_t vtbl_comp_lightwatch;
  uintptr_t vtbl_comp_mapexpl;
  uintptr_t set_vismask;
  uintptr_t remove_all_maps;
  uintptr_t vis_remove;
  uintptr_t vis_insert;
  uintptr_t update_preser;
  uintptr_t dereference;
  uintptr_t dereference_list;
} SjWin64Rvas_Rm3;

typedef struct SjWin64EngineRvas {
  uint32_t            access_end; /* exclusive end of the last page used by the profile */
  int                 is_client;
  uintptr_t           island_anchor;
  uintptr_t           g_netmgr;
  uintptr_t           np_is_dedicated;   /* srv: const 1; cli: const 0 */
  uintptr_t           np_get_is_hosting; /* srv: const 1; cli: [nm+0x1a58]!=0 */
  uintptr_t           np_is_hosting_off; /* 0 on srv, 0x1a58 on cli */
  SjWin64Rvas_Zip        zip;
  SjWin64Rvas_Anim       anim;
  SjWin64Rvas_Core       core;
  SjWin64Rvas_Spatial    spatial;
  SjWin64Rvas_Bullet     bullet;
  SjWin64Rvas_Nv         nv;
  SjWin64Rvas_Proxies    proxies;
  SjWin64Rvas_Direct     direct;
  SjWin64Rvas_Rm3        rm3;
  SjWin64LunaClassRva luna[SJ_DST_WIN64_LUNA_NCLASSES];
} SjWin64EngineRvas;

static const SjWin64EngineRvas g_sj_win64_rvas_srv_active = {
  0x600000u, /* includes g_overlapping */
  0,
  0x220000UL,
  0x56d460UL,
  0x026690UL,
  0x026690UL,
  0x000000UL,
  /* zip: Phase 1 — Opt 11: Mmap ZIP & Reusable LLP64 Zlib 1.2.3 */
  {
    0x123ef0UL, /* kleiloadlua */
    0x275d40UL, /* zlib_inflate_reset */
    0x275db0UL, /* zlib_inflate_init2 */
    0x275ff0UL, /* zlib_inflate */
    0x277a10UL, /* zlib_inflate_end */
  },
  /* anim: Phase 1 — Opt 12: cAnimManager::FindBuild & FindAnim Caches */
  {
    0x1451d0UL, /* find_anim */
    0x1453a0UL, /* find_build */
    0x1447e0UL, /* get_facing */
  },
  /* core: Phase 1 — Opts 2/3/4/5/6/15/28/30/32: Core Loop, StringHash & EntityManager */
  {
    0x0fa5d0UL, /* sim_update_gc */
    0x00b970UL, /* mat4_mul */
    0x321480UL, /* mat4_transpose */
    0x369a20UL, /* string_hash */
    0x114e50UL, /* entmgr_postupdate */
    0x20fe70UL, /* comp_postupdate_noop */
    0x45be90UL, /* vtbl_soundemitter */
    0x09d4a0UL, /* fn_soundemitter_pu */
    0x45df20UL, /* vtbl_follower */
    0x0b03f0UL, /* fn_follower_pu */
    0x115f40UL, /* entmgr_get_by_guid */
    0x11b170UL, /* em_update */
    0x114fa0UL, /* em_wallupdate */
    0x119890UL, /* em_flush_pending */
  },
  /* spatial: Phase 2 — Opts 7/8/26/29: SpatialHash, cTagSet & FindEntities v5.5 */
  {
    0x11a590UL, /* query_cached */
    0x11a2b0UL, /* query_raw */
    0x1135f0UL, /* cell_circle */
    0x119cf0UL, /* vis_cached */
    0x119bc0UL, /* vis_raw */
    0x12d4b0UL, /* sim_find_entities */
    0x11c9b0UL, /* em_find_entities */
    0x3732c0UL, /* tagset_ctor */
    0x3732e0UL, /* tagset_dtor */
    0x373900UL, /* tagset_has_tag */
    0x373580UL, /* tagset_add_tag */
    0x373520UL, /* tagset_rem_tag */
    0x1257a0UL, /* parse_tag_table */
    0x14d900UL, /* vec_reserve */
    0x1377b0UL, /* vec_insert_n */
    0x14b8e0UL, /* klei_free */
    0x106340UL, /* ent_upd_cached_pos */
    0x11e8e0UL, /* em_upd_ent_pos */
    0x11d800UL, /* sh_upd_ent_pos */
  },
  /* bullet: Phase 2 — Opts 1A-1E & 17-22/25: Bullet Physics & Transform Sync */
  {
    0x4c2100UL, /* cache_vtable */
    0x39e170UL, /* cache_dtor */
    0x39dff0UL, /* cache_add */
    0x39d420UL, /* cache_remove */
    0x39d320UL, /* cache_rm_contain */
    0x39d280UL, /* cache_clean_pair */
    0x39d730UL, /* cache_clean_proxy */
    0x39d350UL, /* cache_find_pair */
    0x5ff9b0UL, /* g_overlapping */
    0x3971b4UL, /* dbvt_ctor_defer */
    0x3970e9UL, /* dbvt_reset_defer */
    0x0a1c5eUL, /* phys_deser_typo */
    0x4c0e20UL, /* ddw_vtable */
    0x37d610UL, /* step_sim */
    0x56c298UL, /* aligned_alloc_ptr */
    0x56c2a0UL, /* aligned_free_ptr */
    0x377b10UL, /* aligned_alloc_def */
    0x377ac0UL, /* aligned_free_def */
    0x37a8d0UL, /* apply_damping */
    0x37ba40UL, /* predict_integrated */
    0x381cf0UL, /* create_pred_cont */
    0x3c8ea0UL, /* uf_sort_islands */
    0x37db00UL, /* integ_transforms */
    0x37c760UL, /* proceed_to_tr */
    0x37ad70UL, /* set_mass_props */
    0x37baf0UL, /* update_inertia */
    0x37d890UL, /* update_act_state */
    0x5ff534UL, /* disable_deact_b */
    0x56c2f8UL, /* deact_time_f32 */
    0x0a1176UL, /* phys_setshape_dup */
    0x4c10c0UL, /* comp_shape_vtbl */
    0x384970UL, /* comp_get_aabb */
    0x384d20UL, /* comp_calc_iner */
    0x385510UL, /* comp_get_margin */
    0x37e050UL, /* pred_uncon */
    0x399078UL, /* dbvt_clean_site */
    0x399107UL, /* dbvt_clean_end */
    0x09f1d0UL, /* phys_set_cmask_cpp */
    0x09f250UL, /* phys_set_collides_cpp */
    0x09f2c0UL, /* phys_set_cgroup_cpp */
    0x09ec40UL, /* phys_add_to_world */
    0x09ecc0UL, /* phys_rem_from_world */
    0x09f340UL, /* phys_update_active */
    0x4c1ca0UL, /* dbvt_bp_vtbl */
    0x37d550UL, /* sync_motion_states */
    0x37d4c0UL, /* sync_single_motion */
    0x45c218UL, /* phys_motion_vtbl */
    0x56d1a2UL, /* phys_threaded_flag */
    0x0979d0UL, /* tr_setpos_inner */
    0x033c70UL, /* tr_set_listener */
  },
  /* nv: Phase 3 — Opt 16: Fast Scalar & net_string Lua set/set_local */
  {
    0x10c280UL, /* set_local_thunk */
    0x10c2a0UL, /* set_thunk */
    0x109e10UL, /* mark_dirty */
    0x1759d0UL, /* nm_get_ent_by_netid */
  },
  /* proxies: Phase 3 — Opt 13: Fast C++ Proxy Hot Paths */
  {
    0x1206b0UL, /* ent_has_any_tag */
    0x1207e0UL, /* ent_has_all_tags */
    0x084e00UL, /* phys_set_cmask_proxy */
    0x1212e0UL, /* ent_set_parent_proxy */
    0x10a840UL, /* ent_set_parent_cpp */
    0x0799c0UL, /* pf_is_clear_proxy */
    0x0b2ec0UL, /* pf_world_to_tile */
    0x0b4a30UL, /* pf_is_clear_cpp */
    0x12d2c0UL, /* sim_find_ents_reg */
    0x11cb00UL, /* em_find_ents_reg */
    0x07b380UL, /* map_get_tcoords_proxy */
    0x07b4d0UL, /* map_get_txy_proxy */
    0x123c30UL, /* lua_toarrayornil */
    0x425800UL, /* lual_checkinteger */
  },
  /* direct: Phase 3 — Opts 10/24/32: Direct-Bridge C++ Leaf Callees & Constants */
  {
    0x368f60UL, /* fn_hs_intern */
    0x368720UL, /* fn_hs_ctor */
    0x01d850UL, /* fn_color4_ctor */
    0x106a00UL, /* fn_ent_set_vis */
    0x1060c0UL, /* fn_ent_set_aabb */
    0x105ef0UL, /* fn_ent_set_prefab */
    0x0434f0UL, /* fn_ent_add_tag */
    0x043310UL, /* fn_ent_remove_tag */
    0x108880UL, /* fn_ent_set_pristine */
    0x109750UL, /* fn_ent_retire */
    0x106510UL, /* fn_ent_can_pred_mvmt */
    0x107080UL, /* fn_ent_on_spawned */
    0x097aa0UL, /* fn_tr_set_pos */
    0x097c50UL, /* fn_tr_set_rot */
    0x097bb0UL, /* fn_tr_set_scale */
    0x095a50UL, /* fn_tr_get_facingrot */
    0x098460UL, /* fn_tr_set_facingmodel */
    0x095c40UL, /* fn_tr_clr_hist */
    0x0970e0UL, /* fn_tr_update */
    0x095ce0UL, /* fn_tr_set_on_plat */
    0x09fd50UL, /* fn_phys_set_pos */
    0x0a03b0UL, /* fn_phys_set_vel */
    0x0a0450UL, /* fn_phys_set_mvel */
    0x0a0510UL, /* fn_phys_set_mvelovr */
    0x0a0560UL, /* fn_phys_clr_mvelovr */
    0x0a13b0UL, /* fn_phys_stop */
    0x0a1360UL, /* fn_phys_set_damp */
    0x09f1d0UL, /* fn_phys_set_cmask */
    0x09f2c0UL, /* fn_phys_set_cgroup */
    0x09f020UL, /* fn_phys_set_mass */
    0x09f0a0UL, /* fn_phys_set_tmass0 */
    0x09f950UL, /* fn_phys_set_collides */
    0x09f8c0UL, /* fn_phys_set_active */
    0x09f8f0UL, /* fn_phys_set_dontrem */
    0x09f190UL, /* fn_phys_set_frict */
    0x09f150UL, /* fn_phys_set_restit */
    0x09eba0UL, /* fn_phys_clr_hist */
    0x0a0b80UL, /* fn_phys_set_shape */
    0x09fa10UL, /* fn_phys_get_vel */
    0x0a1370UL, /* fn_phys_get_mspeed */
    0x0411e0UL, /* fn_anim_play */
    0x041d80UL, /* fn_anim_push */
    0x03d790UL, /* fn_anim_set_build */
    0x039a40UL, /* fn_anim_buildhassym */
    0x03c920UL, /* fn_anim_set_bank */
    0x0412a0UL, /* fn_anim_set_bankplay */
    0x0399f0UL, /* fn_anim_set_layer */
    0x03d190UL, /* fn_anim_set_scale */
    0x03a130UL, /* fn_anim_set_dtest */
    0x03a160UL, /* fn_anim_set_dwrite */
    0x03a190UL, /* fn_anim_set_dbias */
    0x039be0UL, /* fn_anim_done */
    0x041a60UL, /* fn_anim_hide */
    0x040f00UL, /* fn_anim_show */
    0x039c20UL, /* fn_anim_hide_sym */
    0x039c60UL, /* fn_anim_show_sym */
    0x03a0f0UL, /* fn_anim_set_paused */
    0x03cb70UL, /* fn_anim_set_pct */
    0x03bd60UL, /* fn_anim_set_hue */
    0x03cbb0UL, /* fn_anim_set_sat */
    0x03cc50UL, /* fn_anim_set_bri */
    0x03ca90UL, /* fn_anim_set_time */
    0x03cac0UL, /* fn_anim_set_frame */
    0x03a310UL, /* fn_anim_set_dtmult */
    0x03a2f0UL, /* fn_anim_set_raytest */
    0x0398a0UL, /* fn_anim_clr_allsym */
    0x039860UL, /* fn_anim_clr_sym */
    0x039d40UL, /* fn_anim_set_finoff */
    0x03a1c0UL, /* fn_anim_set_sortord */
    0x03a260UL, /* fn_anim_set_orient */
    0x040fd0UL, /* fn_anim_set_bloom */
    0x03a210UL, /* fn_anim_set_haunted */
    0x03d0a0UL, /* fn_anim_set_lightovr */
    0x03a340UL, /* fn_anim_set_floatp */
    0x039940UL, /* fn_anim_use_ptfilt */
    0x039a30UL, /* fn_anim_make_fdirty */
    0x03a460UL, /* fn_anim_get_len */
    0x03a480UL, /* fn_anim_get_time */
    0x03a2d0UL, /* fn_anim_get_nframes */
    0x03a2a0UL, /* fn_anim_get_frame */
    0x03ce90UL, /* fn_anim_ovr_shade */
    0x03c080UL, /* fn_anim_set_erosion */
    0x039280UL, /* fn_anim_set_hat_off */
    0x042e90UL, /* fn_anim_set_csbo */
    0x03bce0UL, /* fn_anim_set_addcol */
    0x03bd30UL, /* fn_anim_set_multcol */
    0x03be60UL, /* fn_anim_ovr_multcol */
    0x0a27c0UL, /* fn_net_get_client */
    0x174d90UL, /* fn_netmgr_listing */
    0x0c6150UL, /* fn_map_get_tile_xy */
    0x0c6260UL, /* fn_map_get_tile */
    0x0c6880UL, /* fn_map_is_vground */
    0x0c6f60UL, /* fn_map_is_notvalid */
    0x0c5810UL, /* fn_map_get_nodeid_pt */
    0x0c5900UL, /* fn_map_get_tilenode */
    0x0c5940UL, /* fn_map_get_tcenter3 */
    0x0c63c0UL, /* fn_map_tile_visited */
    0x0c61d0UL, /* fn_map_get_tcoords */
    0x0c5790UL, /* fn_map_get_txy */
    0x0435a0UL, /* fn_light_enable */
    0x043640UL, /* fn_light_set_rad */
    0x043670UL, /* fn_light_set_falloff */
    0x0436a0UL, /* fn_light_set_intens */
    0x043110UL, /* fn_light_set_colour */
    0x0430f0UL, /* fn_light_en_climod */
    0x0a7ca0UL, /* fn_lw_time_in_light */
    0x0a7cd0UL, /* fn_lw_time_in_dark */
    0x0a7c40UL, /* fn_lw_set_lthresh */
    0x0a7c60UL, /* fn_lw_set_mthresh */
    0x0a7c80UL, /* fn_lw_set_dthresh */
    0x093370UL, /* fn_gc_on_creep */
    0x05c3e0UL, /* fn_rm_is_on_road */
    0x0b3f80UL, /* fn_pf_has_wall */
    0x0b3e70UL, /* fn_pf_get_status */
    0x0b8d30UL, /* fn_pf_kill_search */
    0x0b2ec0UL, /* fn_pf_pos_to_cell */
    0x0b40c0UL, /* fn_pf_has_hoppable */
    0x0b5ba0UL, /* fn_pf_add_wall */
    0x0b5c80UL, /* fn_pf_rem_wall */
    0x092380UL, /* fn_ds_set_size */
    0x0923b0UL, /* fn_ds_enable */
    0x043a00UL, /* fn_mm_set_icon */
    0x0439f0UL, /* fn_mm_set_prio */
    0x043a80UL, /* fn_mm_set_enabled */
    0x09da60UL, /* fn_snd_kill */
    0x09d8c0UL, /* fn_snd_killall */
    0x09dcd0UL, /* fn_snd_play1 */
    0x09df50UL, /* fn_snd_play2 */
    0x09e210UL, /* fn_snd_set_vol */
    0x09afe0UL, /* fn_snd_playing */
    0x09e5f0UL, /* fn_snd_set_mute */
    0x09e380UL, /* fn_snd_setparam */
    0x0afad0UL, /* fn_fol_set_offset */
    0x0afe00UL, /* fn_fol_stop */
    0x0af860UL, /* fn_fol_is_following */
    0x1196d0UL, /* fn_em_create_ent */
    0x14bbf0UL, /* fn_klei_alloc */
    0x11f9c0UL, /* fn_ent_proxy_ctor */
    0x5f1330UL, /* ent_proxy_ctr */
    0x174920UL, /* fn_nm_reference */
    0x0ff2e0UL, /* fn_sim_call_lua */
    0x5226a0UL, /* const_deg2rad */
    0x461c70UL, /* const_ticktime */
    0x46a168UL, /* const_anim_noframe */
    0x56c000UL, /* g_empty_debug_str */
    0x44ee18UL, /* iat_clock */
  },
  /* rm3: Phase 4 — Opts 14/23/31 (+ Unified Client Opt 2): Replication & RM3 */
  {
    0x3301a0UL, /* send_ser_if_chg */
    0x0a2e60UL, /* netcomp_serialize */
    0x0a2880UL, /* netcomp_postser */
    0x1086e0UL, /* ent_serialize_fn */
    0x108e30UL, /* ent_postser_fn */
    0x107c70UL, /* ent_serialize_tags */
    0x32daf0UL, /* bs_write_bits */
    0x32cf60UL, /* bs_reset */
    0x32d430UL, /* bs_add_bits_realloc */
    0x32dcc0UL, /* bs_write_bs */
    0x596640UL, /* bs_netorder_guard */
    0x59663cUL, /* bs_netorder_flag */
    0x330361UL, /* ssic_bsw_1 */
    0x3303f8UL, /* ssic_bsw_2 */
    0x33047bUL, /* ssic_bsw_3 */
    0x3304e3UL, /* ssic_bsw_4 */
    0x45c490UL, /* vtbl_netcomp_rm3 */
    0x02af10UL, /* comp_getnet_this */
    0x127bf0UL, /* comp_getnet_null */
    0x20f730UL, /* comp_uses32_false */
    0x32ea20UL, /* comp_uses32_true */
    0x454c00UL, /* vtbl_comp_dynshadow */
    0x454cc0UL, /* vtbl_comp_dynshadow2 */
    0x454e40UL, /* vtbl_comp_follower */
    0x456210UL, /* vtbl_comp_light */
    0x4563d0UL, /* vtbl_comp_minimap */
    0x45ba10UL, /* vtbl_comp_transform */
    0x45be90UL, /* vtbl_comp_soundemit */
    0x455f00UL, /* vtbl_comp_animstate */
    0x45c2d0UL, /* vtbl_comp_physics */
    0x45cc00UL, /* vtbl_comp_shardcli */
    0x45d080UL, /* vtbl_comp_lightwatch */
    0x45e890UL, /* vtbl_comp_mapexpl */
    0x1f7a00UL, /* set_vismask */
    0x1f76a0UL, /* remove_all_maps */
    0x1f75b0UL, /* vis_remove */
    0x1f7710UL, /* vis_insert */
    0x1f7c50UL, /* update_preser */
    0x332f40UL, /* dereference */
    0x32f950UL, /* dereference_list */
  },
  /* luna[33]: 18 proxy + 15 net_* classes */
  {
    { "Entity", 0x120cc0UL, 0x523658UL, 0x523660UL, 0x000000UL },
    { "Transform", 0x08f3b0UL, 0x5223c8UL, 0x5223d0UL, 0x000000UL },
    { "Physics", 0x083b60UL, 0x520f68UL, 0x520f70UL, 0x000000UL },
    { "AnimState", 0x085b40UL, 0x521408UL, 0x521410UL, 0x000000UL },
    { "Network", 0x08e020UL, 0x5221c8UL, 0x5221d0UL, 0x000000UL },
    { "Map", 0x07b890UL, 0x5202e8UL, 0x5202f0UL, 0x000000UL },
    { "Sim", 0x12a7a0UL, 0x523bb8UL, 0x523bc0UL, 0x000000UL },
    { "SoundEmitter", 0x089f40UL, 0x521ea0UL, 0x521eb0UL, 0x000000UL },
    { "Light", 0x082c90UL, 0x520dd0UL, 0x520de0UL, 0x000000UL },
    { "LightWatcher", 0x076bd0UL, 0x51fe50UL, 0x51fe60UL, 0x000000UL },
    { "DynamicShadow", 0x0752c0UL, 0x51fde8UL, 0x51fdf0UL, 0x000000UL },
    { "MiniMapEntity", 0x073320UL, 0x51fc08UL, 0x51fc10UL, 0x000000UL },
    { "Follower", 0x06cd30UL, 0x51f330UL, 0x51f340UL, 0x000000UL },
    { "NetworkProxy", 0x1cf410UL, 0x527508UL, 0x527510UL, 0x000000UL },
    { "Pathfinder", 0x07a160UL, 0x520170UL, 0x520180UL, 0x000000UL },
    { "GroundCreep", 0x0587c0UL, 0x51df70UL, 0x51df80UL, 0x000000UL },
    { "GroundCreepEntity", 0x058a90UL, 0x51df78UL, 0x51e070UL, 0x000000UL },
    { "RoadManager", 0x05bbb0UL, 0x51e190UL, 0x51e1a0UL, 0x000000UL },
    { "net_float", 0x10cb20UL, 0x522f40UL, 0x522f50UL, 0x462e70UL },
    { "net_byte", 0x10ccb0UL, 0x522fb0UL, 0x522fc0UL, 0x462ec0UL },
    { "net_shortint", 0x10ce40UL, 0x523020UL, 0x523030UL, 0x462f10UL },
    { "net_ushortint", 0x10cfd0UL, 0x523090UL, 0x5230a0UL, 0x462f60UL },
    { "net_int", 0x10d160UL, 0x523100UL, 0x523110UL, 0x462fb0UL },
    { "net_uint", 0x10d2f0UL, 0x523170UL, 0x523180UL, 0x463000UL },
    { "net_bool", 0x10c4e0UL, 0x5231e0UL, 0x5231f0UL, 0x463050UL },
    { "net_hash", 0x10c670UL, 0x523250UL, 0x523260UL, 0x4630a0UL },
    { "net_string", 0x10c800UL, 0x5232c0UL, 0x5232d0UL, 0x4630f0UL },
    { "net_entity", 0x10c990UL, 0x523330UL, 0x523340UL, 0x463140UL },
    { "net_bytearray", 0x10d480UL, 0x5233a0UL, 0x5233b0UL, 0x000000UL },
    { "net_tinybyte", 0x10d610UL, 0x523410UL, 0x523420UL, 0x463190UL },
    { "net_smallbyte", 0x10d7a0UL, 0x523480UL, 0x523490UL, 0x4631e0UL },
    { "net_smallbytearray", 0x10d930UL, 0x5234f0UL, 0x523500UL, 0x000000UL },
    { "net_ushortarray", 0x10dac0UL, 0x523560UL, 0x523570UL, 0x000000UL },
  }
};

static const SjWin64EngineRvas g_sj_win64_rvas_cli_active = {
  0x697000u, /* includes g_overlapping */
  1,
  0x280000UL,
  0x604b30UL,
  0x2184e0UL,
  0x218500UL,
  0x001a58UL,
  /* zip: Phase 1 — Opt 11: Mmap ZIP & Reusable LLP64 Zlib 1.2.3 */
  {
    0x12f9b0UL, /* kleiloadlua */
    0x2caf20UL, /* zlib_inflate_reset */
    0x2caf90UL, /* zlib_inflate_init2 */
    0x2cb1d0UL, /* zlib_inflate */
    0x2ccbf0UL, /* zlib_inflate_end */
  },
  /* anim: Phase 1 — Opt 12: cAnimManager::FindBuild & FindAnim Caches */
  {
    0x174b00UL, /* find_anim */
    0x174cd0UL, /* find_build */
    0x174120UL, /* get_facing */
  },
  /* core: Phase 1 — Opts 2/3/4/5/6/15/28/30/32: Core Loop, StringHash & EntityManager */
  {
    0x105e40UL, /* sim_update_gc */
    0x00b880UL, /* mat4_mul */
    0x3830d0UL, /* mat4_transpose */
    0x3cfd90UL, /* string_hash */
    0x11f930UL, /* entmgr_postupdate */
    0x182520UL, /* comp_postupdate_noop */
    0x4d3810UL, /* vtbl_soundemitter */
    0x0a7050UL, /* fn_soundemitter_pu */
    0x4d5b20UL, /* vtbl_follower */
    0x0ba070UL, /* fn_follower_pu */
    0x1212d0UL, /* entmgr_get_by_guid */
    0x126480UL, /* em_update */
    0x11fab0UL, /* em_wallupdate */
    0x124b10UL, /* em_flush_pending */
  },
  /* spatial: Phase 2 — Opts 7/8/26/29: SpatialHash, cTagSet & FindEntities v5.5 */
  {
    0x1258a0UL, /* query_cached */
    0x1255c0UL, /* query_raw */
    0x11e100UL, /* cell_circle */
    0x124f70UL, /* vis_cached */
    0x124e40UL, /* vis_raw */
    0x13c230UL, /* sim_find_entities */
    0x127c90UL, /* em_find_entities */
    0x3da4e0UL, /* tagset_ctor */
    0x3da500UL, /* tagset_dtor */
    0x3dabd0UL, /* tagset_has_tag */
    0x3da7d0UL, /* tagset_add_tag */
    0x3da770UL, /* tagset_rem_tag */
    0x131260UL, /* parse_tag_table */
    0x141b60UL, /* vec_reserve */
    0x0a4900UL, /* vec_insert_n */
    0x18af80UL, /* klei_free */
    0x111220UL, /* ent_upd_cached_pos */
    0x129c40UL, /* em_upd_ent_pos */
    0x128b10UL, /* sh_upd_ent_pos */
  },
  /* bullet: Phase 2 — Opts 1A-1E & 17-22/25: Bullet Physics & Transform Sync */
  {
    0x54f500UL, /* cache_vtable */
    0x405e30UL, /* cache_dtor */
    0x405cb0UL, /* cache_add */
    0x4050f0UL, /* cache_remove */
    0x404ff0UL, /* cache_rm_contain */
    0x404f50UL, /* cache_clean_pair */
    0x405400UL, /* cache_clean_proxy */
    0x405020UL, /* cache_find_pair */
    0x696a00UL, /* g_overlapping */
    0x3fed44UL, /* dbvt_ctor_defer */
    0x3fec79UL, /* dbvt_reset_defer */
    0x0ab95eUL, /* phys_deser_typo */
    0x54e240UL, /* ddw_vtable */
    0x3e5260UL, /* step_sim */
    0x603968UL, /* aligned_alloc_ptr */
    0x603970UL, /* aligned_free_ptr */
    0x3df780UL, /* aligned_alloc_def */
    0x3df730UL, /* aligned_free_def */
    0x3e2520UL, /* apply_damping */
    0x3e3690UL, /* predict_integrated */
    0x3e9940UL, /* create_pred_cont */
    0x430aa0UL, /* uf_sort_islands */
    0x3e5750UL, /* integ_transforms */
    0x3e43b0UL, /* proceed_to_tr */
    0x3e29c0UL, /* set_mass_props */
    0x3e3740UL, /* update_inertia */
    0x3e54e0UL, /* update_act_state */
    0x696584UL, /* disable_deact_b */
    0x6039c8UL, /* deact_time_f32 */
    0x0aaec3UL, /* phys_setshape_dup */
    0x54e4e0UL, /* comp_shape_vtbl */
    0x3ec570UL, /* comp_get_aabb */
    0x3ec920UL, /* comp_calc_iner */
    0x3ed100UL, /* comp_get_margin */
    0x3e5ca0UL, /* pred_uncon */
    0x400c08UL, /* dbvt_clean_site */
    0x400c97UL, /* dbvt_clean_end */
    0x0a8db0UL, /* phys_set_cmask_cpp */
    0x0a8e70UL, /* phys_set_collides_cpp */
    0x0a8ee0UL, /* phys_set_cgroup_cpp */
    0x0a87e0UL, /* phys_add_to_world */
    0x0a8860UL, /* phys_rem_from_world */
    0x0a8fa0UL, /* phys_update_active */
    0x54f090UL, /* dbvt_bp_vtbl */
    0x3e51a0UL, /* sync_motion_states */
    0x3e5110UL, /* sync_single_motion */
    0x4d3ba8UL, /* phys_motion_vtbl */
    0x604862UL, /* phys_threaded_flag */
    0x0a1330UL, /* tr_setpos_inner */
    0x038310UL, /* tr_set_listener */
  },
  /* nv: Phase 3 — Opt 16: Fast Scalar & net_string Lua set/set_local */
  {
    0x116e00UL, /* set_local_thunk */
    0x116e20UL, /* set_thunk */
    0x114980UL, /* mark_dirty */
    0x1bcf50UL, /* nm_get_ent_by_netid */
  },
  /* proxies: Phase 3 — Opt 13: Fast C++ Proxy Hot Paths */
  {
    0x12bd80UL, /* ent_has_any_tag */
    0x12beb0UL, /* ent_has_all_tags */
    0x08ee00UL, /* phys_set_cmask_proxy */
    0x12c9b0UL, /* ent_set_parent_proxy */
    0x1153b0UL, /* ent_set_parent_cpp */
    0x083860UL, /* pf_is_clear_proxy */
    0x0bc040UL, /* pf_world_to_tile */
    0x0bda10UL, /* pf_is_clear_cpp */
    0x13c040UL, /* sim_find_ents_reg */
    0x127de0UL, /* em_find_ents_reg */
    0x085240UL, /* map_get_tcoords_proxy */
    0x085390UL, /* map_get_txy_proxy */
    0x12f6f0UL, /* lua_toarrayornil */
    0x48cf50UL, /* lual_checkinteger */
  },
  /* direct: Phase 3 — Opts 10/24/32: Direct-Bridge C++ Leaf Callees & Constants */
  {
    0x3cf140UL, /* fn_hs_intern */
    0x3ce9d0UL, /* fn_hs_ctor */
    0x01eea0UL, /* fn_color4_ctor */
    0x1118f0UL, /* fn_ent_set_vis */
    0x110fa0UL, /* fn_ent_set_aabb */
    0x110d80UL, /* fn_ent_set_prefab */
    0x0472d0UL, /* fn_ent_add_tag */
    0x0470f0UL, /* fn_ent_remove_tag */
    0x113410UL, /* fn_ent_set_pristine */
    0x1142e0UL, /* fn_ent_retire */
    0x1113f0UL, /* fn_ent_can_pred_mvmt */
    0x1123d0UL, /* fn_ent_on_spawned */
    0x0a1400UL, /* fn_tr_set_pos */
    0x0a15b0UL, /* fn_tr_set_rot */
    0x0a1510UL, /* fn_tr_set_scale */
    0x09f320UL, /* fn_tr_get_facingrot */
    0x0a1dc0UL, /* fn_tr_set_facingmodel */
    0x09f510UL, /* fn_tr_clr_hist */
    0x0a0a40UL, /* fn_tr_update */
    0x09f5b0UL, /* fn_tr_set_on_plat */
    0x0a9a40UL, /* fn_phys_set_pos */
    0x0aa0a0UL, /* fn_phys_set_vel */
    0x0aa140UL, /* fn_phys_set_mvel */
    0x0aa200UL, /* fn_phys_set_mvelovr */
    0x0aa250UL, /* fn_phys_clr_mvelovr */
    0x0ab100UL, /* fn_phys_stop */
    0x0ab0b0UL, /* fn_phys_set_damp */
    0x0a8db0UL, /* fn_phys_set_cmask */
    0x0a8ee0UL, /* fn_phys_set_cgroup */
    0x0a8c00UL, /* fn_phys_set_mass */
    0x0a8c80UL, /* fn_phys_set_tmass0 */
    0x0a95f0UL, /* fn_phys_set_collides */
    0x0a9520UL, /* fn_phys_set_active */
    0x0a9550UL, /* fn_phys_set_dontrem */
    0x0a8d70UL, /* fn_phys_set_frict */
    0x0a8d30UL, /* fn_phys_set_restit */
    0x0a8740UL, /* fn_phys_clr_hist */
    0x0aa8a0UL, /* fn_phys_set_shape */
    0x0a96b0UL, /* fn_phys_get_vel */
    0x0ab0c0UL, /* fn_phys_get_mspeed */
    0x044fc0UL, /* fn_anim_play */
    0x045b60UL, /* fn_anim_push */
    0x041960UL, /* fn_anim_set_build */
    0x03e070UL, /* fn_anim_buildhassym */
    0x040ed0UL, /* fn_anim_set_bank */
    0x045080UL, /* fn_anim_set_bankplay */
    0x03e020UL, /* fn_anim_set_layer */
    0x041740UL, /* fn_anim_set_scale */
    0x03e760UL, /* fn_anim_set_dtest */
    0x03e790UL, /* fn_anim_set_dwrite */
    0x03e7c0UL, /* fn_anim_set_dbias */
    0x03e210UL, /* fn_anim_done */
    0x045840UL, /* fn_anim_hide */
    0x044ce0UL, /* fn_anim_show */
    0x03e250UL, /* fn_anim_hide_sym */
    0x03e290UL, /* fn_anim_show_sym */
    0x03e720UL, /* fn_anim_set_paused */
    0x041120UL, /* fn_anim_set_pct */
    0x040390UL, /* fn_anim_set_hue */
    0x041160UL, /* fn_anim_set_sat */
    0x041200UL, /* fn_anim_set_bri */
    0x041040UL, /* fn_anim_set_time */
    0x041070UL, /* fn_anim_set_frame */
    0x03e940UL, /* fn_anim_set_dtmult */
    0x03e920UL, /* fn_anim_set_raytest */
    0x03ded0UL, /* fn_anim_clr_allsym */
    0x03de90UL, /* fn_anim_clr_sym */
    0x03e370UL, /* fn_anim_set_finoff */
    0x03e7f0UL, /* fn_anim_set_sortord */
    0x03e890UL, /* fn_anim_set_orient */
    0x044db0UL, /* fn_anim_set_bloom */
    0x03e840UL, /* fn_anim_set_haunted */
    0x041650UL, /* fn_anim_set_lightovr */
    0x03e970UL, /* fn_anim_set_floatp */
    0x03df70UL, /* fn_anim_use_ptfilt */
    0x03e060UL, /* fn_anim_make_fdirty */
    0x03ea90UL, /* fn_anim_get_len */
    0x03eab0UL, /* fn_anim_get_time */
    0x03e900UL, /* fn_anim_get_nframes */
    0x03e8d0UL, /* fn_anim_get_frame */
    0x041440UL, /* fn_anim_ovr_shade */
    0x0406b0UL, /* fn_anim_set_erosion */
    0x03d8b0UL, /* fn_anim_set_hat_off */
    0x046c70UL, /* fn_anim_set_csbo */
    0x040310UL, /* fn_anim_set_addcol */
    0x040360UL, /* fn_anim_set_multcol */
    0x040490UL, /* fn_anim_ovr_multcol */
    0x0ac4d0UL, /* fn_net_get_client */
    0x1bc290UL, /* fn_netmgr_listing */
    0x0ce8f0UL, /* fn_map_get_tile_xy */
    0x0cea00UL, /* fn_map_get_tile */
    0x0cf020UL, /* fn_map_is_vground */
    0x0cf700UL, /* fn_map_is_notvalid */
    0x0cdfb0UL, /* fn_map_get_nodeid_pt */
    0x0ce0a0UL, /* fn_map_get_tilenode */
    0x0ce0e0UL, /* fn_map_get_tcenter3 */
    0x0ceb60UL, /* fn_map_tile_visited */
    0x0ce970UL, /* fn_map_get_tcoords */
    0x0cdf30UL, /* fn_map_get_txy */
    0x047380UL, /* fn_light_enable */
    0x047420UL, /* fn_light_set_rad */
    0x047450UL, /* fn_light_set_falloff */
    0x047480UL, /* fn_light_set_intens */
    0x046ee0UL, /* fn_light_set_colour */
    0x046ec0UL, /* fn_light_en_climod */
    0x0b16e0UL, /* fn_lw_time_in_light */
    0x0b1710UL, /* fn_lw_time_in_dark */
    0x0b1680UL, /* fn_lw_set_lthresh */
    0x0b16a0UL, /* fn_lw_set_mthresh */
    0x0b16c0UL, /* fn_lw_set_dthresh */
    0x09cd80UL, /* fn_gc_on_creep */
    0x065c80UL, /* fn_rm_is_on_road */
    0x0bd020UL, /* fn_pf_has_wall */
    0x0bcf10UL, /* fn_pf_get_status */
    0x0c1970UL, /* fn_pf_kill_search */
    0x0bc040UL, /* fn_pf_pos_to_cell */
    0x0bd160UL, /* fn_pf_has_hoppable */
    0x0be750UL, /* fn_pf_add_wall */
    0x0be8e0UL, /* fn_pf_rem_wall */
    0x09bd60UL, /* fn_ds_set_size */
    0x09bd90UL, /* fn_ds_enable */
    0x0477d0UL, /* fn_mm_set_icon */
    0x0477c0UL, /* fn_mm_set_prio */
    0x047850UL, /* fn_mm_set_enabled */
    0x0a7610UL, /* fn_snd_kill */
    0x0a7470UL, /* fn_snd_killall */
    0x0a7880UL, /* fn_snd_play1 */
    0x0a7b00UL, /* fn_snd_play2 */
    0x0a7dc0UL, /* fn_snd_set_vol */
    0x0a4600UL, /* fn_snd_playing */
    0x0a81a0UL, /* fn_snd_set_mute */
    0x0a7f30UL, /* fn_snd_setparam */
    0x0b96b0UL, /* fn_fol_set_offset */
    0x0b9a80UL, /* fn_fol_stop */
    0x0b9450UL, /* fn_fol_is_following */
    0x124950UL, /* fn_em_create_ent */
    0x18b330UL, /* fn_klei_alloc */
    0x12b090UL, /* fn_ent_proxy_ctor */
    0x688200UL, /* ent_proxy_ctr */
    0x1bbd80UL, /* fn_nm_reference */
    0x10a160UL, /* fn_sim_call_lua */
    0x5b96b0UL, /* const_deg2rad */
    0x4da6f0UL, /* const_ticktime */
    0x4f07c8UL, /* const_anim_noframe */
    0x6036d0UL, /* g_empty_debug_str */
    0x4c2a48UL, /* iat_clock */
  },
  /* rm3: Phase 4 — Opts 14/23/31 (+ Unified Client Opt 2): Replication & RM3 */
  {
    0x396580UL, /* send_ser_if_chg */
    0x0acab0UL, /* netcomp_serialize */
    0x0ac590UL, /* netcomp_postser */
    0x113270UL, /* ent_serialize_fn */
    0x1139c0UL, /* ent_postser_fn */
    0x112940UL, /* ent_serialize_tags */
    0x393e30UL, /* bs_write_bits */
    0x393360UL, /* bs_reset */
    0x393830UL, /* bs_add_bits_realloc */
    0x3940b0UL, /* bs_write_bs */
    0x62d510UL, /* bs_netorder_guard */
    0x62d50cUL, /* bs_netorder_flag */
    0x396741UL, /* ssic_bsw_1 */
    0x3967d8UL, /* ssic_bsw_2 */
    0x39685bUL, /* ssic_bsw_3 */
    0x3968c3UL, /* ssic_bsw_4 */
    0x4d3f00UL, /* vtbl_netcomp_rm3 */
    0x02ce10UL, /* comp_getnet_this */
    0x17de80UL, /* comp_getnet_null */
    0x22f330UL, /* comp_uses32_false */
    0x01ebb0UL, /* comp_uses32_true */
    0x4c97d0UL, /* vtbl_comp_dynshadow */
    0x4c9890UL, /* vtbl_comp_dynshadow2 */
    0x4c9a10UL, /* vtbl_comp_follower */
    0x4cb0f0UL, /* vtbl_comp_light */
    0x4cb2c0UL, /* vtbl_comp_minimap */
    0x4d12f0UL, /* vtbl_comp_transform */
    0x4d3810UL, /* vtbl_comp_soundemit */
    0x4cade0UL, /* vtbl_comp_animstate */
    0x4d3d20UL, /* vtbl_comp_physics */
    0x4d4700UL, /* vtbl_comp_shardcli */
    0x4d4b80UL, /* vtbl_comp_lightwatch */
    0x4d6400UL, /* vtbl_comp_mapexpl */
    0x247190UL, /* set_vismask */
    0x246e30UL, /* remove_all_maps */
    0x246d40UL, /* vis_remove */
    0x246ea0UL, /* vis_insert */
    0x2473e0UL, /* update_preser */
    0x399320UL, /* dereference */
    0x395d30UL, /* dereference_list */
  },
  /* luna[33]: 18 proxy + 15 net_* classes */
  {
    { "Entity", 0x12c390UL, 0x5ba678UL, 0x5ba680UL, 0x000000UL },
    { "Transform", 0x098c70UL, 0x5b93d8UL, 0x5b93e0UL, 0x000000UL },
    { "Physics", 0x08db60UL, 0x5b7f78UL, 0x5b7f80UL, 0x000000UL },
    { "AnimState", 0x08fb60UL, 0x5b8418UL, 0x5b8420UL, 0x000000UL },
    { "Network", 0x0978c0UL, 0x5b91d8UL, 0x5b91e0UL, 0x000000UL },
    { "Map", 0x085750UL, 0x5b72f8UL, 0x5b7300UL, 0x000000UL },
    { "Sim", 0x137f80UL, 0x5babd8UL, 0x5babe0UL, 0x000000UL },
    { "SoundEmitter", 0x093f80UL, 0x5b8eb0UL, 0x5b8ec0UL, 0x000000UL },
    { "Light", 0x08cc70UL, 0x5b7de0UL, 0x5b7df0UL, 0x000000UL },
    { "LightWatcher", 0x080a50UL, 0x5b6e60UL, 0x5b6e70UL, 0x000000UL },
    { "DynamicShadow", 0x07f0e0UL, 0x5b6df8UL, 0x5b6e00UL, 0x000000UL },
    { "MiniMapEntity", 0x07d100UL, 0x5b6c18UL, 0x5b6c20UL, 0x000000UL },
    { "Follower", 0x0769d0UL, 0x5b6340UL, 0x5b6350UL, 0x000000UL },
    { "NetworkProxy", 0x21d570UL, 0x5beaa8UL, 0x5beab0UL, 0x000000UL },
    { "Pathfinder", 0x084000UL, 0x5b7180UL, 0x5b7190UL, 0x000000UL },
    { "GroundCreep", 0x062240UL, 0x5b4f80UL, 0x5b4f90UL, 0x000000UL },
    { "GroundCreepEntity", 0x062510UL, 0x5b4f88UL, 0x5b5080UL, 0x000000UL },
    { "RoadManager", 0x065510UL, 0x5b51a0UL, 0x5b51b0UL, 0x000000UL },
    { "net_float", 0x1176a0UL, 0x5b9f60UL, 0x5b9f70UL, 0x4db890UL },
    { "net_byte", 0x117830UL, 0x5b9fd0UL, 0x5b9fe0UL, 0x4db8e0UL },
    { "net_shortint", 0x1179c0UL, 0x5ba040UL, 0x5ba050UL, 0x4db930UL },
    { "net_ushortint", 0x117b50UL, 0x5ba0b0UL, 0x5ba0c0UL, 0x4db980UL },
    { "net_int", 0x117ce0UL, 0x5ba120UL, 0x5ba130UL, 0x4db9d0UL },
    { "net_uint", 0x117e70UL, 0x5ba190UL, 0x5ba1a0UL, 0x4dba20UL },
    { "net_bool", 0x117060UL, 0x5ba200UL, 0x5ba210UL, 0x4dba70UL },
    { "net_hash", 0x1171f0UL, 0x5ba270UL, 0x5ba280UL, 0x4dbac0UL },
    { "net_string", 0x117380UL, 0x5ba2e0UL, 0x5ba2f0UL, 0x4dbb10UL },
    { "net_entity", 0x117510UL, 0x5ba350UL, 0x5ba360UL, 0x4dbb60UL },
    { "net_bytearray", 0x118000UL, 0x5ba3c0UL, 0x5ba3d0UL, 0x000000UL },
    { "net_tinybyte", 0x118190UL, 0x5ba430UL, 0x5ba440UL, 0x4dbbb0UL },
    { "net_smallbyte", 0x118320UL, 0x5ba4a0UL, 0x5ba4b0UL, 0x4dbc00UL },
    { "net_smallbytearray", 0x1184b0UL, 0x5ba510UL, 0x5ba520UL, 0x000000UL },
    { "net_ushortarray", 0x118640UL, 0x5ba580UL, 0x5ba590UL, 0x000000UL },
  }
};

/* Resolve a Luna<T>::RegType entry RVA by method name from a table base.
   Each MSVC Luna<T>::RegType entry is 24 bytes: { const char *name, mfunc, sfunc },
   terminated by a NULL name pointer. Returns 0 if not found. */
static inline uintptr_t sj_win64_find_luna_reg_rva(uintptr_t exe_base,
                                                   uintptr_t reg_table_rva,
                                                   const char *method_name)
{
  size_t i;
  if (!exe_base || !reg_table_rva || !method_name)
    return 0;
  for (i = 0; i < 512u; i++) {
    uintptr_t entry_rva = reg_table_rva + i * 24u;
    const char *const *name_slot = (const char *const *)(exe_base + entry_rva);
    const char *nm = *name_slot;
    if (!nm)
      break;
    if (strcmp(nm, method_name) == 0)
      return entry_rva;
  }
  return 0;
}

#endif /* SJ_DST_WIN64_RVAS_H */
