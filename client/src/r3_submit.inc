/* A batch stores both the packed triangles and an exact list of recoverable
 * source draws. Source buffers/textures remain alive until a barrier. */
static void r3_bind_page(int unit,unsigned tex){
    r3g.ActiveTexture(R3_UNIT+(unsigned)unit);
    r3g.BindTexture(R3_TEX,tex);
}
static void r3_value(int loc,int n,const float *v){
    if(loc<0)return;
    if(n==16)r3g.UniformMatrix4fv(loc,1,0,v);
    else if(n==3)r3g.Uniform3fv(loc,1,v);
    else r3g.Uniform4fv(loc,1,v);
}
static void r3_pose(R3Program *s,const float *pose,const float *params,
                    const float *colour,const float *bones,int vectors){
    r3_value(s->loc[R3_WORLD],16,pose);
    if(!s->bloom){
        r3_value(s->loc[R3_PARAMS],3,params);
        r3_value(s->loc[R3_COLOUR],16,colour);
    }
    if(s->skin&&vectors>0)r3g.Uniform4fv(s->loc[R3_BONES],vectors,bones);
}
static void r3_replay(R3Renderer *r){
    R3Queue *q=&r->q;R3Program *s=r->shader;
    r3g.UseProgram(s->id);if(!r->es2)r3g.BindVertexArray(r->vao);
    r3g.DisableVertexAttribArray(1);
    for(unsigned j=0;j<q->calls;j++){
        const R3Original *o=q->input+j;
        const R3Mat *m=&q->mat[o->mat];
        r3_pose(s,q->pose[j],m->params,m->colour,&q->palette[0][0]+o->bone*4,o->nbones);
        for(int k=0;k<2;k++)r3_bind_page(s->sampler[k],q->ids[o->base[k]]);
        r3g.BindBuffer(R3_ARRAY,o->source);
        r3g.VertexAttribPointer(0,4,0x1406,0,16,(const void*)o->vertex_offset);
        if(o->indices){
            r3g.BindBuffer(R3_INDEX,o->indices);
            r3g.DrawElements(o->mode,o->count,o->type,(const void*)o->index_offset);
        }else r3g.DrawArrays(o->mode,o->first,o->count);
    }
    r3g.BindBuffer(R3_INDEX,0);
    r3g.EnableVertexAttribArray(1);
    r3_pose(s,s->value[R3_WORLD],s->value[R3_PARAMS],s->value[R3_COLOUR],s->bone[0],64);
    for(int i=0;i<2;i++)r3_bind_page(s->sampler[i],(unsigned)r->texture[s->sampler[i]]);
}
static void r3_shared(R3Renderer *r,R3Program *s){
    if(!s->uploaded){
        r3g.Uniform1iv(s->page,r->slots,r->units);
        if(!s->bloom){
            r3g.Uniform1i(s->light,s->sampler[3]);r3g.Uniform1i(s->ocean,s->sampler[4]);
        }
    }
    for(int k=0;k<R3_WORLD;k++)if(s->to[k]>=0){
        size_t bytes=(size_t)r3_width[k]*4;
        if(s->uploaded&&!memcmp(s->sent[k],s->value[k],bytes))continue;
        r3_value(s->to[k],r3_width[k],s->value[k]);
        memcpy(s->sent[k],s->value[k],bytes);
    }
    s->uploaded=1;
}
static unsigned r3_draw_batch(R3Renderer *r){
    R3Queue *q=&r->q;R3Program *s=r->shader;
    r3g.UseProgram(s->linked);if(!r->es2)r3g.BindVertexArray(r->vao);
    r3g.BindBuffer(R3_ARRAY,r->vbo);
    r3g.BufferData(R3_ARRAY,(intptr_t)q->verts*sizeof(R3Vertex),q->vertices,0x88e0);
    r3g.VertexAttribPointer(0,4,0x1406,0,sizeof(R3Vertex),NULL);
    r3g.VertexAttribPointer(1,4,0x1403,0,sizeof(R3Vertex),(const void*)16);
    for(unsigned i=0;i<q->pages;i++)r3_bind_page(r->units[i],q->ids[i]);
    r3_shared(r,s);
    r3g.UniformMatrix4fv(s->to[R3_WORLD],(int)q->calls,0,q->pose[0]);
    if(s->skin)r3g.Uniform4fv(s->to[R3_BONES],(int)q->bones,q->palette[0]);
    if(!s->bloom){
        float params[R3_MATS][3],colour[R3_MATS][16];
        for(unsigned j=0;j<q->mats;j++){
            memcpy(params[j],q->mat[j].params,12);memcpy(colour[j],q->mat[j].colour,64);
        }
        r3g.Uniform3fv(s->to[R3_PARAMS],(int)q->mats,params[0]);
        r3g.UniformMatrix4fv(s->to[R3_COLOUR],(int)q->mats,0,colour[0]);
    }
    unsigned err=r3g.GetError();
    if(!err){
        r3g.DrawArrays(4,0,(int)q->verts);
        err=r3g.GetError();
    }
    for(unsigned i=0;i<q->pages;i++)r3_bind_page(r->units[i],(unsigned)r->texture[r->units[i]]);
    return err;
}
static void r3_flush(R3Renderer *r,int reason){
    if(!r||!r->q.calls)return;
    R3Queue *q=&r->q;R3Program *s=r->shader;
    int vao=0,array=0;
    R3SavedAttributes saved={0};
    LARGE_INTEGER start,end;QueryPerformanceCounter(&start);
    if(r->es2)r3_es2_save(&saved);
    else r3g.GetIntegerv(0x85b5,&vao);
    r3g.GetIntegerv(0x8894,&array);
    unsigned prior=r3g.GetError();
    if(prior&&!r3_pending_error)r3_pending_error=prior;
    unsigned err=prior;
    if(r->es2){
        r3g.EnableVertexAttribArray(0);
        r3g.EnableVertexAttribArray(1);
    }
    if(reason>=0)R3_INC(reason);
    if(q->calls>1&&!err)err=r3_draw_batch(r);
    if(q->calls==1||err){
        r3_replay(r);R3_ADD(R3_REPLAYS,q->calls);
        if(q->calls==1)R3_INC(R3_SINGLE);
    }else{
        R3_INC(R3_MERGES);R3_ADD(R3_SAVED,q->calls-1);
        if(q->mats>1)R3_INC(R3_MULTIMAT);
        if(q->pages>1)R3_INC(R3_MULTITEX);
        if(s->skin)R3_ADD(R3_SKIN,q->calls);
        if(s->bloom)R3_ADD(R3_BLOOM,q->calls);
        for(unsigned i=1;i<q->calls;i++){
            const R3Original *a=q->input+i-1,*b=a+1;
            if(a->source!=b->source)R3_INC(R3_SOURCES);
            else if(a->first==b->first&&a->count==b->count&&a->vertex_offset==b->vertex_offset&&
                a->indices==b->indices&&a->index_offset==b->index_offset)R3_INC(R3_REPEATED);
        }
        if(r3_read_status()==2)r3_status(3);
    }
    r3g.ActiveTexture(R3_UNIT+(unsigned)r->cur);
    if(r->es2)r3_es2_restore(&saved);
    else r3g.BindVertexArray((unsigned)vao);
    r3g.BindBuffer(R3_ARRAY,(unsigned)array);
    r3g.UseProgram(s->id);
    q->calls=q->verts=q->mats=q->pages=q->bones=0;
    unsigned restore=r3g.GetError();
    if(err||restore){
        fl_log("R3 submit GL=%x restore=%x",err,restore);
        r3_stop(r,-7);
    }
    QueryPerformanceCounter(&end);
    if(r->frequency)R3_ADD(R3_CPU_US,((uint64_t)(end.QuadPart-start.QuadPart)*1000000)/r->frequency);
}
static int r3_page(R3Queue *q,unsigned id,unsigned *count,unsigned limit){
    for(unsigned i=0;i<*count;i++)if(q->ids[i]==id)return (int)i;
    if(*count>=limit)return -1;
    q->ids[*count]=id;return (int)(*count)++;
}
static int r3_mat(R3Queue *q,const R3Program *p){
    if(p->bloom)return 0;
    for(unsigned i=0;i<q->mats;i++)if(!memcmp(q->mat[i].params,p->value[R3_PARAMS],12)&&
       !memcmp(q->mat[i].colour,p->value[R3_COLOUR],64))return (int)i;
    return q->mats>=(unsigned)(p->mat_limit?p->mat_limit:R3_MATS)?-1:(int)q->mats;
}
static int r3_queue(R3Renderer *r,R3Original o){
    R3Program *s=r->shader;R3Queue *q=&r->q;
    if(o.count<3||o.count>R3_VERTS||(o.mode!=4&&o.mode!=5)||(o.mode==4&&o.count%3))return 0;
    unsigned out=o.mode==4?(unsigned)o.count:(unsigned)(o.count-2)*3u;
    if(out>R3_VERTS)return 0;
    if(!r->texture[s->sampler[0]])return 0;
    for(int attempt=0;attempt<2;attempt++){
        unsigned pages=q->pages;
        int mat=r3_mat(q,s);
        int slot0=r3_page(q,(unsigned)r->texture[s->sampler[0]],&pages,(unsigned)r->slots);
        int slot1=r3_page(q,(unsigned)r->texture[s->sampler[1]],&pages,(unsigned)r->slots);
        if(q->calls>=(unsigned)s->pose_limit||q->verts+out>R3_VERTS||mat<0||slot0<0||slot1<0){
            if(!q->calls)return 0;
            r3_flush(r,(slot0<0||slot1<0)?R3_SAMPLER:R3_LIMIT);
            if(!r->enabled)return 0;
            continue;
        }
        uint16_t tag[4]={(uint16_t)q->calls,(uint16_t)(mat+8*q->bones),(uint16_t)slot0,(uint16_t)slot1};
        unsigned bones=0;
        if(!r3_fill(r,&o,out,tag,&bones)){R3_INC(R3_BADBUFFER);return 0;}
        if(q->bones+bones>(unsigned)s->bone_limit){
            if(!q->calls)return 0;
            r3_flush(r,R3_LIMIT);if(!r->enabled)return 0;
            continue;
        }
        o.mat=(uint16_t)mat;o.bone=(uint16_t)q->bones;o.nbones=(uint16_t)bones;
        o.base[0]=(uint16_t)slot0;o.base[1]=(uint16_t)slot1;
        if((unsigned)mat==q->mats){
            memcpy(q->mat[mat].params,s->value[R3_PARAMS],12);
            memcpy(q->mat[mat].colour,s->value[R3_COLOUR],64);q->mats++;
        }
        if(bones)memcpy(q->palette+q->bones,s->bone,bones*16u);
        memcpy(q->pose[q->calls],s->value[R3_WORLD],64);
        q->input[q->calls++]=o;q->bones+=bones;q->verts+=out;q->pages=pages;
        return 1;
    }
    return 0;
}
