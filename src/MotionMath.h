#pragma once
// Vector/rotation residual convention adapted from Daniel Holden, Motion-Matching
// spring.h (MIT). See THIRD_PARTY_NOTICES.md. No animation data or runtime dependency.
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace wof::motion {
constexpr double lnHalf=1.678346990016661; // (1+k)*exp(-k) == 0.5 for zero starting velocity
struct V {
    double x=0,y=0,z=0;
    V operator+(V b)const{return {x+b.x,y+b.y,z+b.z};}
    V operator-(V b)const{return {x-b.x,y-b.y,z-b.z};}
    V operator*(double a)const{return {x*a,y*a,z*a};}
    V cross(V b)const{return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};}
    double dot(V b)const{return x*b.x+y*b.y+z*b.z;}
    double length()const{return std::sqrt(dot(*this));}
    bool ok()const{return std::isfinite(dot(*this));}
    V cap(double bound)const{
        double n=length();
        if(!(std::isfinite(n)&&std::isfinite(bound)&&bound>0))return {};
        return n>bound?*this*(bound/n):*this;
    }
};
struct Q {
    V v{};double w=1;
    Q inverse()const{return {v*(-1.),w};} // unit rotations only
    Q operator*(Q b)const{return {v*b.w+b.v*w+v.cross(b.v),w*b.w-v.dot(b.v)};}
    V rotate(V a)const{return a+v.cross(a*w+v.cross(a))*2;}
    bool valid()const{const double n=w*w+v.dot(v);return n>.25&&n<4;}
    Q shortest()const{
        if(!valid())return {};
        // q and -q encode the same orientation. Deterministic tie at pi.
        const bool neg=w<0||(w==0&&(v.x<0||(v.x==0&&(v.y<0||(v.y==0&&v.z<0)))));
        double f=(neg?-1.:1.)/std::sqrt(w*w+v.dot(v));
        return {v*f,w*f};
    }
    V log()const{
        Q q=shortest();double n=q.v.length();
        return q.v*(n>1e-9?2*std::atan2(n,q.w)/n:2.);
    }
    static Q exp(V a){
        double h=.5*a.length();
        return std::isfinite(h)?Q{a*(h>1e-9?.5*std::sin(h)/h:.5),std::cos(h)}:Q{};
    }
};
// Left Jacobian converts rotation-vector rate to angular velocity (in the
// parent basis). The inverse is used only for shortest arcs of length <= pi.
inline V tangent(V r,V v,bool inverse){
    double a=r.length(),b=a*a;
    if(a<1e-5)return v+r.cross(v)*(inverse?-.5:.5)+r.cross(r.cross(v))*(inverse?1./12:1./6);
    if(inverse)return v-r.cross(v)*.5+r.cross(r.cross(v))*((1-.5*a/std::tan(.5*a))/b);
    return v+r.cross(v)*((1-std::cos(a))/b)+r.cross(r.cross(v))*((a-std::sin(a))/(b*a));
}
inline bool clockOK(double dt){return dt>0&&dt<=.12;}
inline double rate(double half){return lnHalf/std::clamp(std::isfinite(half)?half:.060,.005,1.);}
template<class T> inline void decay(T& displacement,T& velocity,double half,double dt){
    const double k=rate(half),e=std::exp(-k*dt);
    const T initial=velocity+displacement*k;
    displacement=(displacement+initial*dt)*e;
    velocity=(velocity-initial*(dt*k))*e;
}
// Match an incoming and outgoing zero layer velocity to a moving unit
// ramp, using two critically damped residuals. End windows are part of
// this ONE clock, not a second low-pass filter applied to the graph.
inline double layer(double t,double span,double halfIn,double halfOut){
    if(!(span>0&&std::isfinite(span)&&std::isfinite(t)))return 0;
    t=std::clamp(t,0.,1.);
    double a=0,b=0,va=-1/span,vb=1/span;
    decay(a,va,halfIn,span*t);decay(b,vb,halfOut,span*(1-t));
    return std::clamp(t+a*(1-t)*(1-t)+b*t*t,0.,1.);
}
// Integral of a velocity trapezoid with smoothstep shoulders. Unit area,
// zero slope at endpoints. Redistributes the peak on the same layer clock.
inline double transfer(double t,double a,double b){
    auto shoulder=[](double x,double w){const double u=x/w;return w*u*u*u*(1-.5*u);};
    const double norm=1-.5*(a+b);
    return t<a?shoulder(t,a)/norm:t>1-b?1-shoulder(1-t,b)/norm:(t-.5*a)/norm;
}
inline double envelope(double t,double span,double in,double out,double strength,bool rise){
    const auto base=layer(t,span,in,out);
    if(!(strength>0&&std::isfinite(t)&&span>0))return base;
    const double ramp=transfer(std::clamp(t,0.,1.),rise?.085:.075,rise?.065:.05);
    return std::lerp(base,ramp,std::min(1.,strength*.50));
}
// A position cap without a corresponding velocity constraint stores an
// outward impulse which resurfaces at the next interrupt. Keep tangents.
inline void bound(V& x,V& v,double limit){
    const double length=x.length();
    if(!(limit>0&&std::isfinite(length))){x=v={};return;}
    if(length>=limit){
        const V normal=x*(1/length);
        x=normal*limit;
        v=v-normal*std::max(0.,v.dot(normal));
    }
}
struct Pose {
    V pos{},vel{};Q rot{};V omega{};
    bool ok()const{return pos.ok()&&vel.ok()&&rot.valid()&&omega.ok();}
};
struct Inertializer {
    Pose last{},source{},destination{};
    V dx{},dv{},dr{},dw{};
    double maxDistance=3.,maxAngle=.12;
    bool live=false;
    void reset(){live=false;dx=dv=dr=dw={};last=source=destination={};}
    Pose advance(Pose raw,bool transition,double dt,double posHalf,double rotHalf){
        if(!raw.ok()||!clockOK(dt)||!std::isfinite(posHalf)||!std::isfinite(rotHalf)){
            reset();return raw.ok()?raw:Pose{};
        }
        raw.rot=raw.rot.shortest();
        if(!live){live=true;return last=raw;}
        if(transition){
            // Match the last displayed output even if its offset has not yet
            // decayed. Replace the old residual, do not stack another one.
            source=last;destination=raw;
            dx=source.pos-raw.pos;
            dv=(source.vel-raw.vel).cap(120);
            dr=(source.rot*raw.rot.inverse()).log();
            const V arc=dr.cap(maxAngle);
            dw=tangent(arc,source.omega-Q::exp(arc).rotate(raw.omega),true).cap(12);
        }else{
            decay(dx,dv,posHalf,dt);decay(dr,dw,rotHalf,dt);
        }
        bound(dx,dv,maxDistance);bound(dr,dw,maxAngle);
        const auto q=Q::exp(dr);
        last={raw.pos+dx,raw.vel+dv,(q*raw.rot).shortest(),tangent(dr,dw,false)+q.rotate(raw.omega)};
        if(!last.ok()){reset();return raw;}
        return last;
    }
};
}
