/* Independent 768513 byte positions. Keep the old offsets populated with
 * contradictory values so an accidental rollback cannot pass this fixture. */
static unsigned layout_build_calls, layout_anim_calls;
static uint8_t layout_build_flag, layout_anim_flag;
static int32_t layout_face;
static void *layout_build_miss(void *mgr, const SjMsvcHashedString *name, uint8_t flag) {
    layout_build_calls++;
    layout_build_flag = flag;
    return name->hash == 19 ? mgr : NULL;
}
static void *layout_anim_miss(void *mgr, const SjMsvcHashedString *bank,
                              const SjMsvcHashedString *name, int32_t face, uint8_t flag) {
    layout_anim_calls++;
    layout_anim_flag = flag;
    layout_face = face;
    return bank->hash == 3 && name->hash == 19 ? mgr : NULL;
}
static void test_layout768513(void) {
    _Alignas(16) uint8_t phys[0x120] = {0}, ent[0x220] = {0}, body[0x100] = {0};
    _Alignas(16) uint8_t old_body[0x100] = {0}, wake[0x60] = {0}, mgr[0x120] = {0};
    SjMsvcHashedString bank = {0}, anim = {0};
    SjMsvcBuildEntry row = {0};
    srv_find_build_fn old_build = g_srv_orig_find_build;
    srv_find_anim_fn old_anim = g_srv_orig_find_anim;
    *(void **)(phys + 0x18) = ent;
    phys[0xa4] = 1;
    CHECK(!sj_srv_phys_should_be_active(phys), "ignore old active flag");
    phys[0xa4] = 0;
    phys[0xe4] = 1;
    CHECK(sj_srv_phys_should_be_active(phys), "new active flag");
    ent[0x1c4] = 1;
    phys[0xa5] = phys[0xa6] = 1;
    CHECK(!sj_srv_phys_should_be_active(phys), "sleep, ignore old wake count");
    phys[0xe5] = 1;
    CHECK(sj_srv_phys_should_be_active(phys), "keep on sleep");
    phys[0xe5] = 0;
    *(uint16_t *)(phys + 0xe6) = 256;
    CHECK(sj_srv_phys_should_be_active(phys), "16 bit wake count");
    *(void **)(ent + 0xa0) = body;
    CHECK(!sj_srv_phys_should_be_active(phys), "parent still suppresses physics");
    *(void **)(phys + 0x78) = old_body;
    *(void **)(old_body + 0xc8) = ent;
    *(void **)(phys + 0xb8) = body;
    CHECK(!sj_srv_phys_is_in_world_now(phys), "ignore old body");
    *(void **)(body + 0xc8) = ent;
    CHECK(sj_srv_phys_is_in_world_now(phys), "new body in broadphase");
    *(void **)(phys + 0x20) = wake;
    wake[0x50] = 1;
    CHECK(sj_srv_phys_vel_safe(phys), "ignore old waker");
    *(void **)(phys + 0x60) = wake;
    CHECK(!sj_srv_phys_vel_safe(phys), "waker requires original velocity path");
    bank.hash = 3;
    anim.hash = 19;
    sj_srv_anim_cache_reset();
    layout_build_calls = layout_anim_calls = 0;
    g_srv_orig_find_build = layout_build_miss;
    g_srv_orig_find_anim = layout_anim_miss;
    for (int i = 1; i >= 0; --i) {
        CHECK(sj_srv_find_build_fast(mgr, &anim, (uint8_t)i) == mgr &&
              layout_build_flag == i, "FindBuild forwards missing flag");
        CHECK(sj_srv_find_anim_fast(mgr, &bank, &anim, 7-i, (uint8_t)i) == mgr &&
              layout_face == 7-i && layout_anim_flag == i, "FindAnim forwards facing and missing flag");
    }
    row.hash = anim.hash;
    row.build_ptr = body;
    *(SjMsvcBuildEntry **)(mgr + 0xe0) = &row;
    *(SjMsvcBuildEntry **)(mgr + 0xe8) = &row + 1;
    CHECK(sj_srv_find_build_fast(mgr, &anim, 1) == body, "verified build lookup");
    row.build_ptr = old_body;
    CHECK(sj_srv_find_build_fast(mgr, &anim, 0) == old_body, "build cache re-reads pointer");
    CHECK(layout_build_calls == 2 && layout_anim_calls == 2, "only misses reach engine");
    g_srv_orig_find_build = old_build;
    g_srv_orig_find_anim = old_anim;
    sj_srv_anim_cache_reset();
}
