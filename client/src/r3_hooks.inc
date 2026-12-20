/* Entry points already used by the selected renderer. Touch only the game
 * module's verified calls. Never replace a DLL, a driver export or the
 * animation/bone entry. All private commands use the saved GLES interface.
 */
static unsigned (*r3_swap)(void*,void*);
static unsigned (*r3_current_call)(void*,void*,void*,void*);
static unsigned r3_swap_event(void *display,void *surface){
    r3_present();return r3_swap(display,surface);
}
static unsigned r3_context_event(void *d,void *draw,void *read,void *ctx){
    R3Renderer *r=r3_owner();
    if(r&&r->context){
        if(ctx!=r->context)r3_cleanup(r,r3_current()==r->context);
        else r3_flush(r,R3_BARRIERS);
    }
    if(r&&!r->context&&r->capture_context&&ctx!=r->capture_context)r3_cleanup(r,0);
    return r3_current_call(d,draw,read,ctx);
}
static void r3_on_BufferData(unsigned t,intptr_t n,const void *p,unsigned usage){
    R3Renderer *r=r3_buffer_owner();
    if(r&&r->enabled)r3_flush(r,R3_BARRIERS);
    unsigned id=0;
    if((t==R3_ARRAY||t==R3_INDEX)&&(r||(!r3_installed&&t==R3_ARRAY))){
        id=(unsigned)r3_int(t==R3_ARRAY?0x8894:0x8895);
        if(r)r3_invalidate(r,id);
        if(t==R3_ARRAY)mx_uploaded(id);
    }
    r3g.BufferData(t,n,p,usage);
    if(r&&r->es2&&id&&p&&usage==0x88e4){
        unsigned err=r3g.GetError();
        if(err){if(!r3_pending_error)r3_pending_error=err;}
        else if(t==R3_INDEX||r3_xyuv_candidate(n,p))r3_es2_capture(r,id,n,p,usage);
    }
}
static void r3_on_DeleteBuffers(int n,const unsigned *ids){
    R3Renderer *r=r3_buffer_owner();
    if(r&&r->enabled)r3_flush(r,R3_BARRIERS);
    if(ids)for(int i=0;i<n;i++)if(ids[i]){
        unsigned id=ids[i];mx_uploaded(id);
        if(r){
            r3_invalidate(r,id);
            if(id==r->vertex){r->vertex=0;r->attrib_valid=0;}
            if(id==(unsigned)r->element)r->element=0;
        }
    }
    r3g.DeleteBuffers(n,ids);
}
static void r3_relink(unsigned id){
    if(id&&id==__atomic_load_n(&mx_active_program,__ATOMIC_ACQUIRE))
        __atomic_add_fetch(&mx_epoch,1,__ATOMIC_RELEASE);
    R3Renderer *r=r3_active();
    if(!r||!id)return;
    r3_flush(r,R3_BARRIERS);
    R3Program *s=r->known+id%R3_PROGS;
    if(s->id==id){if(r->shader==s)r->shader=NULL;r3_forget(s);}
}
static void r3_on_DeleteProgram(unsigned id){r3_relink(id);r3g.DeleteProgram(id);}
static void r3_on_LinkProgram(unsigned id){r3_relink(id);r3g.LinkProgram(id);}
static void r3_on_DrawArrays(unsigned mode,int first,int count){
    R3Renderer *r=r3_active();
    if(r){
        if(r3_take(r,mode,first,count,0,NULL))return;
        r3_flush(r,R3_STATE);R3_INC(R3_NATIVE);
    }
    r3g.DrawArrays(mode,first,count);
}
static void r3_on_DrawElements(unsigned mode,int count,unsigned type,const void *indices){
    R3Renderer *r=r3_active();
    if(r){
        if(type&&r3_take(r,mode,0,count,type,indices))return;
        r3_flush(r,R3_STATE);R3_INC(R3_NATIVE);
    }
    r3g.DrawElements(mode,count,type,indices);
}
static void r3_on_UseProgram(unsigned p){
    R3Renderer *r=r3_active();
    if(r&&p!=(unsigned)r->program){
        r3_flush(r,R3_STATE);r->program=(int)p;r->shader=NULL;
    }
    r3g.UseProgram(p);
}
static void r3_on_BindBuffer(unsigned t,unsigned b){
    R3Renderer *r=r3_active();if(r&&t==R3_INDEX)r->element=(int)b;
    r3g.BindBuffer(t,b);
}
static void r3_on_VertexAttribPointer(unsigned a,int n,unsigned t,unsigned char norm,int stride,const void *off){
    r3g.VertexAttribPointer(a,n,t,norm,stride,off);
    R3Renderer *r=r3_active();
    if(r&&!a){
        r->offset=(uintptr_t)off;
        r->attrib_valid=n==4&&t==0x1406&&(stride==16||!stride)&&!(r->offset&3);
        if(r->attrib_valid){
            int vb=0;r3g.GetVertexAttribiv(0,0x889f,&vb);
            r->vertex=(unsigned)vb;
        }
    }
}
static void r3_on_EnableVertexAttribArray(unsigned a){
    R3Renderer *r=r3_active();if(r&&!a)r->attrib_enabled=1;r3g.EnableVertexAttribArray(a);
}
static void r3_on_DisableVertexAttribArray(unsigned a){
    R3Renderer *r=r3_active();if(r&&!a)r->attrib_enabled=0;r3g.DisableVertexAttribArray(a);
}
static void r3_on_ActiveTexture(unsigned t){
    R3Renderer *r=r3_active();
    if(r){
        if(t<R3_UNIT||t>=R3_UNIT+R3_UNITS){r3_flush(r,R3_STATE);r3_stop(r,-8);}
        else r->cur=(int)t-R3_UNIT;
    }
    r3g.ActiveTexture(t);
}
static void r3_on_BindTexture(unsigned t,unsigned tex){
    R3Renderer *r=r3_active();
    if(r&&t==R3_TEX&&r->texture[r->cur]!=(int)tex){
        if(r->q.calls&&!r->shader->bloom&&
           (r->cur==r->shader->sampler[3]||r->cur==r->shader->sampler[4]))r3_flush(r,R3_STATE);
        r->texture[r->cur]=(int)tex;
    }
    r3g.BindTexture(t,tex);
}
static void (*r3_DeleteTextures)(int,const unsigned*);
static void (*r3_TexParameteri)(unsigned,unsigned,int);
static void r3_on_DeleteTextures(int n,const unsigned *list){
    R3Renderer *r=r3_active();
    if(r&&list){
        r3_flush(r,R3_BARRIERS);
        for(int k=0;k<n;k++){
            unsigned id=list[k];
            for(int j=0;j<r->max_units;j++)if((unsigned)r->texture[j]==id)r->texture[j]=0;
            if(r->filters[id%128].id==id)r->filters[id%128].seen=0;
        }
    }
    r3_DeleteTextures(n,list);
}
static void r3_on_TexParameteri(unsigned t,unsigned what,int value){
    R3Renderer *r=r3_active();
    if(r&&t==R3_TEX&&what>=0x2800&&what<=0x2803){
        unsigned id=(unsigned)r->texture[r->cur],ix=what-0x2800;
        __typeof__(r->filters[0]) *f=&r->filters[id%128];
        if(f->id!=id){f->seen=0;f->id=id;}
        if(!(f->seen&(1u<<ix))||f->value[ix]!=value){
            int pending=0;
            for(unsigned j=0;j<r->q.pages;j++)if(r->q.ids[j]==id)pending=1;
            if(r->q.calls&&!r->shader->bloom&&
               (id==(unsigned)r->texture[r->shader->sampler[3]]||id==(unsigned)r->texture[r->shader->sampler[4]]))pending=1;
            if(pending)r3_flush(r,R3_STATE);
            f->seen|=1u<<ix;f->value[ix]=value;
        }
    }else if(r)r3_flush(r,R3_BARRIERS);
    r3_TexParameteri(t,what,value);
}
static void r3_on_UniformMatrix4fv(int loc,int count,unsigned char tr,const float *v){
    R3Renderer *r=r3_active();if(r)r3_note_uniform(r,loc,count,16,tr?NULL:v);
    r3g.UniformMatrix4fv(loc,count,tr,v);
}
static void r3_on_Uniform3fv(int loc,int count,const float *v){
    R3Renderer *r=r3_active();if(r)r3_note_uniform(r,loc,count,3,v);r3g.Uniform3fv(loc,count,v);
}
static void r3_on_Uniform4fv(int loc,int count,const float *v){
    R3Renderer *r=r3_active();if(r)r3_note_uniform(r,loc,count,4,v);r3g.Uniform4fv(loc,count,v);
}
static void r3_on_Uniform1i(int loc,int v){
    R3Renderer *r=r3_active();
    if(r&&r->program>0&&loc>=0){
        R3Program *s=r->known+(unsigned)r->program%R3_PROGS;
        if(s->id==(unsigned)r->program&&s->ready==1){
            int index=-1;
            for(int i=0;i<(s->bloom?2:5);i++)if(loc==s->sampler_loc[i])index=i;
            if(index<0||v<0||v>=5)r3_note_uniform(r,loc,1,1,NULL);
            else if(s->sampler[index]!=v){
                r3_flush(r,R3_STATE);
                s->sampler[index]=v;s->uploaded=0;
            }
        }
    }
    r3g.Uniform1i(loc,v);
}
static unsigned r3_on_GetError(void){
    if(r3_owner()&&r3_pending_error){
        unsigned prior=r3_pending_error;r3_pending_error=0;return prior;
    }
    return r3g.GetError();
}
/* Calls that can change the target, coverage, blend, order or visibility. */
#if FL_GAME_BUILD == 765779
#define R3_BOUNDARIES(F) \
 F(0x4bb610,DeleteFramebuffers,(int n,const unsigned *ids),(n,ids)) \
 F(0x4bb650,Viewport,(int x,int y,int w,int h),(x,y,w,h)) \
 F(0x4bb668,StencilMask,(unsigned m),(m)) \
 F(0x4bb670,ColorMask,(unsigned char a,unsigned char b,unsigned char c,unsigned char d),(a,b,c,d)) \
 F(0x4bb678,DepthMask,(unsigned char m),(m)) \
 F(0x4bb688,Clear,(unsigned m),(m)) \
 F(0x4bb698,CompressedTexImage2D,(unsigned t,int l,unsigned f,int w,int h,int b,int size,const void *d),(t,l,f,w,h,b,size,d)) \
 F(0x4bb6a0,TexImage2D,(unsigned t,int l,int f,int w,int h,int b,unsigned fmt,unsigned ty,const void *d),(t,l,f,w,h,b,fmt,ty,d)) \
 F(0x4bb6c8,ReadPixels,(int x,int y,int w,int h,unsigned fmt,unsigned ty,void *d),(x,y,w,h,fmt,ty,d)) \
 F(0x4bb6e0,RenderbufferStorage,(unsigned t,unsigned f,int w,int h),(t,f,w,h)) \
 F(0x4bb6e8,FramebufferTexture2D,(unsigned t,unsigned a,unsigned tt,unsigned tex,int m),(t,a,tt,tex,m)) \
 F(0x4bb6f8,FramebufferRenderbuffer,(unsigned t,unsigned a,unsigned tt,unsigned buf),(t,a,tt,buf)) \
 F(0x4bb720,BindFramebuffer,(unsigned t,unsigned id),(t,id)) \
 F(0x4bb730,StencilOp,(unsigned a,unsigned b,unsigned c),(a,b,c)) \
 F(0x4bb738,StencilFunc,(unsigned f,int ref,unsigned m),(f,ref,m)) \
 F(0x4bb740,DepthFunc,(unsigned f),(f)) \
 F(0x4bb748,PolygonOffset,(float a,float b),(a,b)) \
 F(0x4bb750,CullFace,(unsigned v),(v)) \
 F(0x4bb758,FrontFace,(unsigned v),(v)) \
 F(0x4bb760,DeleteRenderbuffers,(int n,const unsigned *ids),(n,ids)) \
 F(0x4bb768,Scissor,(int x,int y,int w,int h),(x,y,w,h)) \
 F(0x4bb778,Finish,(void),()) \
 F(0x4bb780,Disable,(unsigned cap),(cap)) \
 F(0x4bb788,Enable,(unsigned cap),(cap)) \
 F(0x4bb790,BlendEquation,(unsigned what),(what)) \
 F(0x4bb798,BlendFunc,(unsigned a,unsigned b),(a,b))
