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
    seq[0].dist2=-0.f;
    CHECK(fl_needs_game_order(seq,16),"noncanonical distance delegates");
}
