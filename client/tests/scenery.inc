static uint32_t fl_test_packed(uint16_t bits) {
    uint32_t mantissa=bits&0x03ffu,exponent=(bits>>10)&31u;
    uint32_t sign=bits&0x8000u?0x80000000u:0;
    if(!exponent)return sign;
    return sign|((112u+exponent)<<23)|(mantissa<<13);
}
static void fl_test_pose(void) {
    _Alignas(16) uint8_t element[48]={0};
    uint32_t rng=0x25789fcaU;
    static const unsigned lane[]={0,4,1,5,3,7};
    for(unsigned i=0;i<65536;i++) {
        float a[16],b[16]={0},parent[16],delta[3];
        b[10]=b[15]=1;
        for(unsigned k=0;k<6;k++){
            uint16_t bits=(uint16_t)(i+(k*6997u));
            uint32_t v=fl_test_packed(bits);
            memcpy(element+36+2*k,&bits,2);
            memcpy(b+lane[k],&v,4);
        }
        fl_unpack_pose(a,element);
        CHECK(!memcmp(a,b,64),"packed pose exact, including zero signs");
        for(unsigned k=0;k<16;k++)parent[k]=(int32_t)xorshift32(&rng)*0x1p-24f;
        for(unsigned k=0;k<3;k++)delta[k]=(int32_t)xorshift32(&rng)*0x1p-24f;
        const float *mat=(i&1u)?parent:NULL,*d=(i&2u)?delta:NULL;
        if(d){b[3]=b[3]+d[0];b[7]=d[1]+b[7];b[11]=d[2]+b[11];}
        if(mat)sj_srv_mat4_mul(b,mat,b);
        {
            fl_pose_calculate(a,element,mat,d);
            CHECK(!memcmp(a,b,64),"pose changed with optional parent or offset");
        }
    }
}
