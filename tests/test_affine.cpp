#include <engine/scene/affine.hpp>
#include <cstdio>
using namespace engine::scene::affine;
#define CHECK(x) do {if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);++failures;}}while(0)
int main(){
    int failures=0;
    auto q=rotation_axis({0,0,1},90); auto m=trs({1000,2,3},*q,{2,3,4});
    CHECK(q&&m);
    auto pos=point(*m,{1,0,0});CHECK(pos&&std::abs((*pos)[0]-1000)<1e-12&&std::abs((*pos)[1]-4)<1e-12);
    auto inv=inverse(*m); auto roundtrip=point(*inv,*pos);CHECK(inv&&roundtrip&&std::abs((*roundtrip)[0]-1)<1e-12);
    auto tangent=point(*m,{1,-1,0},true),n=normal(*m,{1,1,0});
    CHECK(tangent&&n&&std::abs((*tangent)[0]*(*n)[0]+(*tangent)[1]*(*n)[1])<1e-12);
    auto mirror=trs({0,0,0},{0,0,0,1},{-2,3,4});CHECK(mirror);
    CHECK((*normal(*mirror,{1,0,0}))[0]==-1);
    CHECK(!trs({0,0,0},{0,0,0,0},{1,1,1}));
    CHECK(!inverse(*trs({0,0,0},{0,0,0,1},{1,1,1e-14})));
    Quaternion negative=*q;for(auto& x:negative)x=-x;
    auto same=interpolate(*q,negative,.5); CHECK(same&&std::abs((*same)[2]-(*q)[2])<1e-14);
    auto half=interpolate({0,0,0,1},*q,.5); auto mid=trs({0,0,0},*half,{1,1,1});
    auto p=point(*mid,{1,0,0});CHECK(std::abs((*p)[0]-std::sqrt(.5))<1e-12&&std::abs((*p)[1]-std::sqrt(.5))<1e-12);
    auto b=basis(2,1,.001);p=point(*b,{10,20,30});
    CHECK(std::abs((*p)[0]-.01)<1e-12&&std::abs((*p)[1]-.03)<1e-12&&std::abs((*p)[2]+.02)<1e-12);
    auto large=trs({1e9,0,0},{0,0,0,1},{1,1,1});p=point(*large,{.001,0,0});
    CHECK(std::abs((*p)[0]-1e9-.001)<1e-7 && (*p)[0]!=1e9);
    Matrix moved=identity;moved[12]=1;
    Matrix around=*trs({3,0,0},*q,{1,1,1});
    std::vector<int32_t> parents={2,-1,1};std::vector<Matrix> local={moved,around,moved};
    auto worlds=hierarchy(parents,local);
    CHECK(worlds&&std::abs((*worlds)[0][12]-3)<1e-12&&std::abs((*worlds)[0][13]-2)<1e-12);
    parents[1]=0;CHECK(!hierarchy(parents,local));
    parents.assign(4096,0);local.assign(4096,moved);
    for(int i=0;i<4095;++i)parents[i]=i+1;parents[4095]=-1;
    worlds=hierarchy(parents,local);CHECK(worlds&&(*worlds)[0][12]==4096);
    parents[4095]=0;CHECK(!hierarchy(parents,local));
    parents.push_back(-1);local.push_back(moved);CHECK(!hierarchy(parents,local));
    return failures!=0;
}
