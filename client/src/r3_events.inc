/* Only the final premultiplied-colour path has the identity property.
 * Earlier stencil writes, alpha-cutout, bloom and depth passes stay intact. */
static int r3_zero_colour(const R3Program *s){
    if(s->bloom||!(s->value[R3_PARAMS][0]<=0.f)||s->value[R3_PARAMS][2]==1.f)return 0;
    for(int j=0;j<16;j++)if(s->value[R3_COLOUR][j]!=0.f)return 0;
    return 1;
}
static int r3_int(unsigned k){int n=0;r3g.GetIntegerv(k,&n);return n;}
static int r3_no_writes(void){
    if(!r3g.IsEnabled(0x0be2)||r3g.IsEnabled(0x809e))return 0;
    if(r3g.IsEnabled(0x0b71)&&r3_int(0x0b72))return 0;
    if(r3g.IsEnabled(0x0b90)&&(r3_int(0x0b98)||r3_int(0x8ca5))){
        static const unsigned operations[]={0x0b94,0x0b95,0x0b96,0x8801,0x8802,0x8803};
        for(int i=0;i<6;i++)if(r3_int(operations[i])!=0x1e00)return 0;
    }
    return r3_int(0x8009)==0x8006&&r3_int(0x883d)==0x8006&&
           r3_int(0x80c8)==0x0303&&r3_int(0x80ca)==0x0303;
}
/* Only allow passes with no possible framebuffer writes. Never use an
 * alpha threshold. A zero colour mask alone is insufficient for stencil. */
