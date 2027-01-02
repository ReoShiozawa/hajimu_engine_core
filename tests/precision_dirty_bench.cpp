/* 任意で実行するCPU測定。1点変更後の元データ取得＋変換と全点の同じ処理を比較。
 * 出力一致を毎回確認。GPU描画時間、アプリ全体の速度、常時保証値を表さない。 */
#include <engine/scene/precision_points.hpp>
#include <chrono>
#include <cstdio>
using namespace engine::scene;
int main(){
    constexpr size_t n=131072,changed=n/2+7;
    std::vector<double> p(3*n);
    for(size_t i=0;i<n;i++){p[3*i]=double(i%512)/8;p[3*i+1]=double(i/512)/4;p[3*i+2]=double(i%64)/16;}
    precision::Store store;const auto owner=store.create(std::move(p)),view=store.share(owner);
    auto m=affine::trs({1e9,-1e9,1e8},{0,0,0,1},{1,1,1});affine::Vec origin{1e9,-1e9,1e8};
    std::vector<double> whole,dirty;
    auto run=[&](auto version,size_t first,size_t count){
        auto points=store.read(view,version,first,count);return precision::preview(*m,origin,*points,0.);
    };
    for(int t=0;t<33;t++){
        const auto before=store.generation(owner);
        std::array<double,3> next{double(t)+.125,double(t)-.375,double(t)+.75};
        auto after=store.patch(owner,before,changed,next);
        auto d=store.changes(view,before);
        if(!after||!d||d->full||d->first!=changed||d->count!=1)return 2;
        std::optional<std::vector<float>> all,part;
        auto measure=[&](auto fn){auto start=std::chrono::steady_clock::now();fn();
            return std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count();};
        double a,b;
        if(t%2){a=measure([&]{all=run(after,0,n);});b=measure([&]{part=run(after,d->first,d->count);});}
        else{b=measure([&]{part=run(after,d->first,d->count);});a=measure([&]{all=run(after,0,n);});}
        if(!part||!all||part->size()!=3||all->size()!=3*n||!std::equal(part->begin(),part->end(),all->begin()+3*changed))return 3;
        if(t>=2){whole.push_back(a);dirty.push_back(b);}
    }
    std::sort(whole.begin(),whole.end());std::sort(dirty.begin(),dirty.end());
    std::printf("{\"points\":%zu,\"changedPoints\":1,\"checkedRuns\":33,\"measuredRuns\":31,\"fullP50us\":%.3f,\"changedP50us\":%.3f,\"fullP95us\":%.3f,\"changedP95us\":%.3f}\n",
        n,whole.at(15),dirty.at(15),whole.at(29),dirty.at(29));
}
