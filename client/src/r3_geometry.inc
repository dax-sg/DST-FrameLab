/* Only expanded source positions and UVs are reusable. Do not cache the
 * matrix, colour, active skin, page bindings or interpolated bone values.
 * A stream edit/delete, eviction or world switch invalidates the revision. */
static int r3_fill(R3Renderer *r,const R3Original *o,unsigned output,
                   const uint16_t tag[4],unsigned *bones) {
    if (output>R3_MESH_VERTS) return r3_fill_source(r,o,output,tag,bones);
    const unsigned slot=(o->source*2654435761u + o->indices*31u + (unsigned)o->first*7u +
                         (unsigned)(o->vertex_offset>>4) + (unsigned)(o->index_offset>>1) +
                         o->mode*19u + r->shader->skin*53u) % R3_MESH_SLOTS;
    R3Mesh *mesh=&r->meshes[slot];
    const R3Original *key=&mesh->src;
    R3Vertex *out=r->q.vertices+r->q.verts;
    if (mesh->count==output && mesh->epoch==r->geometry_epoch && mesh->skin==r->shader->skin &&
        key->source==o->source && key->indices==o->indices && key->type==o->type &&
        key->vertex_offset==o->vertex_offset && key->index_offset==o->index_offset &&
        key->first==o->first && key->count==o->count && key->mode==o->mode) {
        for(unsigned i=0;i<output;i++){
            memcpy(out[i].xyuv,mesh->xyuv[i],16);
            memcpy(out[i].key,tag,8);
        }
        *bones=mesh->bones;
        R3_INC(R3_GEO_HIT);
        return 1;
    }
    R3_INC(R3_GEO_MISS);
    if (!r3_fill_source(r,o,output,tag,bones)) return 0;
    mesh->epoch=r->geometry_epoch;
    mesh->src=*o;mesh->count=output;mesh->skin=r->shader->skin;mesh->bones=*bones;
    for(unsigned i=0;i<output;i++)memcpy(mesh->xyuv[i],out[i].xyuv,16);
    return 1;
}