static int r3_masked_pass(void){
    if(r3g.IsEnabled(0x0b90) && r3_int(0x0d57)>0 &&
       r3_int(0x0b92)==0x0200 && r3_int(0x8800)==0x0200 &&
       (r3_int(0x0b94)==0x1e00||!r3_int(0x0b98)) &&
       (r3_int(0x8801)==0x1e00||!r3_int(0x8ca5))) return 1;
    int colour[4]={1,1,1,1};
    r3g.GetIntegerv(0x0c23,colour);
    if(colour[0]||colour[1]||colour[2]||colour[3])return 0;
    if(r3g.IsEnabled(0x0b71)&&r3_int(0x0b72))return 0;
    return !r3g.IsEnabled(0x0b90)||(!r3_int(0x0b98)&&!r3_int(0x8ca5));
}
static int r3_take(R3Renderer *r,unsigned mode,int first,int count,unsigned type,const void *indices){
    R3Program *s=r3_program(r);
    if(!s){R3_INC(R3_UNSUPPORTED);return 0;}
    R3_INC(R3_IN);
    if(s->skin)R3_INC(R3_SKIN_IN);
    if(s->bloom)R3_INC(R3_BLOOM_IN);
    if(!r->attrib_valid||!r->attrib_enabled||!r->vertex||(type&&!r->element)||
       count<3||first<0||(mode!=4&&mode!=5)){
        R3_INC(R3_FORMAT);return 0;
    }
    if(r3_mask_opt){
        if(!r->guard_valid){
            r->masked=r3_masked_pass();
            r->transparent_ok=r3_no_writes();
            r->guard_valid=1;
        }
        if(r->masked){R3_INC(R3_MASKED);return 1;}
    }
    if(r3_zero_colour(s)){
        R3_INC(R3_ALPHACHECK);
        if(!r->guard_valid){r->transparent_ok=r3_no_writes();r->guard_valid=1;}
        if(r->transparent_ok){R3_INC(R3_TRANSPARENT);return 1;}
    }
    R3Original src={.source=r->vertex,.indices=type?(unsigned)r->element:0,.mode=mode,
       .type=type,.vertex_offset=r->offset,.index_offset=(uintptr_t)indices,.first=first,.count=count};
    return r3_queue(r,src);
}
static void r3_barrier(void){
    R3Renderer *r=r3_active();
    if(r){r3_flush(r,R3_BARRIERS);r->guard_valid=0;}
}
static void r3_forget_intervals(R3Renderer *r){
    r->last_present=r->interval_sum=r->sample_count=r->sample_at=0;
    R3_SET(R3_P50,0);R3_SET(R3_P95,0);R3_SET(R3_P99,0);
    R3_SET(R3_WORST,0);R3_SET(R3_SAMPLES,0);R3_SET(R3_PRESENT_MHZ,0);
}
static void r3_clear_state(R3Renderer *r,int owns,int preserve_sources){
    if(!r)return;
    if(owns){
        r3_flush(r,R3_STATE);
        for(int i=0;i<R3_PROGS;i++)r3_forget(r->known+i);
        if(r->vao)r3g.DeleteVertexArrays(1,&r->vao);
        if(r->vbo)r3g.DeleteBuffers(1,&r->vbo);
    }
    __atomic_store_n(&r3_api_level,0,__ATOMIC_RELEASE);
    r3_forget_intervals(r);
    int failure=r->failed;
    if(!preserve_sources)r3_release_sources(r);
    memset(r,0,preserve_sources?offsetof(R3Renderer,sources):sizeof(*r));
    r->failed=failure;
    if(!failure)r3_status(1);
}
static void r3_cleanup(R3Renderer *r,int owns){
    r3_clear_state(r,owns,0);
}
static void r3_snapshot_attribute(R3Renderer *r){
    int n=0,stride=0,type=0,d=0,vb=0;
    void *off=NULL;
    r3g.GetVertexAttribiv(0,0x8622,&r->attrib_enabled);
    r3g.GetVertexAttribiv(0,0x8623,&n);
    r3g.GetVertexAttribiv(0,0x8624,&stride);
    r3g.GetVertexAttribiv(0,0x8625,&type);
    r3g.GetVertexAttribiv(0,0x889f,&vb);
    if(r->has_divisor)r3g.GetVertexAttribiv(0,0x88fe,&d);
    r3g.GetVertexAttribPointerv(0,0x8645,&off);
    r->vertex=(unsigned)vb;r->offset=(uintptr_t)off;
    r->attrib_valid=n==4&&(stride==16||!stride)&&type==0x1406&&!d&&!(r->offset&3);
}
static int r3_begin(R3Renderer *r,void *ctx,int epoch){
    const char *v=r3g.GetString(0x1f02),*renderer=r3g.GetString(0x1f01);
    if(!ctx||!v||!renderer||!strstr(renderer,"ANGLE"))return 0;
    r->es2=strstr(v,"OpenGL ES 2.")!=NULL;
    const int stock=r->es2 && strstr(v,"ANGLE 1.0.0.2249")!=NULL;
    if(!stock && !strstr(renderer,"Vulkan") && !strstr(renderer,"Direct3D11") &&
       !strstr(renderer,"D3D11"))return 0;
    if(!r->es2 && (!strstr(v,"OpenGL ES 3.") || !r3g.MapBufferRange || !r3g.UnmapBuffer ||
        !r3g.GenVertexArrays || !r3g.BindVertexArray || !r3g.DeleteVertexArrays))return 0;
    const char *extensions=r->es2?r3g.GetString(0x1f03):NULL;
    r->has_divisor=!r->es2||(extensions&&strstr(extensions,"GL_ANGLE_instanced_arrays"));
    unsigned prior=r3g.GetError();if(prior){if(!r3_pending_error)r3_pending_error=prior;return 0;}
    r->context=ctx;r->epoch=(unsigned)epoch;
    r->max_units=r3_int(0x8872);
    if(r->max_units>R3_UNITS)r->max_units=R3_UNITS;
    if(r->max_units<8||r3_int(0x8dfd)<(r->es2?24:64)||r3_int(0x8dfb)<(r->es2?128:256))return 0;
    /* Only temporarily borrow high units, never the five stock samplers. */
    r->slots=r->max_units-5;
    if(r->slots>R3_PAGES)r->slots=R3_PAGES;
    if(r->es2&&r->slots>5)r->slots=5;
    for(int i=0;i<r->slots;i++)r->units[i]=5+i;
    R3_SET(R3_MAXSLOTS,r->slots);
    r->cur=r3_int(0x84e0)-R3_UNIT;
    if(r->cur<0||r->cur>=R3_UNITS)return 0;
    r->program=r3_int(0x8b8d);r->element=r3_int(0x8895);
    for(int i=0;i<r->max_units;i++){
        r3g.ActiveTexture(R3_UNIT+(unsigned)i);r->texture[i]=r3_int(0x8069);
    }
    r3g.ActiveTexture(R3_UNIT+(unsigned)r->cur);
    r3_snapshot_attribute(r);
    r3g.GenBuffers(1,&r->vbo);
    if(!r->vbo)return 0;
    if(!r->es2){
        int vao=r3_int(0x85b5);
        r3g.GenVertexArrays(1,&r->vao);
        if(!r->vao)return 0;
        r3g.BindVertexArray(r->vao);
        r3g.EnableVertexAttribArray(0);r3g.EnableVertexAttribArray(1);
        r3g.BindVertexArray((unsigned)vao);
    }
    LARGE_INTEGER f;
    if(r3g.GetError()||!QueryPerformanceFrequency(&f)||f.QuadPart<=0)return 0;
    r3_forget_intervals(r);
    r->frequency=(uint64_t)f.QuadPart;
    __atomic_store_n(&r3_api_level,r->es2?2:3,__ATOMIC_RELEASE);
    r->enabled=1;r3_status(2);
    fl_log("R3 ready slots=%d tween=%d backend=%s ES=%d mask=%d",r->slots,!!(fl_context.process.compat&FL_COMPAT_TWEEN),
        stock?"DST-ANGLE":strstr(renderer,"Vulkan")?"Vulkan":"D3D11",r->es2?2:3,r3_mask_opt);
    return 1;
}
/* Ring and sorted array contain the same multiset. Keep the original
 * eight-frame publication cadence and exact percentile definitions. */
