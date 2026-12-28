#include "visual_math.hpp"
#include "sampling.hpp"
#include <random>

namespace avatar::visual {
namespace {
struct Bounds{float x,y,w,h;};
// Original approximate paper-cut guide bounds, in normalized coordinates.
Bounds bounds(Mode mode,Category cat){
    const bool full=mode==Mode::WholeBody;
    switch(cat){
        case Category::Body:return full?Bounds{.455f,.529f,.184f,.411f}:Bounds{.522f,.582f,.270f,.418f};
        case Category::BackHair:return full?Bounds{.453f,.277f,.200f,.197f}:Bounds{.519f,.463f,.378f,.372f};
        case Category::FrontHair:return full?Bounds{.458f,.281f,.113f,.169f}:Bounds{.521f,.471f,.217f,.331f};
        case Category::CompleteHair:return full?Bounds{.457f,.327f,.150f,.270f}:Bounds{.525f,.469f,.282f,.409f};
        case Category::Outfit:return full?Bounds{.455f,.568f,.170f,.238f}:Bounds{.523f,.776f,.328f,.224f};
        case Category::Upper:return full?Bounds{.456f,.500f,.151f,.180f}:Bounds{.520f,.780f,.226f,.159f};
        case Category::Lower:return full?Bounds{.455f,.645f,.133f,.120f}:Bounds{.520f,.949f,.149f,.051f};
        case Category::Shoes:if(full)return {.456f,.895f,.077f,.064f};break;
        default:break;
    }
    return {.5f,.5f,.5f,.5f};
}
Pixel sample(const Image& image,vec2 uv){
    if(uv.x<0||uv.y<0||uv.x>1||uv.y>1)return {};
    int x=std::min(image.width()-1,static_cast<int>(uv.x*image.width()));
    int y=std::min(image.height()-1,static_cast<int>(uv.y*image.height()));
    return image.data()[static_cast<std::size_t>(y)*image.width()+x];
}
float alphaAt(const Image& image,vec2 uv){return sample(image,uv).a/255.f;}
float edgeBand(const Image& image,vec2 uv,vec2 shift){return max(0,alphaAt(image,uv)-alphaAt(image,uv-shift));}
float projectedBand(const Image* caster,vec2 uv,vec2 shift){
    if(!caster)return 0;
    return sat(alphaAt(*caster,uv+shift)-alphaAt(*caster,uv));
}
float inkAt(const Image& image,vec2 uv){
    Pixel p=sample(image,uv);
    return (p.a/255.f)*(1-smooth(.07f,.24f,maxc(from(p))));
}
float grain(vec2 p){return fract(std::sin(dot(p,{127.1f,311.7f}))*43758.5453f);}
vec2 floorVec(vec2 p){return {std::floor(p.x),std::floor(p.y)};}
float texturePattern(vec2 uv,Category cat,const Prepared& o){
    float scale=o.options.finish.textureScale;
    float style=static_cast<float>(o.options.finish.textureStyle);
    vec2 p=uv*(2000.f/max(scale,.5f));
    float noise=grain(floorVec(p*.5f))-.5f;
    using std::sin;
    if(isCloth(cat)||isFoot(cat)||cat==Category::Accessory){
        if(style<1.5f)return sin(p.x*1.2f)*sin(p.y*1.2f)*.65f+noise*.35f;
        if(style<2.5f)return sin((p.x+p.y)*1.1f)*.52f+sin((p.x-p.y)*.4f)*.22f+noise*.26f;
        if(style<3.5f)return sin(p.y*.62f+sin(p.x*.8f)*1.4f)*.72f+noise*.28f;
        if(style<4.5f)return .75f*(smooth(.32f,.78f,sin(p.y*.08f+p.x*.055f))-.45f)+noise*.08f;
        if(style<5.5f)return sin(p.x*.73f)*.36f+sin(p.y*.35f)*.35f+noise*.38f;
        return sin(p.x*.079f)*.52f+noise*.12f;
    }
    if(cat==Category::Body){
        if(style<1.5f)return noise*.7f;
        if(style<2.5f)return (grain(floorVec(p*.18f))-.5f)*.7f+noise*.3f;
        return sin(p.x*.23f)*sin(p.y*.19f)*.35f+noise*.35f;
    }
    vec2 local=(uv-o.partCenter)/o.partHalf;
    float side=local.x<0?-1.f:1.f;
    float sweep=p.x+side*(sin(local.y*2.7f+abs(local.x)*1.8f)*43.f+local.y*local.y*27.f)/max(scale,.5f);
    float group=sin(sweep*.043f+sin(local.y*5.f)*.8f);
    float stroke=std::pow(.5f+.5f*sin(sweep*.34f+group*1.2f),8.f);
    float interruption=smooth(-.35f,.35f,sin(local.y*10.f+group*2.f));
    if(style<1.5f)return -stroke*.8f*interruption+.12f*group;
    if(style<2.5f)return .48f*group*interruption-.3f*stroke;
    return .65f*(smooth(.55f,.83f,group)-.25f)*interruption-.2f*stroke;
}
}
VisualContext normalized(VisualContext v){
    auto& e=v.effects;auto& f=v.finish;auto& eyes=v.eyes;
    eyes.style=std::clamp(eyes.style,0,38);eyes.rightStyle=std::clamp(eyes.rightStyle,0,38);
    eyes.pupil=finite(eyes.pupil,.15f,.85f);eyes.shine=finite(eyes.shine,0,1);
    e.strength=finite(e.strength,0,1);e.cel=finite(e.cel,0,1);
    e.gloss=finite(e.gloss,0,1);e.warmth=finite(e.warmth,-1,1);
    e.castStrength=finite(e.castStrength,0,1);e.volume=finite(e.volume,0,1);
    if(!std::isfinite(e.angle))throw std::invalid_argument("invalid light angle");
    e.angle=std::fmod(e.angle,360.f);e.elevation=finite(e.elevation,15,85);
    e.blush=finite(e.blush,0,1);e.spread=finite(e.spread,.02f,.15f);
    e.lineMode=std::clamp(e.lineMode,0,2);e.lineTolerance=finite(e.lineTolerance,.02f,.24f);
    e.freckles=std::clamp(e.freckles,0,100);
    e.freckleOpacity=finite(e.freckleOpacity,0,1);e.freckleSize=finite(e.freckleSize,.25f,4);
    f.textureStyle=std::clamp(f.textureStyle,0,6);f.textureAmount=finite(f.textureAmount,0,1);
    f.textureScale=finite(f.textureScale,.7f,3.f);
    f.shadow=finite(f.shadow,0,1);f.rim=finite(f.rim,0,1);f.line=finite(f.line,0,1);
    return v;
}
Prepared prepare(Mode mode,Category cat,const Image& source,VisualContext opts){
    opts=normalized(opts);
    bool full=mode==Mode::WholeBody;
    auto b=bounds(mode,cat);
    constexpr float rad=3.14159265358979323846f/180.f;
    float a=opts.effects.angle*rad,e=opts.effects.elevation*rad;
    vec2 dir{std::cos(a)*std::cos(e)+.00001f,std::sin(a)*std::cos(e)};
    dir=dir/length(dir);
    for(auto ptr:{opts.hairCaster,opts.garmentCaster,opts.upperCaster})
        if(ptr&&(ptr->width()!=source.width()||ptr->height()!=source.height()))throw std::invalid_argument("caster dimensions mismatch");
    auto& f=opts.finish;
    if(cat==Category::Body||isHair(cat))f.textureStyle=std::min(f.textureStyle,3);
    const float z=std::sin(e);
    const float width=(.007f+.021f*opts.effects.volume)*(full?.64f:1.f);
    return {opts,dir,z,full?vec2{.455f,.25f}:vec2{.522f,.385f},
            full?vec2{.15f,.145f}:vec2{.24f,.245f},{b.x,b.y},{b.w,b.h},full,opts.effectsEnabled,
            dir*(width*.35f),dir*width,dir*(width*.13f),
            dir*(width*(.55f+z*.6f)),dir*(-width*.22f)};
}
V finishColor(V q,V c,float material,vec2 uv,const Image& source,Category cat,
              const Palette& palette,V primary,const Prepared& o){
    auto& e=o.options.effects;auto& f=o.options.finish;
    int lineMode=o.finishEnabled&&f.line>.5f?e.lineMode:0;
    if(o.finishEnabled&&material>0){
        float weight=smooth(.10f,.85f,material);
        if(f.textureStyle>0&&f.textureAmount>0){
            float hairOnly=isHair(cat)?smooth(.02f,.2f,c.r-max(c.g,c.b)):1.f;
            q=clampColor(q*(1+texturePattern(uv,cat,o)*f.textureAmount*.24f*weight*hairOnly));
        }
        if(e.strength>0||e.cel>0||e.gloss>0||e.castStrength>0){
            const bool faceZone=cat==Category::Body&&uv.y<o.center.y+o.half.y*.95f;
            float shadow=0;
            if(!faceZone&&(e.strength>0||e.cel>0)){
                const float large=edgeBand(source,uv,o.largeShift);
                const float small=e.strength>0?edgeBand(source,uv,o.smallShift):0;
                const float soft=(small*.4f+large*.6f)*e.strength;
                const float hard=smooth(.35f,.73f,large)*e.cel;
                shadow=max(soft,hard)*.65f;
                const float seam=inkAt(source,uv-o.seamShift)*(.12f*max(e.strength,e.cel));
                shadow=max(shadow,seam);
            }
            if(e.castStrength>0){
                float projected=max(projectedBand(o.options.hairCaster,uv,o.projectedShift),
                     max(projectedBand(o.options.garmentCaster,uv,o.projectedShift),projectedBand(o.options.upperCaster,uv,o.projectedShift)));
                shadow=max(shadow,smooth(.35f,.75f,projected)*e.castStrength*.75f);
            }
            q=mix(q,q*from(palette.shadowColor),std::clamp(shadow*weight*f.shadow,0.f,.85f));
            if(!faceZone&&e.gloss>0){
                const float rim=edgeBand(source,uv,o.rimShift);
                q=mix(q,white,rim*e.gloss*.22f*weight*f.rim*(1-shadow*f.shadow));
            }
        }
        q=mix(q,q*(e.warmth>0?V{1,.80f,.60f}:V{.68f,.85f,1}),abs(e.warmth)*.56f*weight);
        if(cat==Category::Body&&e.blush>0){
            vec2 center=o.center+vec2(0,o.half.y*(o.full?.19f:.35f));
            vec2 offset{o.half.x*.32f,0};
            float scale=o.full?.64f:1;
            vec2 a=(uv-center+offset)/vec2(e.spread,e.spread*.72f)/scale;
            vec2 b=(uv-center-offset)/vec2(e.spread,e.spread*.72f)/scale;
            float amount=max(std::exp(-dot(a,a)*2),std::exp(-dot(b,b)*2));
            q=mix(q,from(palette.blushColor),amount*e.blush*material*.88f);
        }
    }
    if(!o.full&&lineMode==0){
        float d=min(min(distance(c,rgb(46,0,6)),distance(c,rgb(95,67,107))),distance(c,rgb(99,29,46)));
        q=mix(q,c,1-smooth(.005f,.025f,d));
    }
    if(lineMode>0&&(cat!=Category::Eyes||e.lineEyes)&&(cat!=Category::Mouth||e.lineMouth)){
        auto match=[&](V k){return 1-smooth(e.lineTolerance*.25f,e.lineTolerance,distance(c,k));};
        float m=std::max({match(rgb(11,1,16)),match(rgb(46,0,6)),match(rgb(95,67,107)),match(rgb(99,29,46)),match(V{})});
        if(o.full)m=max(m,1-smooth(.06f,.24f+e.lineTolerance*.95f,maxc(c)));
        m*=1-smooth(.10f,.85f,material);
        if(cat!=Category::Brows)m=max(m,match({0,0,1}));
        else m*=smooth(.015f,.16f,distance(c,{0,0,1}));
        V target=from(palette.lineColor);
        if(lineMode==2){
            V base=from(palette.skin);
            if(isHair(cat))base=from(palette.hair);
            else if(cat==Category::Eyes)base=from(palette.iris);
            else if(cat==Category::Brows)base=from(palette.linkBrows?palette.hair:palette.brow);
            else if(isCloth(cat)||isFoot(cat)||cat==Category::Accessory)base=primary;
            target=base*.55f;
        }
        q=mix(q,target,m);
    }
    return q;
}
} // namespace avatar::visual

