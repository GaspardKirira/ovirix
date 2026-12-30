#pragma once
#include <array>
#include <cmath>

namespace ovirix {
struct Vec2 { float x=0, y=0; };
struct Vec3 {
    double x=0, y=0, z=0;
    Vec3 operator+(Vec3 b) const { return {x+b.x,y+b.y,z+b.z}; }
    Vec3 operator-(Vec3 b) const { return {x-b.x,y-b.y,z-b.z}; }
    Vec3 operator*(double s) const { return {x*s,y*s,z*s}; }
};
inline double dot(Vec3 a, Vec3 b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
inline Vec3 cross(Vec3 a,Vec3 b) { return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
inline Vec3 normalized(Vec3 v) { double n=std::sqrt(dot(v,v)); return n>1e-7F ? v*(1/n) : Vec3{}; }
struct Mat4 {
    std::array<float,16> v{}; // Column-major, column vectors, right-handed.
    static Mat4 identity() { Mat4 m; m.v[0]=m.v[5]=m.v[10]=m.v[15]=1; return m; }
};
inline Mat4 operator*(const Mat4& a,const Mat4& b) {
    Mat4 r;
    for(int c=0;c<4;++c) for(int row=0;row<4;++row)
        for(int k=0;k<4;++k) r.v[c*4+row]+=a.v[k*4+row]*b.v[c*4+k];
    return r;
}
inline Mat4 translation(Vec3 p) { auto r=Mat4::identity(); r.v[12]=p.x;r.v[13]=p.y;r.v[14]=p.z;return r; }
inline Mat4 perspective(float fov,float aspect,float near,float far) {
    Mat4 r;float f=1/std::tan(fov/2);r.v[0]=f/aspect;r.v[5]=f;
    r.v[10]=(far+near)/(near-far);r.v[11]=-1;r.v[14]=2*far*near/(near-far);return r;
}
inline Mat4 look_at(Vec3 eye,Vec3 target,Vec3 up={0,1,0}) {
    Vec3 f=normalized(target-eye),s=normalized(cross(f,up)),u=cross(s,f);
    auto r=Mat4::identity();r.v[0]=s.x;r.v[4]=s.y;r.v[8]=s.z;
    r.v[1]=u.x;r.v[5]=u.y;r.v[9]=u.z;r.v[2]=-f.x;r.v[6]=-f.y;r.v[10]=-f.z;
    r.v[12]=-dot(s,eye);r.v[13]=-dot(u,eye);r.v[14]=dot(f,eye);return r;
}
inline bool aabb_visible(const Mat4& m,Vec3 low,Vec3 high){
    for(int axis=0;axis<3;++axis)for(float sign:{-1.0F,1.0F}){
        float a=m.v[3]+sign*m.v[axis],b=m.v[7]+sign*m.v[4+axis],c=m.v[11]+sign*m.v[8+axis],d=m.v[15]+sign*m.v[12+axis];
        Vec3 p{a>=0?high.x:low.x,b>=0?high.y:low.y,c>=0?high.z:low.z};
        if(a*p.x+b*p.y+c*p.z+d<0)return false;
    }
    return true;
}
} // namespace ovirix