static unsigned r3_lower(const unsigned *v,unsigned n,unsigned x){
    unsigned i=0;
    while(i<n){
        unsigned mid=i+(n-i)/2;
        if(v[mid]<x)i=mid+1;else n=mid;
    }
    return i;
}
static void r3_push_interval(R3Renderer *r,unsigned us){
    const unsigned slot=r->sample_at%R3_FRAMES;
    if(++r->sample_at==R3_FRAMES*2)r->sample_at=R3_FRAMES;
    if(!r->sample_count)r->interval_sum=0;
    r->interval_sum+=us;
    if(us>=50000)R3_INC(R3_HITCHES);
    unsigned *ordered=r->ordered_samples,n=r->sample_count;
    // A stable high-refresh cadence often replaces a sample with itself.
    if(n==R3_FRAMES&&r->frame_samples[slot]==us){
        r->interval_sum-=us;
        if(r->sample_at%8)return;
        goto publish;
    }
    unsigned at=r3_lower(ordered,n,us);
    if(n==R3_FRAMES){
        const unsigned old=r->frame_samples[slot];
        r->interval_sum-=old;
        const unsigned pos=r3_lower(ordered,n,old);
        if(at>pos){
            --at;
            memmove(ordered+pos,ordered+pos+1,(at-pos)*sizeof(unsigned));
        }else if(at<pos){
            memmove(ordered+at+1,ordered+at,(pos-at)*sizeof(unsigned));
        }
    }else{
        memmove(ordered+at+1,ordered+at,(n-at)*sizeof(unsigned));
        r->sample_count=++n;
    }
    ordered[at]=r->frame_samples[slot]=us;
publish:
    if(!(r->sample_at%8)){
        R3_SET(R3_P50,ordered[(n-1)/2]);
        R3_SET(R3_P95,ordered[(95*n+99)/100-1]);
        R3_SET(R3_P99,ordered[(99*n+99)/100-1]);
        R3_SET(R3_WORST,ordered[n-1]);R3_SET(R3_SAMPLES,n);
        R3_SET(R3_PRESENT_MHZ,r->interval_sum?(1000000000ull*n+r->interval_sum/2)/r->interval_sum:0);
    }
}
static void r3_measure(R3Renderer *r){
    LARGE_INTEGER now;
    if(!QueryPerformanceCounter(&now)||now.QuadPart<=0||!r->frequency){r3_forget_intervals(r);return;}
    uint64_t end=(uint64_t)now.QuadPart;
    if(r->last_present){
        uint64_t dt=end-r->last_present;
        /* Disjoint samples (e.g. suspended desktop) are reported separately. */
        if(end<r->last_present || dt>=r->frequency*2){
            R3_INC(R3_GAPS);r3_forget_intervals(r);
        }else if(dt){
            uint64_t us=(dt*1000000+r->frequency/2)/r->frequency;
            if(us)r3_push_interval(r,(unsigned)us);
        }
    }
    r->last_present=end;R3_INC(R3_FRAMENO);
}
/* Once a swap establishes the owner, observe static uploads during loading.
 * ES2 has no readable buffer map. Never read a pointer after BufferData.
 * A manual pause may keep copies, but an epoch or context change discards them. */