namespace avatar {
void applyFreckles(Image& image,Mode mode,const Palette& palette,const Effects& settings,int nativeWidth,int nativeHeight){
    using namespace visual;
    VisualContext options;options.effects=settings;
    auto e=normalized(options).effects;
    if(!e.freckles||e.freckleOpacity==0)return;
    const bool full=mode==Mode::WholeBody;
    std::mt19937 rng(static_cast<std::uint32_t>(e.seed));
    auto random=[&](){return static_cast<float>(rng()>>8)/16777216.f;};
    if(!nativeWidth)nativeWidth=image.width();
    if(!nativeHeight)nativeHeight=image.height();
    if(nativeWidth<image.width()||nativeHeight<image.height()||nativeWidth>8192||nativeHeight>8192)
        throw std::invalid_argument("invalid native freckle size");
    const bool native=nativeWidth==image.width()&&nativeHeight==image.height();
    const float sx=nativeWidth/2000.f,sy=nativeHeight/2000.f;
    V color=from(palette.skin)*V{.53f,.40f,.32f};
    Image overlay(image.width(),image.height());
    for(int j=1;j<=e.freckles;++j){
        float side=j%2==0?1.f:-1.f;
        float dx=(random()+random()-1)*85,dy=(random()+random()-1)*35;
        float cx=((full?910.f:1044.f)+side*(full?91.f:140.f)+dx*(full?.65f:1.f))*sx;
        float cy=((full?560.f:940.f)+dy*(full?.65f:1.f))*sy;
        float opacity=(.18f+random()*.32f)*e.freckleOpacity/.55f;
        float radius=(1.2f+random()*2.8f)*e.freckleSize;
        float rx=radius*sx,ry=radius*(.65f+random()*.35f)*sy;
        int x0=std::max(0,static_cast<int>(std::floor(cx-rx-1))),x1=std::min(nativeWidth-1,static_cast<int>(std::ceil(cx+rx+1)));
        int y0=std::max(0,static_cast<int>(std::floor(cy-ry-1))),y1=std::min(nativeHeight-1,static_cast<int>(std::ceil(cy+ry+1)));
        if(x0>x1||y0>y1)continue;
        Rect region{x0,y0,x1+1,y1+1};
        if(!native){
            const auto xr=detail::scaledBounds({x0,0,x1+1,0},nativeWidth,image.width());
            const auto yr=detail::scaledBounds({0,y0,0,y1+1},nativeHeight,image.height());
            region={xr.x0,yr.y0,xr.x1,yr.y1};
        }
        for(int y=region.y0;y<region.y1;++y)for(int x=region.x0;x<region.x1;++x){
            const int nx=native?x:detail::nativeCoordinate(x,image.width(),nativeWidth);
            const int ny=native?y:detail::nativeCoordinate(y,image.height(),nativeHeight);
            float dist=length(vec2{(nx+.5f-cx)/rx,(ny+.5f-cy)/ry});
            float alpha=(1-smooth(.8f,1.1f,dist))*opacity;
            if(alpha<=0)continue;
            auto& p=overlay.at(x,y);
            const float old=p.a/255.f;
            p=to(color,byte(sat(alpha+old*(1-alpha))));
        }
    }
    compositeOver(image,overlay);
}
}
