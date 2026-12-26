/* Test-only receipt from a plan staged against a private, inert PE image.
 * No process inspection and no patch commit. Preserve the logical span
 * even if fl_stage split it into two pages. */
static int fl_audit_requested,fl_audit_active;
static size_t fl_audit_off,fl_audit_span;
static void fl_audit_begin(int client) {
    if (!fl_audit_requested) return;
    fl_audit_off=fl_audit_span=0;
    fl_audit_active=1;
    printf("PLAN17 begin %s %s\n",FL_BUILD_TEXT,client?"client":"server");
}
static int fl_audit_stage(void *at,const void *to,size_t n,const char *source) {
    const int first=fl_count;
    if(!fl_stage(at,to,n)) return 0;
    if(fl_audit_active) {
        printf("PLAN17 item %s %llu %u %u %u %u\n",source,
               (unsigned long long)((uintptr_t)at-g_srv_base),(unsigned)n,
               (unsigned)fl_audit_off,(unsigned)(fl_audit_span?fl_audit_span:n),
               (unsigned)(fl_count-first));
        fl_audit_off=fl_audit_span=0;
    }
    return 1;
}
static void fl_audit_end(int state) {
    if(fl_audit_active)printf("PLAN17 end %d %d\n",state,fl_count);
    fl_audit_active=0;
}
#define fl_stage(at,to,n) fl_audit_stage((at),(to),(n),__func__)
