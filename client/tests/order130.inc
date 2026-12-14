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
    CHECK(!fl_prefer_engine(k),"no order history");
    fl_note_ambiguity(k);
    CHECK(!fl_prefer_engine(k^1),"different key");
    for(int j=0;j<15;j++)CHECK(fl_prefer_engine(k),"native replay without a second scan");
    CHECK(!fl_prefer_engine(k),"reassess search");
    fl_note_ambiguity(k);
    fl_note_ambiguity(k^1);
    CHECK(!fl_prefer_engine(k),"replaced shape");
    CHECK(fl_prefer_engine(k^1),"latest shape");
    memset(fl_order_choices,0,sizeof(fl_order_choices));
    seq[0].dist2=-0.f;
    CHECK(fl_needs_game_order(seq,16),"noncanonical distance delegates");
}
