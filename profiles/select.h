#pragma once
/* Compile one translation-unit pair per ABI into a single DLL per role. */
#ifndef FL_GAME_BUILD
#define FL_GAME_BUILD 768999
#endif
#define FL_COMBINE_(a,b) a##b
#define FL_COMBINE(a,b) FL_COMBINE_(a,b)
#include "capabilities.h"
#define FL_ALLOW_SHARD_RELOAD (FL_CAPS(FL_GAME_BUILD) & FL_CAP_SHARDS)
#define FL_STR_(a) #a
#define FL_STR(a) FL_STR_(a)
#define FL_BUILD_TEXT FL_STR(FL_GAME_BUILD)
#define FL_ENTRY FL_COMBINE(fl_open_,FL_GAME_BUILD)
#if FL_GAME_BUILD == 765779
#include "765779/engine.h"
#include "765779/physics.h"
#include "765779/layout.h"
#elif FL_GAME_BUILD == 768513
#include "768513/engine.h"
#include "768513/physics.h"
#include "768513/layout.h"
#elif FL_GAME_BUILD == 768736
#include "768736/engine.h"
#include "768736/physics.h"
#include "768736/layout.h"
#elif FL_GAME_BUILD == 768999
#include "768999/engine.h"
#include "768999/physics.h"
#include "768999/layout.h"
#else
#error Unreviewed FrameLab engine profile
#endif
/* A moved-entity queue changed only the manager layout in 768999.
   cEntity, its transform and Bullet retain independent field offsets. */