#else
#define R3_BOUNDARIES(F) \
 F(0x4c0608,DeleteFramebuffers,(int n,const unsigned *ids),(n,ids)) \
 F(0x4c0648,Viewport,(int x,int y,int w,int h),(x,y,w,h)) \
 F(0x4c0660,StencilMask,(unsigned m),(m)) \
 F(0x4c0668,ColorMask,(unsigned char a,unsigned char b,unsigned char c,unsigned char d),(a,b,c,d)) \
 F(0x4c0670,DepthMask,(unsigned char m),(m)) \
 F(0x4c0680,Clear,(unsigned m),(m)) \
 F(0x4c0690,CompressedTexImage2D,(unsigned t,int l,unsigned f,int w,int h,int b,int size,const void *d),(t,l,f,w,h,b,size,d)) \
 F(0x4c0698,TexImage2D,(unsigned t,int l,int f,int w,int h,int b,unsigned fmt,unsigned ty,const void *d),(t,l,f,w,h,b,fmt,ty,d)) \
 F(0x4c06c0,ReadPixels,(int x,int y,int w,int h,unsigned fmt,unsigned ty,void *d),(x,y,w,h,fmt,ty,d)) \
 F(0x4c0718,RenderbufferStorage,(unsigned t,unsigned f,int w,int h),(t,f,w,h)) \
 F(0x4c06c8,FramebufferTexture2D,(unsigned t,unsigned a,unsigned tt,unsigned tex,int m),(t,a,tt,tex,m)) \
 F(0x4c06d8,FramebufferRenderbuffer,(unsigned t,unsigned a,unsigned tt,unsigned buf),(t,a,tt,buf)) \
 F(0x4c0720,BindFramebuffer,(unsigned t,unsigned id),(t,id)) \
 F(0x4c0728,StencilOp,(unsigned a,unsigned b,unsigned c),(a,b,c)) \
 F(0x4c0730,StencilFunc,(unsigned f,int ref,unsigned m),(f,ref,m)) \
 F(0x4c0738,DepthFunc,(unsigned f),(f)) \
 F(0x4c0740,PolygonOffset,(float a,float b),(a,b)) \
 F(0x4c0748,CullFace,(unsigned v),(v)) \
 F(0x4c0750,FrontFace,(unsigned v),(v)) \
 F(0x4c0758,DeleteRenderbuffers,(int n,const unsigned *ids),(n,ids)) \
 F(0x4c0760,Scissor,(int x,int y,int w,int h),(x,y,w,h)) \
 F(0x4c0770,Finish,(void),()) \
 F(0x4c0778,Disable,(unsigned cap),(cap)) \
 F(0x4c0780,Enable,(unsigned cap),(cap)) \
 F(0x4c0788,BlendEquation,(unsigned what),(what)) \
 F(0x4c0790,BlendFunc,(unsigned a,unsigned b),(a,b))
