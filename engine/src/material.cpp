#include "avatar/character.hpp"
#include "visual_math.hpp"
#include "parallel_rows.hpp"
#include "sampling.hpp"
#include <optional>

#include <algorithm>
#include <cmath>

namespace avatar {
namespace {
using namespace visual;
float colorMask(V c,V k){return 1-smooth(.015f,.16f,distance(c,k));}
float coverage(V c,V k){
    V ink=rgb(46,0,6),d=k-ink;
    float w=sat(dot(c-ink,d)/std::max(dot(d,d),.001f));
    return w*(1-smooth(.055f,.19f,distance(c,ink+d*w)));
}
V change(V q,V c,V k,V t){return clampColor(q+(t-k)*std::max(colorMask(c,k),coverage(c,k)));}
void candidate(V c,V key,V target,V ink,float& best,V& q,float& material){
    V d=key-ink;
    float w=sat(dot(c-ink,d)/std::max(dot(d,d),.001f));
    float err=distance(c,ink+d*w);
    if(err>.115f||w<.025f||err>=best)return;
    best=err;q=mix(ink,target,w);material=w;
}
}
static MaterialImage recolorInternal(const Image& input,Rect region,Mode mode,Category cat,int ordinal,const Palette& p,const VisualContext* visualContext,bool mask,unsigned workers,int width,int height){
    if(width<1||height<1||width>input.width()||height>input.height()||region.empty()||region.x0<0||region.y0<0||region.x1>width||region.y1>height)throw std::out_of_range("invalid recolor region");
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
    MaterialImage out{Image(region.width(),region.height()),mask?std::vector<std::uint8_t>(static_cast<std::size_t>(region.width())*region.height()):std::vector<std::uint8_t>{}};
    std::optional<Prepared> visual;
    if(visualContext)visual=prepare(mode,cat,input,*visualContext);
    const bool native=width==input.width()&&height==input.height();
    const auto* source=input.data();
    auto* dest=out.image.data();
    auto* coverageMask=out.editableMask.data();
    detail::parallelRows(region.y0,region.y1,region.width(),workers,[&](int first,int last){
    for(int y=first;y<last;++y)for(int x=region.x0;x<region.x1;++x){
        const auto i=static_cast<std::size_t>(y-region.y0)*region.width()+x-region.x0;
        const int nx=native?x:detail::nativeCoordinate(x,width,input.width());
        const int ny=native?y:detail::nativeCoordinate(y,height,input.height());
        auto pixel=source[static_cast<std::size_t>(ny)*input.width()+nx];
        dest[i]=pixel;
        if(!pixel.a)continue;
        V c=from(pixel),q=c;
        vec2 uv;
        if(visual)uv={(static_cast<float>(nx)+.5f)/input.width(),(static_cast<float>(ny)+.5f)/input.height()};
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
            q=clampColor(change(q,c,grey,white));
            V iris=visual?irisAt(uv,mode,ordinal,p,visual->options.eyes):from(p.iris);
            q=clampColor(change(q,c,cyan,iris));
        }else if(cat==Category::Brows){
            V brow=from(p.linkBrows?p.hair:p.brow);
            q=change(q,c,{0,0,1},brow);
            q=change(q,c,white,brow);
        }else if(cat==Category::Mouth){
            q=change(q,c,grey,white);
        }
        if(visual)q=finishColor(q,c,material,uv,input,cat,p,primary,*visual);
        else if(!full){
            float d=std::min({distance(c,rgb(46,0,6)),distance(c,rgb(95,67,107)),distance(c,rgb(99,29,46))});
            q=mix(q,c,1-smooth(.005f,.025f,d));
        }
        dest[i]=to(q,pixel.a);
        if(mask)coverageMask[i]=byte(smooth(.10f,.85f,material));
    }
    });
    return out;
}
MaterialImage recolor(const Image& input,Mode mode,Category cat,int ordinal,const Palette& p,const VisualContext* opts,unsigned workers){
    return recolorInternal(input,{0,0,input.width(),input.height()},mode,cat,ordinal,p,opts,true,workers,input.width(),input.height());
}
Image recolorRegion(const Image& input,Rect region,Mode mode,Category cat,int ordinal,const Palette& p,const VisualContext* opts,unsigned workers){
    return recolorInternal(input,region,mode,cat,ordinal,p,opts,false,workers,input.width(),input.height()).image;
}
Image recolorPreviewRegion(const Image& input,Rect region,int width,int height,Mode mode,Category cat,int ordinal,const Palette& p,const VisualContext* opts,unsigned workers){
    return recolorInternal(input,region,mode,cat,ordinal,p,opts,false,workers,width,height).image;
}

}
