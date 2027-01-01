#include <engine/scene/precision_points.hpp>
#include <atomic>
#include <cstdio>
#include <thread>
using namespace engine::scene;
using namespace engine::scene::precision;
#define CHECK(q) do{if(!(q)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#q);return 1;}}while(0)
int main(){
    Store s;Id owner=s.create({0,0,0,1,2,3,4,5,6}),view=s.share(owner);
    CHECK(owner&&view&&view!=owner&&s.generation(view)==1);
    auto r=s.read(view,1,1,1);CHECK(r&&(*r==std::vector<double>{1,2,3}));(*r)[0]=100;
    CHECK((*s.read(owner,1,1,1))[0]==1);
    std::array<double,3> same{1,2,3},newRow{1,8,3},bad{1,std::numeric_limits<double>::quiet_NaN(),3};
    CHECK(s.patch(owner,1,1,same)==1&&s.patch(view,1,1,newRow)==0&&s.patch(owner,1,1,bad)==0);
    CHECK(s.patch(owner,1,1,newRow)==2&&s.patch(owner,1,1,same)==0&&!s.read(view,1,0,1));
    auto d=s.changes(view,1);CHECK(d&&d->generation==2&&!d->full&&d->first==1&&d->count==1);
    d=s.changes(view,0);CHECK(d&&d->full&&d->count==3&&!s.changes(owner,3));
    d=s.changes(view,2);CHECK(d&&!d->full&&d->count==0);
    for(int n=0;n<65;n++){newRow[2]=100+n;CHECK(s.patch(owner,s.generation(owner),2,newRow));}
    CHECK(s.changes(view,2)->full&&!s.changes(view,3)->full); // exact 64-revision boundary
    CHECK(!s.read(owner,s.generation(owner),4,1)&&!s.patch(owner,s.generation(owner),3,newRow));
    CHECK(s.close(owner)&&!s.close(owner)&&s.generation(view)&&!s.share(owner));
    s.clear();CHECK(!s.generation(view)&&!s.close(view)&&s.create({1,2,3})>view);
    // Repeat cross-thread conditional writes. A snapshot is a copy of one committed generation.
    Store tx;owner=tx.create({0,0,0});view=tx.share(owner);std::atomic<bool> valid{true};
    std::thread writer([&]{for(int i=1;i<=4096;i++){std::array<double,3> f{double(i),double(i),double(i)};if(tx.patch(owner,i,0,f)!=Id(i+1))valid=false;}});
    for(int i=0;i<4096;i++){
        auto g=tx.generation(view);auto v=tx.read(view,g,0,1);
        if(v&&((*v)[0]!=double(g-1)||(*v)[1]!=(*v)[0]||(*v)[2]!=(*v)[0]))valid=false;
    }
    writer.join();CHECK(valid&&tx.generation(view)==4097);
    // Full table of independent aliases is bounded, and IDs never reappear after release.
    std::vector<Id> leases;for(std::size_t i=2;i<Store::maxHandles;i++){auto h=tx.share(owner);CHECK(h);leases.push_back(h);}
    CHECK(!tx.share(owner)&&!tx.create({0,0,0}));for(auto h:leases)CHECK(tx.close(h));CHECK(tx.share(owner)>leases.back());
    CHECK(tx.close(owner)&&tx.close(view));
    Store mem;
    std::vector<double> sixMiB(Store::maxPoints*3);std::vector<Id> big;
    for(int i=0;i<5;i++){auto h=mem.create(sixMiB);CHECK(h);big.push_back(h);}
    CHECK(!mem.create(sixMiB));auto held=mem.share(big[0]);CHECK(held&&mem.close(big[0])&&!mem.create(sixMiB));
    CHECK(mem.close(held)&&mem.create(sixMiB));
    std::vector<double> overreserved(3);overreserved.reserve(3*Store::maxPoints+1);CHECK(!mem.create(std::move(overreserved)));
    CHECK(!mem.create({1,2})&&!mem.create({0,std::numeric_limits<double>::infinity(),0}));
    // Exact tie-to-even thresholds and origin subtraction, including cancellation residual.
    const double tie=std::ldexp(1.,-24);
    auto f=preview(affine::identity,{0,0,0},std::array{1.+tie,1.+3*tie,0.},tie);
    CHECK(f&&(*f)[0]==1.f&&(*f)[1]==std::nextafter(std::nextafter(1.f,2.f),2.f));
    CHECK(!preview(affine::identity,{0,0,0},std::array{1.+tie,0.,0.},std::nextafter(tie,0.)));
    CHECK(!preview(affine::identity,{1e16,0,0},std::array{1.,0.,0.},0.));
    CHECK(!preview(affine::identity,{},std::array{1e70,0.,0.},1e70));
    CHECK(!preview(affine::identity,{},std::array{1.,0.,0.},-1.));
    CHECK(!preview(affine::identity,{},std::array{0.,0.,std::numeric_limits<double>::infinity()},1.));
    CHECK(std::fesetround(FE_UPWARD)==0);CHECK(!preview(affine::identity,{},std::array{0.,0.,0.},0.));
    CHECK(std::fesetround(FE_TONEAREST)==0);
    auto mm=affine::trs({1e9,0,0},{0,0,0,1},{1,1,1});CHECK(mm);
    CHECK(!preview(*mm,{},std::array{.125,0.,0.},0.));
    f=preview(*mm,{1e9,0,0},std::array{.125,0.,0.},0.);CHECK(f&&(*f)[0]==.125f);
    std::printf("PASS 4096 concurrent writes, 64-entry invalidation, 1024 handle and 32 MiB budgets, f64/f32 rounding and ownership\n");
}