#if FL_GAME_BUILD == 768999
#define FL_EM_GRID 0x228
#define FL_EM_SLEEP 0x288
#define FL_EM_DIRTY 0x289
#define FL_EM_DEFERRED 1
#define FL_EM_ENTRY_SIZE 5
#else
#define FL_EM_GRID 0x208
#define FL_EM_SLEEP 0x268
#define FL_EM_DIRTY 0x269
#define FL_EM_DEFERRED 0
#define FL_EM_ENTRY_SIZE 10
#endif
#ifdef FL_NAMESPACED
#define FL_UNIQUE(x) FL_COMBINE(FL_COMBINE(x,_),FL_GAME_BUILD)
#define fl_context FL_UNIQUE(fl_context)
#define fl_api_luaL_checkinteger FL_UNIQUE(fl_api_luaL_checkinteger)
#define fl_api_luaL_checklstring FL_UNIQUE(fl_api_luaL_checklstring)
#define fl_api_luaL_checknumber FL_UNIQUE(fl_api_luaL_checknumber)
#define fl_api_luaL_loadbuffer FL_UNIQUE(fl_api_luaL_loadbuffer)
#define fl_api_luaL_optlstring FL_UNIQUE(fl_api_luaL_optlstring)
#define fl_api_luaL_ref FL_UNIQUE(fl_api_luaL_ref)
#define fl_api_lua_checkstack FL_UNIQUE(fl_api_lua_checkstack)
#define fl_api_lua_createtable FL_UNIQUE(fl_api_lua_createtable)
#define fl_api_lua_error FL_UNIQUE(fl_api_lua_error)
#define fl_api_lua_getfield FL_UNIQUE(fl_api_lua_getfield)
#define fl_api_lua_getinfo FL_UNIQUE(fl_api_lua_getinfo)
#define fl_api_lua_getmetatable FL_UNIQUE(fl_api_lua_getmetatable)
#define fl_api_lua_gettop FL_UNIQUE(fl_api_lua_gettop)
#define fl_api_lua_insert FL_UNIQUE(fl_api_lua_insert)
#define fl_api_lua_newuserdata FL_UNIQUE(fl_api_lua_newuserdata)
#define fl_api_lua_next FL_UNIQUE(fl_api_lua_next)
#define fl_api_lua_pcall FL_UNIQUE(fl_api_lua_pcall)
#define fl_api_lua_pushboolean FL_UNIQUE(fl_api_lua_pushboolean)
#define fl_api_lua_pushcclosure FL_UNIQUE(fl_api_lua_pushcclosure)
#define fl_api_lua_pushinteger FL_UNIQUE(fl_api_lua_pushinteger)
#define fl_api_lua_pushlightuserdata FL_UNIQUE(fl_api_lua_pushlightuserdata)
#define fl_api_lua_pushlstring FL_UNIQUE(fl_api_lua_pushlstring)
#define fl_api_lua_pushnil FL_UNIQUE(fl_api_lua_pushnil)
#define fl_api_lua_pushnumber FL_UNIQUE(fl_api_lua_pushnumber)
#define fl_api_lua_pushstring FL_UNIQUE(fl_api_lua_pushstring)
#define fl_api_lua_pushvalue FL_UNIQUE(fl_api_lua_pushvalue)
#define fl_api_lua_rawget FL_UNIQUE(fl_api_lua_rawget)
#define fl_api_lua_rawgeti FL_UNIQUE(fl_api_lua_rawgeti)
#define fl_api_lua_rawset FL_UNIQUE(fl_api_lua_rawset)
#define fl_api_lua_rawseti FL_UNIQUE(fl_api_lua_rawseti)
#define fl_api_lua_remove FL_UNIQUE(fl_api_lua_remove)
#define fl_api_lua_setfield FL_UNIQUE(fl_api_lua_setfield)
#define fl_api_lua_setfuncchunkname FL_UNIQUE(fl_api_lua_setfuncchunkname)
#define fl_api_lua_setmetatable FL_UNIQUE(fl_api_lua_setmetatable)
#define fl_api_lua_settop FL_UNIQUE(fl_api_lua_settop)
#define fl_api_lua_toboolean FL_UNIQUE(fl_api_lua_toboolean)
#define fl_api_lua_tocfunction FL_UNIQUE(fl_api_lua_tocfunction)
#define fl_api_lua_tolstring FL_UNIQUE(fl_api_lua_tolstring)
#define fl_api_lua_tonumber FL_UNIQUE(fl_api_lua_tonumber)
#define fl_api_lua_topointer FL_UNIQUE(fl_api_lua_topointer)
#define fl_api_lua_touserdata FL_UNIQUE(fl_api_lua_touserdata)
#define fl_api_lua_type FL_UNIQUE(fl_api_lua_type)
#define fl_arena_entry FL_UNIQUE(fl_arena_entry)
#define fl_candidates FL_UNIQUE(fl_candidates)
#define fl_cell_hit FL_UNIQUE(fl_cell_hit)
#define fl_cell_test FL_UNIQUE(fl_cell_test)
#define fl_choices FL_UNIQUE(fl_choices)
#define fl_create_mismatch FL_UNIQUE(fl_create_mismatch)
#define fl_created FL_UNIQUE(fl_created)
#define fl_dense_scan FL_UNIQUE(fl_dense_scan)
#define fl_direct_calls FL_UNIQUE(fl_direct_calls)
#define fl_direct_usage FL_UNIQUE(fl_direct_usage)
#define fl_empty_hit FL_UNIQUE(fl_empty_hit)
#define fl_empty_test FL_UNIQUE(fl_empty_test)
#define fl_filter_candidates FL_UNIQUE(fl_filter_candidates)
#define fl_filter_excluded FL_UNIQUE(fl_filter_excluded)
#define fl_find_calls FL_UNIQUE(fl_find_calls)
#define fl_group_uses FL_UNIQUE(fl_group_uses)
#define fl_groups_enabled FL_UNIQUE(fl_groups_enabled)
#define fl_intersections FL_UNIQUE(fl_intersections)
#define fl_luna_calls FL_UNIQUE(fl_luna_calls)
#define fl_luna_hits FL_UNIQUE(fl_luna_hits)
#define fl_map FL_UNIQUE(fl_map)
#define fl_motion_joined FL_UNIQUE(fl_motion_joined)
#define fl_motion_reused FL_UNIQUE(fl_motion_reused)
#define fl_not_selected FL_UNIQUE(fl_not_selected)
#define fl_order_native FL_UNIQUE(fl_order_native)
#define fl_other_l FL_UNIQUE(fl_other_l)
#define fl_reg_end FL_UNIQUE(fl_reg_end)
#define fl_registered_fast FL_UNIQUE(fl_registered_fast)
#define fl_relocated_thread FL_UNIQUE(fl_relocated_thread)
#define fl_stock_array FL_UNIQUE(fl_stock_array)
#define fl_stock_find FL_UNIQUE(fl_stock_find)
#define fl_tag_index FL_UNIQUE(fl_tag_index)
#define fl_tree_calls FL_UNIQUE(fl_tree_calls)
#define fl_tree_hits FL_UNIQUE(fl_tree_hits)
#define fl_tree_nodes FL_UNIQUE(fl_tree_nodes)
#define fl_tree_writes FL_UNIQUE(fl_tree_writes)
#define fl_wake_builtins FL_UNIQUE(fl_wake_builtins)
#define fl_wake_names FL_UNIQUE(fl_wake_names)
#define fl_xyz_cells FL_UNIQUE(fl_xyz_cells)
#define fl_xyz_items FL_UNIQUE(fl_xyz_items)
#define fl_xyz_retagged FL_UNIQUE(fl_xyz_retagged)
#define fl_zip_hits FL_UNIQUE(fl_zip_hits)
#define g_orig_srv_phys_update_active FL_UNIQUE(g_orig_srv_phys_update_active)
#define g_srv_anim_col_verified FL_UNIQUE(g_srv_anim_col_verified)
#define g_srv_base FL_UNIQUE(g_srv_base)
#define g_srv_cell_circle_fn FL_UNIQUE(g_srv_cell_circle_fn)
#define g_srv_direct_verified FL_UNIQUE(g_srv_direct_verified)
#define g_srv_ent_mt_ref FL_UNIQUE(g_srv_ent_mt_ref)
#define g_srv_entity_hi_ref FL_UNIQUE(g_srv_entity_hi_ref)
#define g_srv_entity_lo_ref FL_UNIQUE(g_srv_entity_lo_ref)
#define g_srv_entmgr_find FL_UNIQUE(g_srv_entmgr_find)
#define g_srv_ents_key_ref FL_UNIQUE(g_srv_ents_key_ref)
#define g_srv_fe_inval_hooks_ok FL_UNIQUE(g_srv_fe_inval_hooks_ok)
#define g_srv_inflate_buf FL_UNIQUE(g_srv_inflate_buf)
#define g_srv_inflate_cap FL_UNIQUE(g_srv_inflate_cap)
#define g_srv_klei_free FL_UNIQUE(g_srv_klei_free)
#define g_srv_log FL_UNIQUE(g_srv_log)
#define g_srv_lua_cache_g FL_UNIQUE(g_srv_lua_cache_g)
#define g_srv_luna FL_UNIQUE(g_srv_luna)
#define g_srv_luna_fast FL_UNIQUE(g_srv_luna_fast)
#define g_srv_orig_find_ents_reg FL_UNIQUE(g_srv_orig_find_ents_reg)
#define g_srv_orig_has_all_tags FL_UNIQUE(g_srv_orig_has_all_tags)
#define g_srv_orig_has_any_tag FL_UNIQUE(g_srv_orig_has_any_tag)
#define g_srv_orig_kleiloadlua FL_UNIQUE(g_srv_orig_kleiloadlua)
#define g_srv_orig_map_tcoords FL_UNIQUE(g_srv_orig_map_tcoords)
#define g_srv_orig_map_txy FL_UNIQUE(g_srv_orig_map_txy)
#define g_srv_orig_pf_isclear FL_UNIQUE(g_srv_orig_pf_isclear)
#define g_srv_orig_set_cmask FL_UNIQUE(g_srv_orig_set_cmask)
#define g_srv_orig_set_parent FL_UNIQUE(g_srv_orig_set_parent)
#define g_srv_parse_tags FL_UNIQUE(g_srv_parse_tags)
#define g_srv_phys_in_direct_bridge FL_UNIQUE(g_srv_phys_in_direct_bridge)
#define g_srv_phys_suppress_wake_lua FL_UNIQUE(g_srv_phys_suppress_wake_lua)
#define g_srv_phys_update_active_hooked FL_UNIQUE(g_srv_phys_update_active_hooked)
#define g_srv_pw_ro_L FL_UNIQUE(g_srv_pw_ro_L)
#define g_srv_pw_ro_cidx_tries FL_UNIQUE(g_srv_pw_ro_cidx_tries)
#define g_srv_pw_ro_class_idx FL_UNIQUE(g_srv_pw_ro_class_idx)
#define g_srv_pw_ro_ents FL_UNIQUE(g_srv_pw_ro_ents)
#define g_srv_pw_ro_g FL_UNIQUE(g_srv_pw_ro_g)
#define g_srv_pw_ro_stock_bad FL_UNIQUE(g_srv_pw_ro_stock_bad)
#define g_srv_pw_ro_stock_fn FL_UNIQUE(g_srv_pw_ro_stock_fn)
#define g_srv_pw_ro_str_comps FL_UNIQUE(g_srv_pw_ro_str_comps)
#define g_srv_pw_ro_str_ents FL_UNIQUE(g_srv_pw_ro_str_ents)
#define g_srv_pw_ro_str_index FL_UNIQUE(g_srv_pw_ro_str_index)
#define g_srv_pw_ro_str_metatable FL_UNIQUE(g_srv_pw_ro_str_metatable)
#define g_srv_pw_ro_str_onpw FL_UNIQUE(g_srv_pw_ro_str_onpw)
#define g_srv_pw_ro_str_under FL_UNIQUE(g_srv_pw_ro_str_under)
#define g_srv_rvas FL_UNIQUE(g_srv_rvas)
#define g_srv_scripts_zip FL_UNIQUE(g_srv_scripts_zip)
#define g_srv_sh_cell_ht64 FL_UNIQUE(g_srv_sh_cell_ht64)
#define g_srv_spatial_vis_cached FL_UNIQUE(g_srv_spatial_vis_cached)
#define g_srv_spatial_vis_raw FL_UNIQUE(g_srv_spatial_vis_raw)
#define g_srv_spawn_prefab_ok FL_UNIQUE(g_srv_spawn_prefab_ok)
#define g_srv_tagset_add FL_UNIQUE(g_srv_tagset_add)
#define g_srv_tagset_ctor FL_UNIQUE(g_srv_tagset_ctor)
#define g_srv_tagset_dtor FL_UNIQUE(g_srv_tagset_dtor)
#define g_srv_tagset_has FL_UNIQUE(g_srv_tagset_has)
#define g_srv_vec_insert_n FL_UNIQUE(g_srv_vec_insert_n)
#define g_srv_vec_reserve FL_UNIQUE(g_srv_vec_reserve)
#define g_srv_z_end FL_UNIQUE(g_srv_z_end)
#define g_srv_z_inflate FL_UNIQUE(g_srv_z_inflate)
#define g_srv_z_init2 FL_UNIQUE(g_srv_z_init2)
#define g_srv_z_reset FL_UNIQUE(g_srv_z_reset)
#define g_srv_zip_hfile FL_UNIQUE(g_srv_zip_hfile)
#define g_srv_zip_hmap FL_UNIQUE(g_srv_zip_hmap)
#define g_srv_zip_init_done FL_UNIQUE(g_srv_zip_init_done)
#define g_srv_zip_lock FL_UNIQUE(g_srv_zip_lock)
#define g_srv_zip_view FL_UNIQUE(g_srv_zip_view)
#define g_srv_zlib_verified FL_UNIQUE(g_srv_zlib_verified)
#define g_srv_zstrm FL_UNIQUE(g_srv_zstrm)
#define g_srv_zstrm_ready FL_UNIQUE(g_srv_zstrm_ready)
#endif
