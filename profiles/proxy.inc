/* A stale generation is not a license to dereference an old pointer.
 * Let the original thunk validate/refresh its own cache, including rollover.
 * Never change a proxy or acknowledge a generation on a rejected fast path.
 * Ownerless native fixtures without a simulation have no generation. */
static inline uint8_t *sj_srv_ent_resolve(void *proxy)
{
    const uint8_t *p=(const uint8_t *)proxy;
    if (!p) return NULL;
    const uint8_t *sim=*(const uint8_t *const *)(p+8);
    if (sim && *(const uint32_t *)(sim+0x80)!=*(const uint32_t *)(p+0x14)) return NULL;
    uint8_t *ent=*(uint8_t *const *)p;
    if (ent && sim && (*(const uint32_t *)(p+0x10)==UINT32_MAX ||
        *(const uint32_t *)(ent+8)!=*(const uint32_t *)(p+0x10))) return NULL;
    return ent;
}
static inline uint8_t *sj_srv_comp_resolve(void *proxy)
{
    const uint8_t *p=(const uint8_t *)proxy;
    if (!p) return NULL;
    const uint8_t *sim=*(const uint8_t *const *)(p+0x10);
    if (sim && *(const uint32_t *)(sim+0x80)!=*(const uint32_t *)(p+0x1c)) return NULL;
    uint8_t *comp=*(uint8_t *const *)(p+8);
    if (comp && sim) {
        const uint8_t *owner=*(const uint8_t *const *)(comp+0x18);
        const uint32_t expected=*(const uint32_t *)(p+0x18);
        if (!owner || expected==UINT32_MAX || *(const uint32_t *)(owner+8)!=expected ||
            owner[0x20c]) return NULL;
    }
    return comp;
}
static inline int fl_shape_eligible(const uint8_t *comp,int32_t kind,double r,double h)
{
    if (!comp || !(r>0.0 && r<=FLT_MAX) || (float)r==0.0f) return 0;
    if (kind==2) {
        if (h!=0.0) return 0;
    } else if ((kind!=1 && kind!=3) || !(h>0.0 && h<=FLT_MAX) || (float)h==0.0f) return 0;
#if FL_GAME_BUILD != 765779
    /* The stock setter walks mRelatedComponents and can run callbacks. */
    if (*(const void *const *)(comp+FL_PH_RELATED_BEGIN)!=
        *(const void *const *)(comp+FL_PH_RELATED_END)) return 0;
#endif
    return 1;
}
