#pragma once
#include "affine.hpp"
#include <bit>
#include <cfenv>
#include <memory>
#include <mutex>
#include <unordered_map>

namespace engine::scene::precision {
using afMatrix=affine::Matrix;
using afVec=affine::Vec;
using Id=std::uint64_t;
struct Dirty { Id generation=0; std::size_t first=0,end=0; }; // [first,end), in xyz rows
struct Delta { Id generation; bool full; std::size_t first,count; };

// 設計の倍精度点列だけを保存する。描画用コピーを書き戻す経路を作らない。
class Store {
    static constexpr Id maxId=(Id{1}<<53)-1;
    struct Data {
        explicit Data(std::vector<double> p):xyz(std::move(p)){}
        std::vector<double> xyz;
        Id generation=1;
        std::array<Dirty,64> log{};
    };
    struct Entry {std::shared_ptr<Data> data; bool writable;};
    mutable std::mutex mutex_;
    std::unordered_map<Id,Entry> refs_;
    Id next_=1;
    std::size_t bytes_=0;
    bool room_for_handle()const{return refs_.size()<maxHandles&&next_<=maxId;}
    static bool valid(std::span<const double> a){
        if(a.size()%3||a.size()>maxPoints*3)return false;
        for(double v:a)if(!std::isfinite(v)||std::abs(v)>1e100)return false;
        return true;
    }
public:
    static constexpr std::size_t maxPoints=262144,maxBytes=32U*1024*1024,maxHandles=1024;
    Id create(std::vector<double> p){
        if(p.empty()||p.capacity()>maxPoints*3||!valid(p))return 0;
        const auto bytes=p.capacity()*sizeof(double);
        std::lock_guard lock(mutex_);
        if(!room_for_handle()||bytes>maxBytes-bytes_)return 0;
        auto data=std::make_shared<Data>(std::move(p));
        refs_.emplace(next_,Entry{std::move(data),true});
        bytes_+=bytes;return next_++;
    }
    Id share(Id id){
        std::lock_guard lock(mutex_);auto i=refs_.find(id);
        if(i==refs_.end()||!room_for_handle())return 0;
        refs_.emplace(next_,Entry{i->second.data,false});return next_++;
    }
    bool close(Id id){
        std::lock_guard lock(mutex_);auto i=refs_.find(id);if(i==refs_.end())return false;
        if(i->second.data.use_count()==1)bytes_-=i->second.data->xyz.capacity()*sizeof(double);
        refs_.erase(i);return true;
    }
    void clear(){
        std::lock_guard lock(mutex_);refs_.clear();bytes_=0;
        // 次のIDをリセットしない。前のworldで使ったIDの再有効化を防ぐ。
    }
    Id generation(Id id)const{
        std::lock_guard lock(mutex_);auto i=refs_.find(id);return i==refs_.end()?0:i->second.data->generation;
    }
    std::optional<std::vector<double>> read(Id id,Id generation,std::size_t first,std::size_t count)const{
        std::lock_guard lock(mutex_);auto i=refs_.find(id);if(i==refs_.end())return {};
        const auto& d=*i->second.data;const auto rows=d.xyz.size()/3;
        if(d.generation!=generation||first>rows||count>rows-first)return {};
        return std::vector<double>(d.xyz.begin()+3*first,d.xyz.begin()+3*(first+count));
    }
    Id patch(Id id,Id expected,std::size_t first,std::span<const double> xyz){
        if(!valid(xyz))return 0;
        std::lock_guard lock(mutex_);auto i=refs_.find(id);if(i==refs_.end()||!i->second.writable)return 0;
        auto& d=*i->second.data;const auto rows=d.xyz.size()/3;
        if(d.generation!=expected||first>rows||xyz.size()/3>rows-first)return 0;
        std::size_t lo=rows,hi=0;
        for(std::size_t k=0;k<xyz.size();k++){
            if(std::bit_cast<Id>(d.xyz[3*first+k])!=std::bit_cast<Id>(xyz[k])){
                lo=std::min(lo,first+k/3);hi=std::max(hi,first+k/3+1);
            }
        }
        if(!hi)return d.generation;
        if(d.generation==maxId)return 0;
        std::copy(xyz.begin(),xyz.end(),d.xyz.begin()+3*first);
        const auto version=++d.generation;
        d.log[version%d.log.size()]={version,lo,hi};return version;
    }
    std::optional<Delta> changes(Id id,Id since)const{
        std::lock_guard lock(mutex_);auto i=refs_.find(id);if(i==refs_.end())return {};
        const auto& d=*i->second.data;const auto rows=d.xyz.size()/3;
        if(since>d.generation)return {};
        if(!since||d.generation-since>d.log.size())return Delta{d.generation,true,0,rows};
        std::size_t lo=rows,hi=0;
        for(auto g=since+1;g<=d.generation;g++){
            const auto& seg=d.log[g%d.log.size()];
            if(seg.generation!=g)return Delta{d.generation,true,0,rows};
            lo=std::min(lo,seg.first);hi=std::max(hi,seg.end);
        }
        return Delta{d.generation,false,hi?lo:0,hi?hi-lo:0};
    }
};

// f64のworldを評価してから原点を引く。設計データや旧f64変換関数は変更しない。
// TwoSumで原点差の丸め残りも拾う。許容誤差は各軸の絶対値（worldと同じ単位）。
inline std::optional<std::vector<float>> preview(const afMatrix& world,afVec origin,
        std::span<const double> xyz,double tolerance){
    static_assert(std::numeric_limits<float>::is_iec559 && sizeof(float)==4);
    if(!affine::valid_matrix(world)||!affine::finite(origin)||!std::isfinite(tolerance)||
       tolerance<0||xyz.size()%3||xyz.size()>3*Store::maxPoints||std::fegetround()!=FE_TONEAREST)return {};
    std::vector<float> out;out.reserve(xyz.size());
    for(std::size_t i=0;i<xyz.size();i+=3){
        auto w=affine::point(world,{xyz[i],xyz[i+1],xyz[i+2]});if(!w)return {};
        for(std::size_t a=0;a<3;a++){
            const double left=(*w)[a],right=-origin[a],relative=left+right;
            if(std::abs(relative)>std::numeric_limits<float>::max())return {};
            const double z=relative-left;
            const double residual=(left-(relative-z))+(right-z);
            const float f=static_cast<float>(relative);
            const double e1=std::abs(relative-double(f)),e2=std::abs(residual);
            const double bound=(e1&&e2)?std::nextafter(e1+e2,std::numeric_limits<double>::infinity()):e1+e2;
            if(bound>tolerance)return {};
            out.push_back(f);
        }
    }
    return out;
}
} // namespace engine::scene::precision
