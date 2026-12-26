/* All fields here belong to the existing EGL owner thread. Do not publish GL
 * names, or move a command to a new context. Only scalar counters cross to Lua. */
typedef struct {
    HWND window;
    void *candidate;
    uint64_t poll;
    unsigned stable,changes,good,epoch;
    int pending,iconic,resuming,foreign;
} R3Life;
static R3Life r3_life;
static int fl_wild_resident(void);
static BOOL CALLBACK r3_own_window(HWND w,LPARAM data){
    DWORD pid=0;
    GetWindowThreadProcessId(w,&pid);
    if(pid==GetCurrentProcessId()&&!GetWindow(w,GW_OWNER)&&
       (GetWindowLongPtrW(w,GWL_STYLE)&WS_CAPTION)==WS_CAPTION&&IsWindowVisible(w)){
        *(HWND *)data=w;
        return FALSE;
    }
    return TRUE;
}
static int r3_iconic(R3Life *s,uint64_t now){
    if(now>=s->poll){
        DWORD pid=0;
        if(s->window)GetWindowThreadProcessId(s->window,&pid);
        if(pid!=GetCurrentProcessId()||!IsWindowVisible(s->window)){
            s->window=NULL;
            EnumWindows(r3_own_window,(LPARAM)&s->window);
        }
        s->poll=now+(s->window?200:1500);
        if(!s->foreign)s->foreign=fl_wild_resident();
        return s->window&&IsIconic(s->window);
    }
    return s->iconic;
}
static void r3_disconnected(R3Renderer *r,int owns){
    R3Life *s=&r3_life;
    if(r->enabled&&!r->failed){
        s->pending=1;s->good=0;
        R3_SET(R3_WAIT,1);R3_INC(R3_CHANGED);
    }
    s->candidate=NULL;s->stable=0;
    if(r->context||r->capture_context)r3_cleanup(r,owns);
    r3_pending_error=0;
}
/* A context change is recoverable. Driver/shader/ABI failures remain sticky.
 * At most three reacquisitions per burst; the budget resets after 120
 * successful presents, or after leaving the old world. */
static int r3_stable_context(R3Life *s,R3Renderer *r,void *ctx){
    if(!s->pending&&!s->resuming)return 1;
    if(ctx!=s->candidate){
        if(s->pending&&++s->changes>3){
            R3_SET(R3_WAIT,0);r3_stop(r,-6);return 0;
        }
        s->candidate=ctx;s->stable=1;
        return 0;
    }
    if(s->stable<3)++s->stable;
    return s->stable==3;
}
static void r3_visibility(R3Life *s,R3Renderer *r,int iconic){
    if(iconic==s->iconic)return;
    s->iconic=iconic;R3_SET(R3_ICONIC,iconic);
    r3_forget_intervals(r);
    if(iconic){
        if(r->enabled){
            if(r->es2)r3_pause(r);else r3_cleanup(r,1);
        }
    }else{
        s->resuming=1;s->stable=0;s->candidate=NULL;
        R3_SET(R3_WAIT,1);
    }
}
static int r3_prepare(R3Renderer *r,void *ctx,uint64_t now,int reset,int wanted){
    R3Life *s=&r3_life;
    if(s->epoch!=(unsigned)reset){
        s->epoch=(unsigned)reset;s->pending=s->resuming=0;s->candidate=NULL;
        s->stable=s->changes=s->good=0;R3_SET(R3_WAIT,0);
    }
    int iconic=r3_iconic(s,now);
    if(s->foreign){
        if(r->context||r->capture_context)r3_cleanup(r,r->context==ctx);
        R3_SET(R3_WAIT,0);r3_stop(r,-10);return 0;
    }
    r3_visibility(s,r,iconic);
    if(iconic)return 0;
    if(!wanted)return 1;
    if(!r->enabled&&fl_wild_resident()){
        s->foreign=1;R3_SET(R3_WAIT,0);r3_stop(r,-10);return 0;
    }
    if(!r3_stable_context(s,r,ctx)){
        // Reacquire immutable ES2 uploads made during the two observation
        // frames. No buffer from the prior context is ever re-used.
        if(!r->failed&&!r->capture_context){
            const char *v=r3g.GetString(0x1f02);
            r->capture_context=ctx;r->epoch=(unsigned)reset;
            r->es2=v&&strstr(v,"OpenGL ES 2.")&&strstr(v,"ANGLE");
        }
        return 0;
    }
    return 1;
}
static void r3_confirm_present(void){
    R3Life *s=&r3_life;
    if(s->pending){s->pending=0;R3_INC(R3_RECOVERED);}
    if(s->resuming){s->resuming=0;R3_INC(R3_RESUMED);}
    if(s->stable){s->stable=0;s->candidate=NULL;R3_SET(R3_WAIT,0);}
    if(s->changes&&++s->good>=120)s->good=s->changes=0;
}
