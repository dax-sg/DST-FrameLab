/* The game stores six packed components in an animation element. Using
   integers preserves both zero signs and the engine's exponent handling. */
typedef void (*FlPoseOriginal)(float *,const uint8_t *,const float *,const float *,const float *);
static FlPoseOriginal fl_pose_original;
static int fl_scene_pose;
static inline __m128i fl_unpack4(__m128i v) {
    const __m128i sign=_mm_slli_epi32(_mm_and_si128(v,_mm_set1_epi32(0x8000)),16);
    const __m128i pos=_mm_and_si128(v,_mm_set1_epi32(0x7fff));
    const __m128i zero=_mm_cmpgt_epi32(pos,_mm_set1_epi32(0x3ff));
    const __m128i mag=_mm_slli_epi32(_mm_add_epi32(pos,_mm_set1_epi32(0x1c000)),13);
    return _mm_or_si128(sign,_mm_and_si128(mag,zero));
}
static inline void fl_unpack_pose(float *out,const uint8_t *el) {
    __m128i in=_mm_loadu_si128((const __m128i *)(el+32));
    __m128i z=_mm_setzero_si128();
    __m128i parity=fl_unpack4(_mm_unpackhi_epi16(in,z)); /* c d tx ty */
    __m128i first=fl_unpack4(_mm_unpacklo_epi16(_mm_srli_si128(in,4),z)); /* a b c d */
    __m128i lo=_mm_unpacklo_epi32(first,parity); /* a c b d */
    __m128i last=_mm_unpackhi_epi32(z,parity); /* 0 tx 0 ty */
    _mm_storeu_si128((__m128i*)out,_mm_unpacklo_epi64(lo,last));
    _mm_storeu_si128((__m128i*)(out+4),_mm_unpackhi_epi64(lo,last));
    _mm_storeu_ps(out+8,_mm_set_ps(0,1,0,0));
    _mm_storeu_ps(out+12,_mm_set_ps(1,0,0,0));
}
static inline void fl_pose_calculate(float *out,const uint8_t *element,const float *parent,const float *delta) {
    fl_unpack_pose(out,element);
    if(delta){
        out[3]=out[3]+delta[0];
        out[7]=delta[1]+out[7];
        out[11]=delta[2]+out[11];
    }
    if(parent)sj_srv_mat4_mul(out,parent,out);
}
static void fl_pose(float *out,const uint8_t *element,const float *parent,const float *delta,const float *extra) {
    /* Preserve the engine's extra offsets for this attachment. */
    if(*(const uint32_t *)(element+16)==0x64c0fbafu){
        fl_pose_original(out,element,parent,delta,extra);
        return;
    }
    fl_pose_calculate(out,element,parent,delta);
}

/* The following two calls are exclusive to DrawAnimFrame. If either the
   ABI signatures or planning a call fail, keep the existing drawing path. */
static uint8_t *fl_draw_entry(uintptr_t address){
    uint8_t *entry=sj_srv_alloc_island_bytes(16);
    if (!entry) return 0;
    static const uint8_t redirect[6]={0xff,0x25,0,0,0,0};
    uintptr_t fn=address;
    memcpy(entry,redirect,sizeof(redirect));
    memcpy(entry+6,&fn,sizeof(fn));
    return entry;
}
static int fl_prepare_scenery(void){
    if(!g_srv_rvas->is_client)return 0;
#if FL_GAME_BUILD == 765779
#include "../../profiles/765779/scenery_1.inc"
#elif FL_GAME_BUILD == 768513
#include "../../profiles/768513/scenery_1.inc"
#else
#include "../../profiles/768736/scenery_1.inc"
#endif
    int start=fl_count;
    size_t prior_used=g_srv_island_used;
#if FL_GAME_BUILD == 765779
    fl_pose_original=(FlPoseOriginal)(g_srv_base+0xf2be0u);
#elif FL_GAME_BUILD == 768513
    fl_pose_original=(FlPoseOriginal)(g_srv_base+0xdc570u);
#else
    fl_pose_original=(FlPoseOriginal)(g_srv_base+0xdc580u);
#endif
    uint8_t *pose_entry=fl_draw_entry((uintptr_t)fl_pose);
    if(!pose_entry)goto omit;
#if FL_GAME_BUILD == 765779
    if(!sj_srv_patch_call_rel32_to_stub(0xf38f9u,expected_f38f1+8,pose_entry,"DrawAnimFrame::pose"))goto omit;
    if(!sj_srv_patch_call_rel32_to_stub(0xf3b37u,expected_f3b2f+8,pose_entry,"DrawAnimFrame::pose"))goto omit;
#elif FL_GAME_BUILD == 768513
    if(!sj_srv_patch_call_rel32_to_stub(0xdd409u,expected_dd401+8,pose_entry,"DrawAnimFrame::pose"))goto omit;
    if(!sj_srv_patch_call_rel32_to_stub(0xdd647u,expected_dd63f+8,pose_entry,"DrawAnimFrame::pose"))goto omit;
#else
    if(!sj_srv_patch_call_rel32_to_stub(0xdd419u,expected_dd411+8,pose_entry,"DrawAnimFrame::pose"))goto omit;
    if(!sj_srv_patch_call_rel32_to_stub(0xdd657u,expected_dd64f+8,pose_entry,"DrawAnimFrame::pose"))goto omit;
#endif
    return 1;
omit:
    fl_count=start;
    g_srv_island_used=prior_used;
    fl_pose_original=NULL;
    return 0;
}
