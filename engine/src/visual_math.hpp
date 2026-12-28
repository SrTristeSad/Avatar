#pragma once
#include "avatar/character.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace avatar::visual {
struct vec2 {
    float x,y;
    constexpr vec2(float v=0):x(v),y(v){}
    constexpr vec2(float x,float y):x(x),y(y){}
    vec2 operator+(vec2 o)const{return {x+o.x,y+o.y};}
    vec2 operator-(vec2 o)const{return {x-o.x,y-o.y};}
    vec2 operator*(float t)const{return {x*t,y*t};}
    vec2 operator/(float t)const{return {x/t,y/t};}
    vec2 operator/(vec2 o)const{return {x/o.x,y/o.y};}
};
struct vec3 {
    float r,g,b;
    constexpr vec3(float v=0):r(v),g(v),b(v){}
    constexpr vec3(float r,float g,float b):r(r),g(g),b(b){}
    vec3 operator+(vec3 o) const {return {r+o.r,g+o.g,b+o.b};}
    vec3 operator-(vec3 o) const {return {r-o.r,g-o.g,b-o.b};}
    vec3 operator*(float t) const {return {r*t,g*t,b*t};}
    vec3 operator*(vec3 o)const{return {r*o.r,g*o.g,b*o.b};}
};
using V=vec3;
constexpr V white{1,1,1},cyan{0,1,1},grey{.502f,.502f,.502f};
inline V from(Pixel p){return {p.r/255.f,p.g/255.f,p.b/255.f};}
inline V rgb(int r,int g,int b){return {r/255.f,g/255.f,b/255.f};}
inline float dot(V a,V b){return a.r*b.r+a.g*b.g+a.b*b.b;}
inline float dot(vec2 a,vec2 b){return a.x*b.x+a.y*b.y;}
inline float length(V v){return std::sqrt(dot(v,v));}
inline float length(vec2 v){return std::sqrt(dot(v,v));}
inline float distance(V a,V b){return length(a-b);}
inline float sum(V a){return a.r+a.g+a.b;}
inline float maxc(V a){return std::max({a.r,a.g,a.b});}
inline float minc(V a){return std::min({a.r,a.g,a.b});}
inline float sat(float v){return std::clamp(v,0.f,1.f);}
inline float smooth(float a,float b,float v){float t=sat((v-a)/(b-a));return t*t*(3-2*t);}
inline float smoothstep(float a,float b,float v){return smooth(a,b,v);}
inline V mix(V a,V b,float t){return a+(b-a)*t;}
inline float mix(float a,float b,float t){return a+(b-a)*t;}
inline float max(float a,float b){return std::max(a,b);}
inline float min(float a,float b){return std::min(a,b);}
inline float abs(float x){return std::abs(x);}
inline vec2 abs(vec2 x){return {std::abs(x.x),std::abs(x.y)};}
inline float fract(float x){return x-std::floor(x);}
inline float step(float edge,float x){return x>=edge?1.f:0.f;}
inline std::uint8_t byte(float x){return static_cast<std::uint8_t>(std::lround(sat(x)*255.f));}
inline Pixel to(V v,std::uint8_t alpha){return {byte(v.r),byte(v.g),byte(v.b),alpha};}
inline V clampColor(V v){return {sat(v.r),sat(v.g),sat(v.b)};}
inline float finite(float n,float lo,float hi){if(!std::isfinite(n))throw std::invalid_argument("non-finite effect setting");return std::clamp(n,lo,hi);}
inline bool isHair(Category cat){return cat==Category::BackHair||cat==Category::FrontHair||cat==Category::CompleteHair;}
inline bool isCloth(Category cat){return cat==Category::Outfit||cat==Category::Upper||cat==Category::Lower;}
inline bool isFoot(Category cat){return cat==Category::Socks||cat==Category::Shoes;}
V irisPattern(vec2 p,V base,int style,float eyePupil,float eyeShine);
V irisAt(vec2 uv,Mode mode,int ordinal,const Palette& palette,const EyeSettings& eyes);
VisualContext normalized(VisualContext opts);
struct Prepared {
    VisualContext options;
    vec2 direction;
    float z;
    vec2 center,half;
    vec2 partCenter,partHalf;
    bool full;
    bool finishEnabled;
    vec2 smallShift,largeShift,seamShift,projectedShift,rimShift;
};
Prepared prepare(Mode mode,Category category,const Image& source,VisualContext opts);
V finishColor(V q,V c,float material,vec2 uv,const Image& source,Category cat,
              const Palette& palette,V primary,const Prepared& prepared);
}
