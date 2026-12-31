/** CADの配置・交換用の倍精度affine計算。描画のfloat型を変更しない。 */
#pragma once
#include <array>
#include <cmath>
#include <span>
#include <vector>
#include <cstdint>
#include <algorithm>
#include <limits>
#include <numbers>

#include <optional>
namespace engine::scene::affine {
using Vec = std::array<double,3>;
using Quaternion = std::array<double,4>; // x,y,z,w
using Matrix = std::array<double,16>;    // column-major, homogeneous affine
template<size_t N> inline bool finite(const std::array<double,N>& a) {
    for(double x:a)if(!std::isfinite(x)||std::abs(x)>1e100)return false;
    return true;
}
inline constexpr Matrix identity={1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
inline bool valid_matrix(const Matrix& m) {
    return finite(m) && m[3]==0 && m[7]==0 && m[11]==0 && m[15]==1;
}
inline std::optional<Quaternion> normal_quat(Quaternion q) {
    if(!finite(q))return std::nullopt;
    double norm=std::hypot(std::hypot(q[0],q[1]),std::hypot(q[2],q[3]));
    if(!(norm>1e-100))return std::nullopt;
    for(auto& v:q)v/=norm;return q;
}
inline std::optional<Quaternion> rotation_axis(Vec axis,double degrees) {
    double norm=std::hypot(axis[0],axis[1],axis[2]);
    if(!finite(axis)||!std::isfinite(degrees)||norm<=1e-100)return std::nullopt;
    double half=std::remainder(degrees,720.)*std::numbers::pi/360.;
    double s=std::sin(half);
    return Quaternion{axis[0]/norm*s,axis[1]/norm*s,axis[2]/norm*s,std::cos(half)};
}
inline std::optional<Quaternion> multiply_rotation(Quaternion a,Quaternion b) {
    auto x=normal_quat(a),y=normal_quat(b);if(!x||!y)return std::nullopt;
    a=*x;b=*y;
    return normal_quat({a[3]*b[0]+a[0]*b[3]+a[1]*b[2]-a[2]*b[1],
                        a[3]*b[1]-a[0]*b[2]+a[1]*b[3]+a[2]*b[0],
                        a[3]*b[2]+a[0]*b[1]-a[1]*b[0]+a[2]*b[3],
                        a[3]*b[3]-a[0]*b[0]-a[1]*b[1]-a[2]*b[2]});
}
inline std::optional<Quaternion> interpolate(Quaternion a,Quaternion b,double t) {
    auto x=normal_quat(a),y=normal_quat(b);if(!x||!y||!(t>=0&&t<=1))return std::nullopt;
    a=*x;b=*y;double cos_theta=0;for(int k=0;k<4;++k)cos_theta+=a[k]*b[k];
    // antipodal q/-q represent the same orientation; always take the short arc.
    if(cos_theta<0){cos_theta=-cos_theta;for(auto& v:b)v=-v;}
    double wa=1-t,wb=t;
    if(cos_theta<.999999) {
        double theta=std::acos(std::clamp(cos_theta,0.,1.)),denom=std::sin(theta);
        wa=std::sin((1-t)*theta)/denom;wb=std::sin(t*theta)/denom;
    }
    Quaternion q;for(int k=0;k<4;++k)q[k]=a[k]*wa+b[k]*wb;return normal_quat(q);
}
inline std::optional<Matrix> trs(Vec p,Quaternion q,Vec s) {
    auto rotation=normal_quat(q);if(!rotation||!finite(p)||!finite(s))return std::nullopt;
    for(double x:s)if(std::abs(x)<1e-100)return std::nullopt;
    auto [x,y,z,w]=*rotation;
    Matrix m={ (1-2*(y*y+z*z))*s[0],2*(x*y+w*z)*s[0],2*(x*z-w*y)*s[0],0,
               2*(x*y-w*z)*s[1],(1-2*(x*x+z*z))*s[1],2*(y*z+w*x)*s[1],0,
               2*(x*z+w*y)*s[2],2*(y*z-w*x)*s[2],(1-2*(x*x+y*y))*s[2],0,
               p[0],p[1],p[2],1};
    return valid_matrix(m)?std::optional<Matrix>(m):std::nullopt;
}
inline std::optional<Matrix> compose(const Matrix& a,const Matrix& b) {
    if(!valid_matrix(a)||!valid_matrix(b))return std::nullopt;
    Matrix m=identity;
    for(int col=0;col<4;++col)for(int row=0;row<3;++row) {
        double sum=col==3?a[12+row]:0.;
        for(int k=0;k<3;++k)sum=std::fma(a[k*4+row],b[col*4+k],sum);
        m[col*4+row]=sum;
    }
    return valid_matrix(m)?std::optional<Matrix>(m):std::nullopt;
}
inline std::optional<Matrix> inverse(const Matrix& m) {
    if(!valid_matrix(m))return std::nullopt;
    // Scale the linear block before computing cofactors to avoid overflow,
    // and refuse matrices whose normalized inverse would be ill-conditioned.
    double scale=0;
    for(int c=0;c<3;++c)for(int r=0;r<3;++r)scale=std::max(scale,std::abs(m[c*4+r]));
    if(!(scale>1e-100))return std::nullopt;
    double a[3][6]{};
    for(int r=0;r<3;++r){for(int c=0;c<3;++c)a[r][c]=m[c*4+r]/scale;a[r][r+3]=1;}
    for(int c=0;c<3;++c) {
        int pivot=c;for(int r=c+1;r<3;++r)if(std::abs(a[r][c])>std::abs(a[pivot][c]))pivot=r;
        if(std::abs(a[pivot][c])<1e-12)return std::nullopt;
        for(int k=0;k<6;++k)std::swap(a[pivot][k],a[c][k]);
        double p=a[c][c];for(int k=0;k<6;++k)a[c][k]/=p;
        for(int r=0;r<3;++r)if(r!=c){double d=a[r][c];for(int k=0;k<6;++k)a[r][k]-=d*a[c][k];}
    }
    Matrix result=identity;
    for(int r=0;r<3;++r) {
        for(int c=0;c<3;++c)result[c*4+r]=a[r][c+3]/scale;
        result[12+r]=-(result[r]*m[12]+result[4+r]*m[13]+result[8+r]*m[14]);
    }
    return valid_matrix(result)?std::optional<Matrix>(result):std::nullopt;
}
inline std::optional<Vec> point(const Matrix& m,Vec p,bool direction=false) {
    if(!valid_matrix(m)||!finite(p))return std::nullopt;
    Vec v;
    for(int r=0;r<3;++r)v[r]=std::fma(m[r],p[0],std::fma(m[4+r],p[1],std::fma(m[8+r],p[2],direction?0.:m[12+r])));
    return finite(v)?std::optional<Vec>(v):std::nullopt;
}
inline std::optional<Vec> normal(const Matrix& m,Vec n) {
    auto inv=inverse(m);if(!inv||!finite(n))return std::nullopt;
    Vec v;
    for(int r=0;r<3;++r)v[r]=(*inv)[r*4]*n[0]+(*inv)[r*4+1]*n[1]+(*inv)[r*4+2]*n[2];
    double l=std::hypot(v[0],v[1],v[2]);if(!(l>0)||!std::isfinite(l))return std::nullopt;
    for(auto& k:v)k/=l;return v;
}
inline std::optional<Matrix> basis(int from,int to,double scale) {
    if((from!=1&&from!=2)||(to!=1&&to!=2)||!(scale>=1e-12&&scale<=1e12))return std::nullopt;
    Quaternion q{0,0,0,1};
    if(from!=to)q=*rotation_axis({1,0,0},from==2?-90.:90.);
    return trs({0,0,0},q,{scale,scale,scale});
}
/* Batch hierarchy in arbitrary input order. Every parent is an index or -1.
 * No recursion and no partially published result on error. */
inline std::optional<std::vector<Matrix>> hierarchy(std::span<const int32_t> parent,std::span<const Matrix> local) {
    const size_t n=parent.size();if(n!=local.size()||n>4096)return std::nullopt;
    for(size_t i=0;i<n;++i)if(parent[i]<-1||parent[i]>=static_cast<int>(n)||!valid_matrix(local[i]))return std::nullopt;
    std::vector<Matrix> world(n);std::vector<uint8_t> state(n);std::vector<size_t> stack;stack.reserve(n);
    for(size_t i=0;i<n;++i) {
        int cur=static_cast<int>(i);
        while(cur>=0&&state[cur]==0){state[cur]=1;stack.push_back((size_t)cur);cur=parent[cur];}
        if(cur>=0&&state[cur]==1)return std::nullopt;
        while(!stack.empty()){
            size_t k=stack.back();stack.pop_back();auto p=parent[k];
            if(p<0)world[k]=local[k];
            else {auto m=compose(world[p],local[k]);if(!m)return std::nullopt;world[k]=*m;}
            state[k]=2;
        }
    }
    return world;
}
}