#endif
#define R3_MAKE(offset,name,proto,args) static void (*r3_##name)proto; \
    static void r3_on_##name proto{r3_barrier();r3_##name args;}
#define r3_on_BlendFunc r3_flush_BlendFunc
#define r3_on_StencilMask r3_flush_StencilMask
R3_BOUNDARIES(R3_MAKE)
#undef r3_on_StencilMask
#undef r3_on_BlendFunc
#undef R3_MAKE
/* Keep translucent triangles in submission order across redundant state
 * requests. Always forward the driver command, even when no flush is due. */
static void r3_on_BlendFunc(unsigned src,unsigned dst) {
    R3Renderer *r=r3_active();
    if(r3_mask_opt && r && r->q.calls &&
       (unsigned)r3_int(0x80c9)==src && (unsigned)r3_int(0x80cb)==src &&
       (unsigned)r3_int(0x80c8)==dst && (unsigned)r3_int(0x80ca)==dst){
        R3_INC(R3_STABLE_STATE);
        r3_BlendFunc(src,dst);
    } else r3_flush_BlendFunc(src,dst);
}
static void r3_on_StencilMask(unsigned mask) {
    R3Renderer *r=r3_active();
    if(r3_mask_opt && r && r->q.calls &&
       (unsigned)r3_int(0x0b98)==mask && (unsigned)r3_int(0x8ca5)==mask){
        R3_INC(R3_STABLE_STATE);
        r3_StencilMask(mask);
    } else r3_flush_StencilMask(mask);
}
