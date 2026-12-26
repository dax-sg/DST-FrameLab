#include "segments.hpp"
#include "texture_pool.hpp"
#include <miniz.h>
#include <random>
#include <thread>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
using namespace dst768513;
using namespace dst768513::segments;
using Data=std::vector<Byte>;
static std::atomic<size_t> tested{};
#define CHECK(c) do{if(!(c)){std::fprintf(stderr,"failed line %d: %s\n",__LINE__,#c);std::abort();}++tested;}while(0)
struct File { Data data;size_t cursor{};bool shortRead{}; };
struct Entry {
    Byte *block{},*nextIn{},*nextOut{};
    U32 availIn{},availOut{},raw{},inLeft{},outLeft{},method{},offset{},base{},totalOut{},runningCRC{},expectedCRC{};
    File* file{};
    void* context{};
    int (*seek)(void*,File*,U32,int)=[](void*,File* f,U32 n,int)->int{
        if(n>f->data.size())return -1;
        f->cursor=n;return 0;
    };
    U32 (*read)(void*,File*,Byte*,U32)=[](void*,File* f,Byte* b,U32 n)->U32{
        if(f->cursor+n>f->data.size())return 0;
        if(n&&f->shortRead){--n;f->shortRead=false;}
        std::memcpy(b,f->data.data()+f->cursor,n);
        f->cursor+=n;return n;
    };
};
static int original(Entry& z,mz_stream& d,Byte* out,U32 count){
    U32 n=std::min(count,z.outLeft);
    if(!n)return 0;
    d.next_out=out;d.avail_out=n;
    while(d.avail_out){
        if(!z.availIn&&z.inLeft){
            U32 got=std::min<U32>(16384,z.inLeft);
            if(z.seek(nullptr,z.file,z.base+z.offset,0)||z.read(nullptr,z.file,z.block,got)!=got)return -2;
            z.inLeft-=got;z.offset+=got;z.nextIn=z.block;z.availIn=got;
        }
        d.next_in=z.nextIn;d.avail_in=z.availIn;
        int rc=mz_inflate(&d,MZ_NO_FLUSH);
        z.nextIn=const_cast<Byte*>(d.next_in);z.availIn=d.avail_in;
        if(rc==MZ_STREAM_END)break;
        if(rc!=MZ_OK)return -1;
    }
    n-=d.avail_out;
    z.runningCRC=libdeflate_crc32(z.runningCRC,out,n);z.totalOut+=n;z.outLeft-=n;
    return int(n);
}
void chunks(){
    Counts s;
    std::mt19937 rng{768513};
    Data raw(1300577),encoded(raw.size()*2),out(raw.size()+8),buf(16384);
    for(size_t i=0;i<raw.size();++i)raw[i]=i%13<5?Byte(5):Byte(rng());
    auto size=tdefl_compress_mem_to_mem(encoded.data(),encoded.size(),raw.data(),raw.size(),128);
    CHECK(size>32768&&size<raw.size());
    encoded.resize(size);
    for(int i=0;i<25;++i){
        auto& data=i?encoded:raw;
        File f{Data(63+data.size(),1)};
        std::memcpy(f.data.data()+63,data.data(),data.size());
        Entry e{};
        e.file=&f;e.block=buf.data();e.base=32;e.offset=31;e.inLeft=U32(data.size());
        e.method=i?8:0;e.outLeft=U32(raw.size());
        e.expectedCRC=libdeflate_crc32(0,raw.data(),raw.size());
        mz_stream z{};
        CHECK(!mz_inflateInit2(&z,-15));
        CHECK(stored(e,out.data(),0,s)==-1&&stored(e,nullptr,1,s)==-1);
        if(!i){
            auto copy=e;copy.raw=1;CHECK(stored(copy,out.data(),1,s)<0);
            copy=e;copy.base=UINT32_MAX;CHECK(stored(copy,out.data(),1,s)<0);
            copy=e;++copy.expectedCRC;CHECK(stored(copy,out.data(),e.outLeft,s)<0&&!copy.totalOut);
            f.shortRead=true;CHECK(stored(e,out.data(),5,s)<0&&!e.totalOut);
        }else if(i==1)f.shortRead=true;
        std::fill(out.begin(),out.end(),0xab);
        while(e.outLeft){
            U32 n=e.totalOut?U32(1+rng()%144777):U32(35800+1000*i);
            auto left=e.outLeft,at=e.totalOut;
            auto call=[&]{return original(e,z,out.data()+at,n);};
            int got=i?segments::deflate(e,out.data()+at,n,s,call):stored(e,out.data()+at,n,s);
            CHECK(got==int(std::min(n,left))&&e.totalOut==at+got&&e.outLeft+got==left);
            CHECK(e.offset+e.inLeft==31+data.size());
            CHECK(!e.availIn||(e.nextIn>=buf.data()&&e.nextIn+e.availIn<=buf.data()+buf.size()));
        }
        CHECK(e.expectedCRC==e.runningCRC&&!memcmp(out.data(),raw.data(),raw.size()));
        CHECK(out[raw.size()]==0xab);
        CHECK(!mz_inflateEnd(&z));
    }
    CHECK(s.failed==3&&s.rewound>0&&s.stored>0&&s.deflate>0);
    std::printf("segments stored=%llu bulk=%llu rewind=%llu retries=%llu\n",s.stored.load(),s.deflate.load(),s.rewound.load(),s.failed.load());
}
void scratch(){
    TexturePool p;
    std::map<Byte*,size_t> all;
    std::mutex mu;
    auto create=[&](size_t n){auto b=new Byte[n];std::lock_guard guard(mu);CHECK(all.emplace(b,n).second);return b;};
    auto drop=[&](Byte* b,size_t n){std::lock_guard guard(mu);CHECK(all.at(b)==n);all.erase(b);delete[] b;};
    auto give=[&](Byte* b,size_t n){if(!p.release(b,n))drop(b,n);};
    constexpr size_t MiB=1u<<20;
    CHECK(p.available(MiB)==0&&p.available(8ull<<30)==48*MiB);
    p.trim(48*MiB,drop);
    {
        size_t left=5100,right=6000;
        auto first=p.acquire(left,create);
        auto other=p.acquire(right,create);
        CHECK(first&&other&&first!=other&&left==8192&&right==8192);
        give(first,left);
        size_t fresh=4700;
        auto again=p.acquire(fresh,create);
        CHECK(again==first&&fresh==8192&&p.smallHits==1);
        // Pending game vectors keep ownership when loading ends.
        p.trim(0,drop);
        p.trim(48*MiB,drop); // the next VM opened before the old buffers returned
        give(other,right);give(again,fresh);
        CHECK(!p.bytes()&&!p.retained&&all.empty());
        size_t amount=6200;
        auto during=p.acquire(amount,[&](size_t n){
            auto* b=create(n);
            p.trim(0,drop);p.trim(48*MiB,drop);
            return b;
        });
        CHECK(during&&!p.retained);
        give(during,amount);
        CHECK(!p.bytes()&&!p.retained&&all.empty());
    }
    // A changed game vector may no longer report its recorded capacity.
    // Reject the handoff and forget our slot before the original free.
    for(size_t reported : {0u,5100u,65536u,33554432u}){
        size_t actual=5100;
        auto* owned=p.acquire(actual,create);
        CHECK(owned&&actual==8192&&p.retained==1);
        CHECK(!p.release(owned,reported));
        CHECK(!p.bytes()&&!p.retained);
        drop(owned,actual);
    }
    size_t n=70000;auto a=p.acquire(n,create);CHECK(n==131072);give(a,n);
    size_t m=70000;auto b=p.acquire(m,create);CHECK(a==b&&p.hits==2&&p.smallHits==1);
    p.trim(0,drop);CHECK(p.bytes()==m);
    give(b,m);CHECK(!p.bytes()&&!p.retained);
    p.trim(48*MiB,drop);
    std::vector<std::thread> threads;
    for(unsigned t=0;t<7;++t)threads.emplace_back([&,t]{
        std::mt19937 rng{t};
        for(unsigned i=0;i<260;++i){
            size_t wanted=1+rng()%(3*MiB),amount=wanted;
            auto raw=p.acquire(amount,create);
            CHECK(raw&&amount>=wanted&&p.bytes()<=48*MiB);
            raw[0]=Byte(t);raw[amount-1]=Byte(t);
            if(t==0&&!(i%11))p.trim((i%3)*20*MiB,drop);
            CHECK(raw[0]==Byte(t)&&raw[amount-1]==Byte(t));give(raw,amount);
        }
    });
    for(auto& t:threads)t.join();
    p.trim(0,drop);
    CHECK(all.empty()&&!p.bytes()&&!p.retained&&p.hits>10&&p.peak<=48*MiB);
    std::printf("scratch reuse=%llu trimmed=%llu spill=%llu peak=%llu\n",p.hits.load(),p.trimmed.load(),p.overflow.load(),p.peak.load());
}
int main(){chunks();scratch();std::printf("PASS %zu checks\n",tested.load());}
