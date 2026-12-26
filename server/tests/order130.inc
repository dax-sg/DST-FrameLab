static void test_order130(void) {
    SjSrvFindEntItem seq[16];
    CHECK(!fl_needs_game_order(NULL,0),"empty no ranking");
    CHECK(!fl_needs_game_order(NULL,1),"singleton no ranking");
    for(int i=0;i<16;i++)seq[i]=(SjSrvFindEntItem){(float)i,(uint32_t)(100-i)};
    CHECK(!fl_needs_game_order(seq,16),"strictly separated distances");
    for(int pos=1;pos<16;pos++){
        float original=seq[pos].dist2;
        for(int j=0;j<=9;j++) {
            uint32_t bits;memcpy(&bits,&seq[pos-1].dist2,4);
            bits+=j;
            memcpy(&seq[pos].dist2,&bits,4);
            CHECK(fl_needs_game_order(seq,16)==(j<=8),"near ties go to the engine");
        }
        seq[pos].dist2=NAN;
        CHECK(fl_needs_game_order(seq,16),"invalid rank delegates");
        seq[pos].dist2=INFINITY;
        CHECK(fl_needs_game_order(seq,16),"infinite distance delegates");
        seq[pos].dist2=original;
    }
    /* Exhaust both live input sizes, all equality patterns, duplicates,
     * empty ranges, zero/high hashes and conflicts with the implicit tag. */
    {
        int prior=fl_tag_index;
        fl_tag_index=1;
        const uint32_t keys[]={0u,0x321a0c13u,0x80000000u,UINT32_MAX};
        for(unsigned k=0;k<1024;k++){
            const uint32_t e[]={keys[k&3],keys[(k>>2)&3]};
            const uint32_t need=keys[(k>>4)&3];
            const uint32_t banned[]={keys[(k>>6)&3],keys[(k>>8)&3]};
            for(unsigned n=0;n<=2;++n){
                int yes=0,deny=0;
                for(unsigned i=0;i<n;++i){
                    if(e[i]==need)yes=1;
                    if(e[i]==banned[0] || e[i]==banned[1])deny=1;
                }
                CHECK(fl_native_match_tags(n?e:NULL,n,&need,1,banned,2,NULL,0)==
                      (yes && !deny),"short native tag parity");
            }
        }
        fl_tag_index=prior;
    }
    const uint32_t tags[]={71,333};
    uint32_t k=fl_query_shape(1,2,3,4,tags,1,NULL,0,tags+1,1);
    size_t reserve=20;
    fl_forget_orders();
    CHECK(!fl_prefer_engine(k,&reserve),"no order history");
    CHECK(fl_query_shape(13,2,6,4,tags,1,NULL,0,tags+1,1)==k,"similar requests share choice");
    CHECK(fl_query_shape(-1,2,6,4,tags,1,NULL,0,tags+1,1)!=k,"cell boundary");
    CHECK(fl_query_shape(1,2,3,4,tags,1,NULL,0,tags,1)!=k,"tags are part of the choice");
    CHECK(fl_order_capacity(0)==20 && fl_order_capacity(19)==20 &&
          fl_order_capacity(112)==126 && fl_order_capacity(1820)==2047 &&
          fl_order_capacity(1821)==2048 && fl_order_capacity(SIZE_MAX)==2048,"reserve bounds");
    const unsigned hints[]={0,2,6,14,14};
    for(unsigned r=0;r<5;r++) {
        fl_note_ambiguity(k,112);
        CHECK(!fl_prefer_engine(k^1,&reserve),"different key");
        for(unsigned j=0;j<hints[r];j++) {
            reserve=20;
            CHECK(fl_prefer_engine(k,&reserve) && reserve==126,"bounded native search preference");
        }
        CHECK(!fl_prefer_engine(k,&reserve),"reassess search");
    }
    fl_note_clear_order(k);
    fl_note_ambiguity(k,32);
    CHECK(!fl_prefer_engine(k,&reserve),"separated results reset streak");
    fl_note_ambiguity(k,32);
    fl_note_ambiguity(k^1,2010);
    CHECK(!fl_prefer_engine(k,&reserve),"replaced shape");
    CHECK(!fl_prefer_engine(k^1,&reserve),"collision does not import streak");
    fl_note_ambiguity(k^1,2010);
    CHECK(fl_prefer_engine(k^1,&reserve) && reserve==2048,"latest shape");
    fl_forget_orders();
    CHECK(!fl_prefer_engine(k^1,&reserve),"world reset");
    const unsigned dense_hints[]={1,3,7,15,15};
    for(unsigned r=0;r<5;r++) {
        fl_note_ambiguity(k,576);
        for(unsigned j=0;j<dense_hints[r];j++)
            CHECK(fl_prefer_engine(k,&reserve) && reserve==648,"two live order observations");
        CHECK(!fl_prefer_engine(k,&reserve),"dense routing must expire");
    }
    fl_forget_orders();
    seq[0].dist2=-0.f;
    CHECK(fl_needs_game_order(seq,16),"noncanonical distance delegates");
}
