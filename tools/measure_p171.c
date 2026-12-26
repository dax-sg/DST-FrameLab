/* P17.1: exercise the call boundary as well as static direct calls.
 * Include in a throwaway copy of server/tests with the same compiler.
 * Compare complete real scanner/build lookups on a private fixture.
 * No DLL loading or game invocation. */
#define wmain fl_original_test_entry
#include "unit.c"
#undef wmain
static volatile uintptr_t total;
static srv_find_build_fn volatile build_lookup17=sj_srv_find_build_fast;
static void *build_call17(void *mgr,const SjMsvcHashedString *id,unsigned indirect) {
  if (indirect) return build_lookup17(mgr,id,0);
  return sj_srv_find_build_fast(mgr,id,0);
}
static uint64_t now17(void){LARGE_INTEGER t;QueryPerformanceCounter(&t);return t.QuadPart;}
static double rate;
static uint32_t keys[32768];
static struct { unsigned char pad[0xe0]; SjMsvcBuildEntry *beg,*end; } manager;
static SjMsvcBuildEntry entries[4096];
static void buildcase17(unsigned mode,unsigned indirect){
  uint32_t rng=5399;
  for(unsigned i=0;i<4096;i++){ entries[i].hash=1+i; entries[i].build_ptr=(void*)(uintptr_t)(1+i); }
  manager.beg=entries;manager.end=entries+4096;
  for(unsigned i=0;i<32768;i++){
    rng=rng*1664525u+1013904223u;
    unsigned z=rng>>16;
    /* Hot, 32 conflict-free assets, four original aliases, mixed bursts, scan. */
    unsigned key=mode==0 ? 1u:mode==1 ? 1+(z%32):mode==2 ? (1+(i%4)*64):
      mode==3 ? (i%19==0 ? 1+(z%4096):1+((i/47)%24)) : 1+(z%4096);
    keys[i]=key;
  }
  sj_srv_anim_cache_reset();
  uint64_t start=now17();uintptr_t s=0;
  for(unsigned n=0;n<16;n++)for(unsigned i=0;i<32768;i++){
    SjMsvcHashedString id={0};id.hash=keys[i];
    void *x=build_call17(&manager,&id,indirect);
    if((uintptr_t)x!=keys[i])abort();
    s+=(uintptr_t)x;
  }
  double elapsed=(now17()-start)*rate/524288.;
  total+=s;printf("%s%u %.4f\n",indirect?"call":"build",mode,elapsed);
}
static SjMsvcSpatialCell fixture[768];
static unsigned home17(const SjMsvcSpatialCell *c){
  uintptr_t u=(uintptr_t)c;return (unsigned)(((u>>5)^(u>>11))&63);
}
static void scancase17(unsigned mode) {
  static uint8_t data[2][128][0x240];
  static void *members[2][128];
  SjSrvFindEntItem rows[128];
  SjMsvcSpatialCell *cells[2]={fixture,NULL};
  for(unsigned k=1;k<768;k++)
    if((mode==1 && home17(fixture+k)==home17(fixture)) ||
       (mode!=1 && (home17(fixture+k)>>1)!=(home17(fixture)>>1))){cells[1]=fixture+k;break;}
  if(!cells[1])abort();
  for(unsigned j=0;j<2;j++){
    for(unsigned i=0;i<128;i++){*(uint32_t*)(data[j][i]+8)=1+128*j+i;members[j][i]=data[j][i];}
    cells[j]->ents.begin=members[j];cells[j]->ents.end=members[j]+128;
  }
  sj_srv_fe_cell_snap_invalidate();
  uint64_t start=now17();uintptr_t sum=0;
  for(unsigned i=0;i<24000;i++){
    if(mode==2 && i%8==0)sj_srv_fe_cell_snap_invalidate();
    /* Ordinary freshness loss without the explicit VM clear. */
    if(mode==3 && i%8==0)++fl_space.epoch;
    if(mode==4 && i%8==0) {
      for (unsigned x=1;x<=6;++x) sj_srv_fe_on_add_tag(x*353u+i);
    }
    SjMsvcSpatialCell *a=cells[i&1];
    size_t n=sj_srv_fe_scan_cells_raw(a,a+1,8,0,0,0,6,NULL,0,NULL,0,NULL,0,rows,128);
    if(n!=128 || rows[0].guid!=1+(i&1)*128)abort();
    sum+=rows[127].guid;
  }
  total+=sum;printf("cell%u %.4f\n",mode,(now17()-start)*rate/24000.);
}
int main(void){
  LARGE_INTEGER hz;QueryPerformanceFrequency(&hz);rate=1.e9/hz.QuadPart;
  for(unsigned k=0;k<2;k++)for(unsigned j=0;j<5;j++)buildcase17(j,k);
  for(unsigned j=0;j<5;j++)scancase17(j);
  printf("sum %llu\n",(unsigned long long)total);return 0;
}
