#include <engine/scene/affine.hpp>
#include <cstdlib>
namespace af=engine::scene::affine;
static int affine_length(const Value& v) {
    if(v.type==VALUE_ARRAY && (!v.array.length||v.array.elements))return v.array.length;
    if(v.type==VALUE_NUMERIC_ARRAY && (!v.numeric_array.length||v.numeric_array.data))return v.numeric_array.length;
    return -1;
}
static bool affine_component(const Value& v,int i,double& x) {
    if(v.type==VALUE_ARRAY){if(v.array.elements[i].type!=VALUE_NUMBER)return false;x=v.array.elements[i].number;}
    else switch(v.numeric_array.dtype){
        case NUMERIC_DTYPE_F64:x=static_cast<const double*>(v.numeric_array.data)[i];break;
        case NUMERIC_DTYPE_F32:x=static_cast<const float*>(v.numeric_array.data)[i];break;
        case NUMERIC_DTYPE_I32:x=static_cast<const int32_t*>(v.numeric_array.data)[i];break;
        case NUMERIC_DTYPE_I64:{
            auto n=static_cast<const int64_t*>(v.numeric_array.data)[i];
            if(n>9007199254740991LL||n<-9007199254740991LL)return false;x=static_cast<double>(n);break;}
        default:return false;
    }
    return std::isfinite(x)&&std::abs(x)<=1e100;
}
template<size_t N> static bool affine_array(const Value& v,std::array<double,N>& out) {
    if(affine_length(v)!=static_cast<int>(N))return false;
    for(size_t i=0;i<N;++i)if(!affine_component(v,(int)i,out[i]))return false;
    return true;
}
static Value affine_result(const double* x,int n) {
    int cap=n?n:1;
    auto* data=static_cast<double*>(malloc((size_t)cap*sizeof(double)));
    if(!data)return hajimu_null();
    if(n)memcpy(data,x,(size_t)n*sizeof(double));
    Value v{};v.type=VALUE_NUMERIC_ARRAY;v.numeric_array.dtype=NUMERIC_DTYPE_F64;
    v.numeric_array.length=n;v.numeric_array.capacity=cap;v.numeric_array.data=data;return v;
}
template<size_t N> static Value affine_result(const std::optional<std::array<double,N>>& result) {
    return result?affine_result(result->data(),(int)N):hajimu_null();
}
static Value fn_affine_trs(int argc,Value* a) {
    af::Vec p,s;af::Quaternion q;
    if(argc!=3||!affine_array(a[0],p)||!affine_array(a[1],q)||!affine_array(a[2],s))return hajimu_null();
    return affine_result(af::trs(p,q,s));
}
static Value fn_affine_compose(int argc,Value* a) {
    af::Matrix m,n;if(argc!=2||!affine_array(a[0],m)||!affine_array(a[1],n))return hajimu_null();
    return affine_result(af::compose(m,n));
}
static Value fn_affine_inverse(int argc,Value* a) {
    af::Matrix m;if(argc!=1||!affine_array(a[0],m))return hajimu_null();return affine_result(af::inverse(m));
}
static Value affine_transform(int argc,Value* a,int mode) {
    af::Matrix m;af::Vec p;
    if(argc!=2||!affine_array(a[0],m)||!affine_array(a[1],p))return hajimu_null();
    return affine_result(mode==2?af::normal(m,p):af::point(m,p,mode==1));
}
static Value fn_affine_point(int argc,Value* a){return affine_transform(argc,a,0);}
static Value fn_affine_direction(int argc,Value* a){return affine_transform(argc,a,1);}
static Value fn_affine_normal(int argc,Value* a){return affine_transform(argc,a,2);}
static Value fn_quat_axis(int argc,Value* a) {
    af::Vec axis;if(argc!=2||!affine_array(a[0],axis)||a[1].type!=VALUE_NUMBER)return hajimu_null();
    return affine_result(af::rotation_axis(axis,a[1].number));
}
static Value fn_quat_compose(int argc,Value* a) {
    af::Quaternion q,r;
    if(argc!=2||!affine_array(a[0],q)||!affine_array(a[1],r))return hajimu_null();
    return affine_result(af::multiply_rotation(q,r));
}
static Value fn_quat_interpolate(int argc,Value* a) {
    af::Quaternion q,r;
    if(argc!=3||!affine_array(a[0],q)||!affine_array(a[1],r)||a[2].type!=VALUE_NUMBER)return hajimu_null();
    return affine_result(af::interpolate(q,r,a[2].number));
}
static Value fn_affine_basis(int argc,Value* a) {
    if(argc!=3||a[0].type!=VALUE_NUMBER||a[1].type!=VALUE_NUMBER||a[2].type!=VALUE_NUMBER||
        (a[0].number!=1&&a[0].number!=2)||(a[1].number!=1&&a[1].number!=2))return hajimu_null();
    return affine_result(af::basis((int)a[0].number,(int)a[1].number,a[2].number));
}
static Value fn_affine_hierarchy(int argc,Value* a) {
    if(argc!=2)return hajimu_null();
    int n=affine_length(a[0]);if(n<0||n>4096||affine_length(a[1])!=n*16)return hajimu_null();
    try {
        std::vector<int32_t> parents((size_t)n);std::vector<af::Matrix> matrices((size_t)n);
        for(int i=0;i<n;++i){
            double p;if(!affine_component(a[0],i,p)||!(p>=-1&&p<n)||std::floor(p)!=p)return hajimu_null();
            parents[i]=(int32_t)p;
            for(int k=0;k<16;++k)if(!affine_component(a[1],16*i+k,matrices[i][k]))return hajimu_null();
        }
        auto out=af::hierarchy(parents,matrices);if(!out)return hajimu_null();
        std::vector<double> flat;flat.reserve((size_t)n*16);
        for(const auto& m:*out)flat.insert(flat.end(),m.begin(),m.end());
        return affine_result(flat.data(),(int)flat.size());
    } catch(...) {return hajimu_null();}
}
static Value fn_affine_points(int argc,Value* a) {
    af::Matrix m;if(argc!=2||!affine_array(a[0],m)||!af::valid_matrix(m))return hajimu_null();
    int n=affine_length(a[1]);if(n<0||n%3||n>3000000)return hajimu_null();
    try{
        std::vector<double> out((size_t)n);
        for(int i=0;i<n;i+=3) {
            af::Vec v;for(int j=0;j<3;++j)if(!affine_component(a[1],i+j,v[j]))return hajimu_null();
            auto p=af::point(m,v);if(!p)return hajimu_null();
            std::copy(p->begin(),p->end(),out.begin()+i);
        }
        return affine_result(out.data(),n);
    }catch(...){return hajimu_null();}
}
