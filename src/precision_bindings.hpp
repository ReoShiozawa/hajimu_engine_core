// 引数の型検査と所有権の境界。スクリプトへはネイティブ領域を直接公開しない。
namespace pp=engine::scene::precision;
static bool point_integer(const Value& v,pp::Id& n){
    if(v.type!=VALUE_NUMBER||!std::isfinite(v.number)||v.number<0||v.number>9007199254740991.||std::floor(v.number)!=v.number)return false;
    n=static_cast<pp::Id>(v.number);return true;
}
static bool point_source(const Value& v,std::vector<double>& out){
    int n=affine_length(v);
    // 描画用 f32 ベクトルを設計データとして無意識に取り込まない。
    if(n<0||n%3||std::size_t(n)>3*pp::Store::maxPoints||
       (v.type==VALUE_NUMERIC_ARRAY && v.numeric_array.dtype!=NUMERIC_DTYPE_F64))return false;
    out.resize(std::size_t(n));for(int i=0;i<n;i++)if(!affine_component(v,i,out[i]))return false;
    return true;
}
static Value point_id(pp::Id id){return id?hajimu_number(double(id)):hajimu_null();}
enum class PointOp {create,share,close,revision,read,update,changes,display};
template<PointOp Op> static Value point_resource(int argc,Value* arg){
    constexpr int nargs[]={1,1,1,1,4,4,2,7};
    try{
        if(argc!=nargs[static_cast<unsigned>(Op)]||!arg)return hajimu_null();
        if constexpr(Op==PointOp::create){std::vector<double> p;if(!point_source(arg[0],p))return hajimu_null();return point_id(g_precision_points.create(std::move(p)));}
        pp::Id id;if(!point_integer(arg[0],id))return hajimu_null();
        if constexpr(Op==PointOp::share)return point_id(g_precision_points.share(id));
        if constexpr(Op==PointOp::close)return hajimu_bool(g_precision_points.close(id));
        if constexpr(Op==PointOp::revision)return point_id(g_precision_points.generation(id));
        if constexpr(Op==PointOp::read || Op==PointOp::update || Op==PointOp::changes || Op==PointOp::display){
            pp::Id gen;if(!point_integer(arg[1],gen))return hajimu_null();
            if constexpr(Op==PointOp::changes){
                auto d=g_precision_points.changes(id,gen);if(!d)return hajimu_null();
                double v[]={double(d->generation),d->full?1.:0.,double(d->first),double(d->count)};return affine_result(v,4);
            }else{
                pp::Id first;if(!point_integer(arg[2],first)||first>pp::Store::maxPoints)return hajimu_null();
                if constexpr(Op==PointOp::update){std::vector<double> xyz;if(!point_source(arg[3],xyz))return hajimu_null();
                    return point_id(g_precision_points.patch(id,gen,std::size_t(first),xyz));
                }else{
                    pp::Id count;if(!point_integer(arg[3],count)||count>pp::Store::maxPoints)return hajimu_null();
                    auto xyz=g_precision_points.read(id,gen,std::size_t(first),std::size_t(count));if(!xyz)return hajimu_null();
                    if constexpr(Op==PointOp::read)return affine_result(xyz->data(),(int)xyz->size());
                    else{
                        af::Matrix m;af::Vec origin;
                        if(!affine_array(arg[4],m)||!affine_array(arg[5],origin)||arg[6].type!=VALUE_NUMBER)return hajimu_null();
                        auto f=pp::preview(m,origin,*xyz,arg[6].number);if(!f)return hajimu_null();
                        auto n=f->size(),cap=std::max<std::size_t>(1,n);auto* raw=static_cast<float*>(std::malloc(cap*sizeof(float)));
                        if(!raw)return hajimu_null();if(n)std::memcpy(raw,f->data(),n*sizeof(float));
                        Value result{};result.type=VALUE_NUMERIC_ARRAY;result.numeric_array.dtype=NUMERIC_DTYPE_F32;
                        result.numeric_array.length=(int)n;result.numeric_array.capacity=(int)cap;result.numeric_array.data=raw;return result;
                    }
                }
            }
        }
        return hajimu_null();
    }catch(...){return hajimu_null();}
}