static R3Renderer *r3_buffer_owner(void){
    R3Renderer *r=r3_owner();
    if(!r||r->failed)return NULL;
    if(r->enabled)return r->context==r3_current()?r:NULL;
    return r->es2 && r->capture_context && r3_current()==r->capture_context &&
        r->epoch==(unsigned)__atomic_load_n(&r3_reset,__ATOMIC_ACQUIRE)?r:NULL;
}
static void r3_pause(R3Renderer *r){
    unsigned used=r->used,epoch=r->epoch;
    uint64_t access=r->access;
    void *ctx=r->context;
    r3_clear_state(r,1,1);
    r->capture_context=ctx;r->epoch=epoch;r->es2=1;
    r->used=used;r->access=access;R3_SET(R3_MEM,used);
}
#include "r3_lifecycle.inc"
static void r3_present(void){
    if(!r3_installed){mx_on_present();return;}
    void *ctx=r3_current();
    if(!ctx){
        R3Renderer *lost=r3_owner();
        if(lost)r3_disconnected(lost,0);
        return;
    }
    int wanted=__atomic_load_n(&r3_wanted,__ATOMIC_ACQUIRE);
    int reset=__atomic_load_n(&r3_reset,__ATOMIC_ACQUIRE);
    if(!__atomic_load_n(&r3_thread,__ATOMIC_ACQUIRE)){
        DWORD empty=0;
        if(__atomic_compare_exchange_n(&r3_thread,&empty,GetCurrentThreadId(),0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE)){
            r3_render=(R3Renderer*)calloc(1,sizeof(R3Renderer));
            if(!r3_render){r3_status(-4);return;}
        }
    }
    R3Renderer *r=r3_owner();
    if(!r)return;
    if((r->context&&ctx!=r->context)||(r->capture_context&&ctx!=r->capture_context))
        r3_disconnected(r,0);
    if(r->enabled)r3_flush(r,R3_BARRIERS);
    if((r->context||r->capture_context)&&(r->failed||r->epoch!=(unsigned)reset))
        r3_cleanup(r,r->context==ctx);
    if(r->failed)return;
    uint64_t clock_ms=GetTickCount64();
    if(!r3_prepare(r,ctx,clock_ms,reset,wanted))return;
    if(!wanted && r->context){
        if(r->es2)r3_pause(r);else r3_cleanup(r,1);
    }
    if(!r->capture_context){
        const char *v=r3g.GetString(0x1f02);
        r->capture_context=ctx;r->epoch=(unsigned)reset;
        r->es2=v&&strstr(v,"OpenGL ES 2.")&&strstr(v,"ANGLE");
    }
    r->clock_ms=clock_ms;r3_reap(r);
    if(!wanted){
        if(__atomic_load_n(&r3_sampling,__ATOMIC_ACQUIRE)){
            if(!r->frequency){
                LARGE_INTEGER f;
                if(!QueryPerformanceFrequency(&f)||f.QuadPart<=0)return;
                r->frequency=(uint64_t)f.QuadPart;
            }
            r3_measure(r);
        }else if(r->last_present)r3_forget_intervals(r);
        return;
    }
    if(!r->enabled&&!r3_begin(r,ctx,reset)){
        r3_stop(r,-5);r3_cleanup(r,1);return;
    }
    r3_confirm_present();
    r3_measure(r);
}
