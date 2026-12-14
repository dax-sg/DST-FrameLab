/* Verify all lengths, shifted strings, LuaJIT hash collisions, GC-like
 * address reuse and embedded zero bytes inserted through unrelated paths. */
static void test_tag_string(void){
    uint32_t seed=0xd004ca32u,out;
    sj_srv_gcstr_hcache_reset();
    for(uint32_t n=0;n<=72;n++){
        char ar[112],br[112];
        char *a=ar+(n%16),*b=br+15-(n%16);
        for(unsigned i=0;i<n;i++)a[i]=(char)(1+xorshift32(&seed)%255);
        memcpy(b,a,n);
        uint32_t h=n%4u;
        CHECK(fl_equal_tag_text(a,b,n),"equal in different buffers");
        CHECK(fl_checked_tag_hash(h,a,n,&out)&&out==sj_srv_string_hash_len(a,n),"exact tag hash");
        CHECK(fl_checked_tag_hash(h,b,n,&out)&&out==sj_srv_string_hash_len(a,n),"same text same hash");
        for(uint32_t k=0;k<n;k++){
            b[k]=a[k]==1?2:1;
            CHECK(!fl_equal_tag_text(a,b,n),"reject different byte");
            CHECK(fl_checked_tag_hash(h,b,n,&out)&&out==sj_srv_string_hash_len(b,n),"equal Lua hash and length, different text");
            b[k]=0;
            CHECK(!fl_checked_tag_hash(h,b,n,&out),"reject embedded zero");
            (void)sj_srv_gcstr_klei_hash_raw(h,b,n,NULL);
            CHECK(!fl_checked_tag_hash(h,b,n,&out),"general overwrite clears prior proof");
            b[k]=a[k];
            CHECK(fl_checked_tag_hash(h+1024,b,n,&out)&&out==sj_srv_string_hash_len(a,n),"slot collision");
            CHECK(fl_checked_tag_hash(h,a,n,&out)&&out==sj_srv_string_hash_len(a,n),"restored text");
        }
    }
    sj_srv_gcstr_hcache_reset();
    CHECK(!g_srv_gcstr_hcache[0].plain,"reset tag proof");
}
