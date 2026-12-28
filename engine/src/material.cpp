#include "avatar/character.hpp"

#include <algorithm>
#include <cmath>

namespace avatar {
namespace {
struct V {
    float r,g,b;
    V operator+(V o) const {return {r+o.r,g+o.g,b+o.b};}
    V operator-(V o) const {return {r-o.r,g-o.g,b-o.b};}
    V operator*(float t) const {return {r*t,g*t,b*t};}
};
constexpr V white{1,1,1}, cyan{0,1,1}, grey{.502f,.502f,.502f};
V from(Pixel p){return {p.r/255.f,p.g/255.f,p.b/255.f};}
V rgb(int r,int g,int b){return {r/255.f,g/255.f,b/255.f};}
float dot(V a,V b){return a.r*b.r+a.g*b.g+a.b*b.b;}
float length(V v){return std::sqrt(dot(v,v));}
float distance(V a,V b){return length(a-b);}
float sum(V a){return a.r+a.g+a.b;}
float maxc(V a){return std::max({a.r,a.g,a.b});}
float minc(V a){return std::min({a.r,a.g,a.b});}
float sat(float v){return std::clamp(v,0.f,1.f);}
float smooth(float a,float b,float v){float t=sat((v-a)/(b-a));return t*t*(3-2*t);}
V mix(V a,V b,float t){return a+(b-a)*t;}
std::uint8_t byte(float x){return static_cast<std::uint8_t>(std::lround(sat(x)*255.f));}
Pixel to(V v,std::uint8_t alpha){return {byte(v.r),byte(v.g),byte(v.b),alpha};}
float colorMask(V c,V k){return 1-smooth(.015f,.16f,distance(c,k));}
float coverage(V c,V k){
    V ink=rgb(46,0,6),d=k-ink;
    float w=sat(dot(c-ink,d)/std::max(dot(d,d),.001f));
    return w*(1-smooth(.055f,.19f,distance(c,ink+d*w)));
}
V change(V q,V c,V k,V t){return q+(t-k)*std::max(colorMask(c,k),coverage(c,k));}
void candidate(V c,V key,V target,V ink,float& best,V& q,float& material){
    V d=key-ink;
    float w=sat(dot(c-ink,d)/std::max(dot(d,d),.001f));
    float err=distance(c,ink+d*w);
    if(err>.115f||w<.025f||err>=best)return;
    best=err;q=mix(ink,target,w);material=w;
}
bool isHair(Category cat){return cat==Category::BackHair||cat==Category::FrontHair||cat==Category::CompleteHair;}
bool isCloth(Category cat){return cat==Category::Outfit||cat==Category::Upper||cat==Category::Lower;}
bool isFoot(Category cat){return cat==Category::Socks||cat==Category::Shoes;}
}
MaterialImage recolor(const Image& input,Mode mode,Category cat,int ordinal,const Palette& p){
    const bool full=mode==Mode::WholeBody;
    const bool hair=isHair(cat),cloth=isCloth(cat),foot=isFoot(cat),accessory=cat==Category::Accessory;
    const bool fold=full&&cat==Category::Lower&&ordinal<=2;
    const bool paired=full&&cat==Category::Shoes&&ordinal==3;
    const auto& colors=full&&cat==Category::Upper?p.upper:
                       full&&cat==Category::Lower?p.lower:
                       full&&foot?p.shoe:p.outfit;
    V primary=from(accessory?p.accessory:colors.primary);
    V secondary=from(paired?p.shoeDetail:accessory?p.accessory:colors.secondary);
    V third=from(accessory?p.accessory:colors.third);
    V ink=full?(hair?rgb(97,67,106):V{0,0,0}):
                    hair?rgb(95,67,107):cloth?rgb(99,29,46):rgb(46,0,6);
    MaterialImage out{input,std::vector<std::uint8_t>(input.pixels().size())};
    for(std::size_t i=0;i<input.pixels().size();++i){
        auto pixel=input.pixels()[i];
        if(!pixel.a)continue;
        V c=from(pixel),q=c;
        float material=0,best=1;
        if(full&&cloth){
            bool red=c.r>.10f&&c.g<c.r*.16f&&c.b<c.r*.16f;
            bool metal=!fold&&maxc(c)-minc(c)<.045f&&c.r>.20f&&c.r<.94f;
            if(red||metal)continue;
        }
        if(cat==Category::Body){
            if(full&&maxc(c)-minc(c)<.045f){
                material=sum(c)/3;q=from(p.skin)*material;
            }else candidate(c,white,from(p.skin),ink,best,q,material);
        }else if(hair){
            candidate(c,{1,0,0},from(p.hair),ink,best,q,material);
            candidate(c,{1,.502f,0},from(p.accessory),ink,best,q,material);
            if(full){
                candidate(c,rgb(255,202,235),from(p.hairExtra),ink,best,q,material);
                candidate(c,rgb(202,248,255),from(p.hairExtra2),ink,best,q,material);
            }
        }else if(cloth||foot||accessory){
            candidate(c,{1,1,0},primary,ink,best,q,material);
            candidate(c,{1,0,1},secondary,ink,best,q,material);
            candidate(c,cyan,third,ink,best,q,material);
            if(!full)candidate(c,{1,.502f,0},from(p.accessory),ink,best,q,material);
            if(foot)candidate(c,rgb(255,43,254),from(p.shoeDetail),ink,best,q,material);
            else if(full){
                if(fold&&distance(c,rgb(149,149,149))<.055f)
                    candidate(c,rgb(149,149,149),mix(primary,white,.27f),ink,best,q,material);
                if(distance(c,white)<.05f)candidate(c,white,from(p.clothWhite),ink,best,q,material);
            }
            // Same CMY mixture reconstruction as the original shader.
            V v=c-ink;
            float total=sum(v)/std::max(2-sum(ink),.1f);
            V m=c-ink*(1-total);
            V w{(m.r+m.g-m.b)*.5f,(m.r+m.b-m.g)*.5f,(m.g+m.b-m.r)*.5f};
            if(minc(w)>-.018f&&total>.035f&&total<1.04f){
                w={std::max(0.f,w.r),std::max(0.f,w.g),std::max(0.f,w.b)};
                float n=sum(w);
                if(n>1)w=w*(1/n);
                n=sum(w);
                V reconstructed=ink*(1-std::min(n,1.f))+V{w.r+w.g,w.r+w.b,w.g+w.b};
                if(distance(c,reconstructed)+.012f<best&&maxc(w)<n-.018f){
                    material=std::min(n,1.f);
                    q=ink*(1-material)+primary*w.r+secondary*w.g+third*w.b;
                }
            }
        }else if(cat==Category::Eyes){
            q=change(q,c,grey,white);
            q=change(q,c,cyan,from(p.iris));
        }else if(cat==Category::Brows){
            V brow=from(p.linkBrows?p.hair:p.brow);
            q=change(q,c,{0,0,1},brow);
            q=change(q,c,white,brow);
        }else if(cat==Category::Mouth){
            q=change(q,c,grey,white);
        }
        if(!full){
            float d=std::min({distance(c,rgb(46,0,6)),distance(c,rgb(95,67,107)),distance(c,rgb(99,29,46))});
            q=mix(q,c,1-smooth(.005f,.025f,d));
        }
        out.image.data()[i]=to(q,pixel.a);
        out.editableMask[i]=byte(smooth(.10f,.85f,material));
    }
    return out;
}
}
