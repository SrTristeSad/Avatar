#include "avatar/paint.hpp"
#include "blend.hpp"
#include "sampling.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace avatar {
namespace {
constexpr int maxDimension = 8192;
constexpr std::size_t maxStrokes = 600, maxPoints = 12000;
std::uint64_t revision() noexcept {
    static std::atomic<std::uint64_t> clock{1};
    return clock.fetch_add(1,std::memory_order_relaxed);
}
Rect unite(Rect a,Rect b){
    if(a.empty())return b;
    if(b.empty())return a;
    return {std::min(a.x0,b.x0),std::min(a.y0,b.y0),std::max(a.x1,b.x1),std::max(a.y1,b.y1)};
}
Rect intersect(Rect a,Rect b){
    return {std::max(a.x0,b.x0),std::max(a.y0,b.y0),std::min(a.x1,b.x1),std::min(a.y1,b.y1)};
}

float unit(float n) {
    if (!std::isfinite(n)) throw std::invalid_argument("non-finite painting value");
    return std::clamp(n, 0.0f, 1.0f);
}
float f(std::uint8_t n) { return n / 255.0f; }
std::uint8_t byte(float n) {
    return static_cast<std::uint8_t>(std::lround(std::clamp(n, 0.0f, 1.0f) * 255));
}
std::size_t count(int w, int h) {
    if (w <= 0 || h <= 0 || w > maxDimension || h > maxDimension)
        throw std::invalid_argument("invalid image dimensions");
    return static_cast<std::size_t>(w) * h;
}
float blendChannel(float src, float dst, Blend mode) {
    switch (mode) {
        case Blend::Normal: return src;
        case Blend::Multiply: return krita::cfMultiply(src, dst);
        case Blend::Overlay: return krita::cfOverlay(src, dst);
        case Blend::SoftLight: return krita::cfSoftLight(src, dst);
        case Blend::Screen: return krita::cfScreen(src, dst);
        case Blend::Add: return krita::cfAddition(src, dst);
    }
    throw std::invalid_argument("unknown blend mode");
}
Pixel over(Pixel dst, Pixel src, float coverage) {
    if(!src.a||coverage==0)return dst.a?dst:Pixel{};
    if(src.a==255&&coverage==1)return src;
    if(!dst.a&&coverage==1)return src;
    const float sa = f(src.a) * coverage, da = f(dst.a);
    const float a = sa + da * (1 - sa);
    if (a == 0) return {};
    auto mix = [&](std::uint8_t s, std::uint8_t d) {
        return byte((f(s) * sa + f(d) * da * (1 - sa)) / a);
    };
    return {mix(src.r,dst.r),mix(src.g,dst.g),mix(src.b,dst.b),byte(a)};
}
// Alpha-locked blend. Mask coverage controls the RGB change; original
// alpha is kept even at anti-aliased edges, preserving the silhouette.
Pixel clipped(Pixel dst, Pixel src, float coverage, Blend mode) {
    if (!dst.a || !src.a || coverage <= 0) return dst;
    float alpha = f(src.a) * coverage;
    auto mix = [&](std::uint8_t s, std::uint8_t d) {
        return byte(f(d) + (blendChannel(f(s), f(d), mode) - f(d)) * alpha);
    };
    return {mix(src.r,dst.r),mix(src.g,dst.g),mix(src.b,dst.b),dst.a};
}
float mappedPressure(const Brush& brush,float p){
    if(!brush.usePressure)return 1;
    switch(brush.pressureCurve){
        case PressureCurve::Soft:return std::sqrt(p);
        case PressureCurve::Firm:return p*p;
        default:return p;
    }
}
float pressureFactor(float p,float amount){return amount==1?p:1-amount*(1-p);}
bool imageTip(const Brush& brush){return brush.tip==BrushTip::ImageMask||brush.tip==BrushTip::ImageColor;}
float tipExtent(const Brush& brush){return brush.tip==BrushTip::Square||imageTip(brush)?1.414214f:1.f;}
// Premultiplied interpolation prevents hidden RGB at transparent edges from bleeding.
Pixel sampleImage(const Image& image,float u,float v){
    const float x=std::clamp(u*image.width()-.5f,0.f,static_cast<float>(image.width()-1));
    const float y=std::clamp(v*image.height()-.5f,0.f,static_cast<float>(image.height()-1));
    const int x0=static_cast<int>(std::floor(x)),y0=static_cast<int>(std::floor(y));
    const float fx=x-x0,fy=y-y0;
    float a=0,r=0,g=0,b=0;
    for(int j=0;j<2;++j)for(int i=0;i<2;++i){
        const int px=x0+i,py=y0+j;
        if(px<0||py<0||px>=image.width()||py>=image.height())continue;
        auto p=image.at(px,py);
        float w=(i?fx:1-fx)*(j?fy:1-fy)*f(p.a);
        a+=w;r+=w*f(p.r);g+=w*f(p.g);b+=w*f(p.b);
    }
    return a>0?Pixel{byte(r/a),byte(g/a),byte(b/a),byte(a)}:Pixel{};
}
Pixel mixSurface(Pixel first,Pixel second,float t){
    t=std::clamp(t,0.f,1.f);
    float a=f(first.a)*(1-t),b=f(second.a)*t,total=a+b;
    if(total<=0)return {};
    auto c=[&](std::uint8_t x,std::uint8_t y){return byte((f(x)*a+f(y)*b)/total);};
    return {c(first.r,second.r),c(first.g,second.g),c(first.b,second.b),byte(total)};
}
SurfaceStyle checkedSurfaceStyle(SurfaceStyle s){
    if(s.mode<SurfaceMode::Linear||s.mode>SurfaceMode::Knit|| (s.mode==SurfaceMode::ImagePattern&&!s.image.get()))
        throw std::invalid_argument("invalid surface style");
    if(s.mode!=SurfaceMode::ImagePattern)s.image={};
    s.opacity=unit(s.opacity);return s;
}
// Coordinates follow the drag direction. Pattern filtering uses a one-pixel transition.
struct SurfaceSampler{
    const SurfaceStyle& style;float sx,sy,ux,uy,length,cell;
    SurfaceSampler(const SurfaceStyle& s,Point a,Point b):style(s),sx(a.x),sy(a.y){
        float dx=b.x-a.x,dy=b.y-a.y;length=std::hypot(dx,dy);
        ux=length>0?dx/length:1;uy=length>0?dy/length:0;
        length=std::max(length,.01f);cell=std::max(4.f,length);
    }
    static float phase(float n){return n-std::floor(n);}
    static float bands(float u,float period){
        float q=phase(u/period)*period;
        float d=q<period*.5f?std::min(q,period*.5f-q):-std::min(q-period*.5f,period-q);
        return std::clamp(.5f-d,0.f,1.f);
    }
    static float thread(float x,float period){
        // Continuous fractional thread profile, suitable for repeating cloth.
        float q=phase(x/period);return 1-std::abs(2*q-1);
    }
    static Pixel tiled(const Image& image,float u,float v){
        float x=phase(u)*image.width()-.5f,y=phase(v)*image.height()-.5f;
        int ix=static_cast<int>(std::floor(x)),iy=static_cast<int>(std::floor(y));
        float fx=x-ix,fy=y-iy,a=0,r=0,g=0,b=0;
        for(int j=0;j<2;++j)for(int i=0;i<2;++i){
            auto p=image.at((ix+i+image.width())%image.width(),(iy+j+image.height())%image.height());
            float w=(i?fx:1-fx)*(j?fy:1-fy)*f(p.a);
            a+=w;r+=w*f(p.r);g+=w*f(p.g);b+=w*f(p.b);
        }
        return a>0?Pixel{byte(r/a),byte(g/a),byte(b/a),byte(a)}:Pixel{};
    }
    Pixel operator()(float x,float y)const{
        float dx=x-sx,dy=y-sy,u=dx*ux+dy*uy,v=-dx*uy+dy*ux,t=0;
        switch(style.mode){
            case SurfaceMode::Linear:t=u/length;break;
            case SurfaceMode::Radial:t=std::hypot(dx,dy)/length;break;
            case SurfaceMode::Stripes:t=bands(u,cell);break;
            case SurfaceMode::Checker:{float a=bands(u,2*cell),b=bands(v,2*cell);t=a+b-2*a*b;break;}
            case SurfaceMode::Dots:{
                float px=(phase(u/cell)-.5f)*cell,py=(phase(v/cell)-.5f)*cell;
                t=std::clamp(std::hypot(px,py)-cell*.30f+.5f,0.f,1.f);break;
            }
            case SurfaceMode::ImagePattern:{
                const auto& image=*style.image.get();
                return tiled(image,u/cell,v/std::max(1.f,cell*image.height()/image.width()));
            }
            case SurfaceMode::Woven:{
                float a=bands(u,2*cell),b=bands(v,2*cell),overUnder=a+b-2*a*b;
                t=.12f+.76f*((1-overUnder)*thread(u,cell)+overUnder*thread(v,cell));break;
            }
            case SurfaceMode::Twill:{
                float diagonal=bands(u-v,cell*2);
                t=.10f+.62f*diagonal+.25f*thread(v,cell);break;
            }
            case SurfaceMode::Knit:{
                float row=phase(v/cell),column=phase((u+cell*.5f*std::floor(v/cell))/cell);
                float stitch=std::abs(std::abs(column-.5f)*2-(row*.8f+.1f));
                t=1-std::clamp((.23f-stitch)*cell,0.f,1.f);break;
            }
        }
        return mixSurface(style.first,style.second,t);
    }
};
float textureCoverage(const Brush& brush,int x,int y){
    // Canvas-anchored, deterministic grain: no random state or per-dab seams.
    std::uint32_t h=static_cast<std::uint32_t>(x)*0x9e3779b9u
                   ^static_cast<std::uint32_t>(y)*0x85ebca6bu^brush.textureSeed;
    h^=h>>16;h*=0x7feb352du;h^=h>>15;h*=0x846ca68bu;h^=h>>16;
    float noise=static_cast<float>(h&65535u)/65535.f;
    float pattern=1;
    switch(brush.texture){
        case BrushTexture::Grain:pattern=.2f+.8f*noise;break;
        case BrushTexture::Chalk:pattern=noise<.45f?0:noise;break;
        case BrushTexture::Fabric:{
            auto a=(static_cast<unsigned>(x)+brush.textureSeed)%4u;
            auto b=(static_cast<unsigned>(y)+(brush.textureSeed>>8))%4u;
            pattern=(a==0||b==0?.3f:.8f)*(.65f+.35f*noise);break;
        }
        default:break;
    }
    return 1-brush.textureAmount*(1-pattern);
}
void stampOne(detail::TiledRaster& target, const Brush& brush, Point p,const SelectionMask* selection,bool flipX,bool flipY) {
    const float pressure=mappedPressure(brush,p.pressure);
    const float flow=pressureFactor(pressure,brush.flowPressure);
    const float size=pressureFactor(pressure,brush.sizePressure);
    if (flow <= 0 || size <= 0 || brush.flow <= 0 || brush.color.a == 0) return;
    const float radius = std::max(0.5f, brush.size * size * 0.5f);
    const float inner = radius * (1 - brush.softness);
    const float edge = std::max(0.5f, radius - inner);
    const float extent=(radius+.5f)*tipExtent(brush);
    const bool circular=brush.tip==BrushTip::Round&&brush.aspect==1;
    const Image* imported=brush.image.get();
    const float longest=imported?static_cast<float>(std::max(imported->width(),imported->height())):1;
    const float halfW=imported?radius*imported->width()/longest:radius;
    const float halfH=imported?radius*imported->height()/longest*brush.aspect:radius;
    const bool textured=brush.texture!=BrushTexture::Solid&&brush.textureAmount>0;
    const float angle=brush.rotation*.017453292519943295f;
    const float cosA=std::cos(angle),sinA=std::sin(angle);
    int x0 = std::max(0, static_cast<int>(std::floor(p.x-extent-1)));
    int y0 = std::max(0, static_cast<int>(std::floor(p.y-extent-1)));
    int x1 = std::min(target.width()-1, static_cast<int>(std::ceil(p.x+extent+1)));
    int y1 = std::min(target.height()-1, static_cast<int>(std::ceil(p.y+extent+1)));
    for(int y=y0;y<=y1;++y){
        auto paintRun=[&](int left,int right){
    for(int x=left;x<right;++x){
        const float dx=(x+0.5f-p.x)*(flipX?-1.f:1.f),dy=(y+0.5f-p.y)*(flipY?-1.f:1.f);
        Pixel paintColor=brush.color;
        float alpha;
        if(imported){
            const float localX=dx*cosA+dy*sinA,localY=-dx*sinA+dy*cosA;
            const float coverage=std::clamp(halfW+.5f-std::abs(localX),0.f,1.f)
                                *std::clamp(halfH+.5f-std::abs(localY),0.f,1.f);
            if(coverage<=0)continue;
            auto sample=sampleImage(*imported,localX/(2*halfW)+.5f,localY/(2*halfH)+.5f);
            alpha=f(sample.a)*brush.flow*flow*coverage;
            if(brush.tip==BrushTip::ImageColor)paintColor={sample.r,sample.g,sample.b,brush.color.a};
        }else{
            float d;
            if(circular)d=std::hypot(dx,dy);
            else{
                const float u=std::abs(dx*cosA+dy*sinA),v=std::abs(-dx*sinA+dy*cosA)/brush.aspect;
                switch(brush.tip){
                    case BrushTip::Square:d=std::max(u,v);break;
                    case BrushTip::Diamond:d=u+v;break;
                    default:d=std::hypot(u,v);break;
                }
            }
            alpha = std::clamp((radius+0.5f-d)/edge,0.0f,1.0f)
                        * brush.flow * flow;
        }
        if (alpha <= 0) continue;
        if(textured)alpha*=textureCoverage(brush,x,y);
        if(selection&&selection->hasCoverage())alpha*=f(selection->coverage(x,y));
        if(alpha<=0)continue;
        auto pixel = target.at(x,y);
        if (brush.erase) {
            pixel.a = byte(f(pixel.a) * (1-alpha*f(brush.color.a)));
            if (!pixel.a) pixel = {};
        } else {
            pixel = over(pixel,paintColor,alpha);
        }
        target.set(x,y,pixel);
    }
        };
        if(selection){
            for(auto run:selection->row(y)){
                if(run.x1<=x0)continue;
                if(run.x0>x1)break;
                paintRun(std::max(x0,run.x0),std::min(x1+1,run.x1));
            }
        }else paintRun(x0,x1+1);
    }
}
template<class F> void symmetricPoints(Point p,const StrokeSymmetry* symmetry,F&& visit){
    visit(p,false,false);
    if(!symmetry)return;
    Point x{2*symmetry->axisX-p.x,p.y,p.pressure},y{p.x,2*symmetry->axisY-p.y,p.pressure};
    bool vx=symmetry->vertical&&x.x!=p.x,hy=symmetry->horizontal&&y.y!=p.y;
    if(vx)visit(x,true,false);
    if(hy)visit(y,false,true);
    if(vx&&hy)visit(Point{x.x,y.y,p.pressure},true,true);
}
void stamp(detail::TiledRaster& target,const Brush& brush,Point p,const SelectionMask* selection,const StrokeSymmetry* symmetry){
    symmetricPoints(p,symmetry,[&](Point q,bool x,bool y){stampOne(target,brush,q,selection,x,y);});
}
void segment(detail::TiledRaster& target,const Brush& brush,Point a,Point b,const SelectionMask* selection,const StrokeSymmetry* symmetry) {
    float d=std::hypot(b.x-a.x,b.y-a.y);
    if(d==0&&a.pressure==b.pressure)return;
    const float minPressure=std::max(.05f,pressureFactor(mappedPressure(brush,std::min(a.pressure,b.pressure)),brush.sizePressure));
    int steps=std::max(1,static_cast<int>(std::ceil(d/std::max(.75f,brush.size*minPressure*brush.spacing))));
    for(int n=1;n<=steps;++n){
        float t=static_cast<float>(n)/steps;
        stamp(target,brush,{a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.pressure+(b.pressure-a.pressure)*t},selection,symmetry);
    }
}
SelectionTransform checkedTransform(SelectionTransform t){
    if(!std::isfinite(t.dx)||!std::isfinite(t.dy)||!std::isfinite(t.angle)||
       !std::isfinite(t.scaleX)||!std::isfinite(t.scaleY)||std::abs(t.dx)>8192||std::abs(t.dy)>8192||
       t.scaleX<.1f||t.scaleX>4||t.scaleY<.1f||t.scaleY>4||
       (t.sampling!=TransformSampling::Nearest&&t.sampling!=TransformSampling::Bilinear))throw std::invalid_argument("invalid selection transform");
    t.angle=std::fmod(t.angle,360.f);return t;
}
struct TransformMap{
    Rect source;SelectionTransform t;double cx{},cy{},c{},s{};
    TransformMap(const SelectionMask& mask,SelectionTransform value):source(selectionBounds(mask)),t(checkedTransform(value)){
        cx=(source.x0+source.x1)*.5;cy=(source.y0+source.y1)*.5;
        double a=t.angle*3.14159265358979323846/180;
        auto snap=[](double v){return std::abs(v)<1e-12?0.0:std::abs(v-1)<1e-12?1.0:std::abs(v+1)<1e-12?-1.0:v;};
        c=snap(std::cos(a));s=snap(std::sin(a));
    }
    Point forward(double x,double y)const{
        x=(x-cx)*t.scaleX;y=(y-cy)*t.scaleY;
        return {static_cast<float>(cx+t.dx+x*c-y*s),static_cast<float>(cy+t.dy+x*s+y*c),1};
    }
    std::pair<double,double> inversePosition(int x,int y)const{
        double u=x+.5-cx-t.dx,v=y+.5-cy-t.dy;
        return {cx+(u*c+v*s)/t.scaleX,cy+(-u*s+v*c)/t.scaleY};
    }
    std::pair<int,int> inverse(int x,int y)const{
        auto [sx,sy]=inversePosition(x,y);
        return {static_cast<int>(std::floor(sx)),static_cast<int>(std::floor(sy))};
    }
    bool integerTranslation()const{
        return t.angle==0&&t.scaleX==1&&t.scaleY==1&&std::floor(t.dx)==t.dx&&std::floor(t.dy)==t.dy;
    }
    template<class F> void bilinear(int x,int y,F sample)const{
        auto [sx,sy]=inversePosition(x,y);sx-=.5;sy-=.5;
        const int ix=static_cast<int>(std::floor(sx)),iy=static_cast<int>(std::floor(sy));
        const double fx=sx-ix,fy=sy-iy;
        for(int j=0;j<2;++j)for(int i=0;i<2;++i){
            double w=(i?fx:1-fx)*(j?fy:1-fy);
            if(w>1e-9)sample(ix+i,iy+j,w);
        }
    }
    Rect destination(int w,int h)const{
        if(source.empty())return {};
        double pad=t.sampling==TransformSampling::Bilinear&&!integerTranslation()?.5:0;
        auto a=forward(source.x0-pad,source.y0-pad),b=forward(source.x1+pad,source.y0-pad),
             d=forward(source.x0-pad,source.y1+pad),e=forward(source.x1+pad,source.y1+pad);
        return {std::clamp(static_cast<int>(std::floor(std::min({a.x,b.x,d.x,e.x}))),0,w),
                std::clamp(static_cast<int>(std::floor(std::min({a.y,b.y,d.y,e.y}))),0,h),
                std::clamp(static_cast<int>(std::ceil(std::max({a.x,b.x,d.x,e.x}))),0,w),
                std::clamp(static_cast<int>(std::ceil(std::max({a.y,b.y,d.y,e.y}))),0,h)};
    }
};
void rasterizeTransform(detail::TiledRaster& target,const Stroke& stroke){
    const auto& selected=*stroke.selection;TransformMap map(selected,*stroke.transform);
    auto destination=transformedSelection(selected,*stroke.transform);
    auto bounds=map.source;
    // Copy only the bounded original selection before altering overlapping pixels.
    Image cut(bounds.width(),bounds.height());
    for(auto run:selected.spans())for(int x=run.x0;x<run.x1;++x){
        auto p=target.at(x,run.y),part=p;
        auto q=selected.hasCoverage()?selected.coverage(x,run.y):255;
        part.a=static_cast<std::uint8_t>((static_cast<unsigned>(p.a)*q+127)/255);
        cut.at(x-bounds.x0,run.y-bounds.y0)=part.a?part:Pixel{};
        p.a=static_cast<std::uint8_t>(p.a-part.a);
        target.set(x,run.y,p.a?p:Pixel{});
    }
    for(auto run:destination->spans())for(int x=run.x0;x<run.x1;++x){
        Pixel p{};
        if(map.t.sampling==TransformSampling::Bilinear&&!map.integerTranslation()){
            double a=0,r=0,g=0,b=0;
            map.bilinear(x,run.y,[&](int sx,int sy,double weight){
                if(sx<bounds.x0||sx>=bounds.x1||sy<bounds.y0||sy>=bounds.y1)return;
                auto v=cut.at(sx-bounds.x0,sy-bounds.y0);double w=weight*f(v.a);
                a+=w;r+=w*f(v.r);g+=w*f(v.g);b+=w*f(v.b);
            });
            if(a>0)p={byte(static_cast<float>(r/a)),byte(static_cast<float>(g/a)),byte(static_cast<float>(b/a)),byte(static_cast<float>(a))};
        }else{
            auto [sx,sy]=map.inverse(x,run.y);p=cut.at(sx-bounds.x0,sy-bounds.y0);
        }
        if(p.a)target.set(x,run.y,over(target.at(x,run.y),p,1));
    }
}
Rect patchRegion(const RasterPatch& patch,int w,int h){
    return intersect({patch.x,patch.y,patch.x+patch.image->width(),patch.y+patch.image->height()},{0,0,w,h});
}
struct SurfacePreviewRaster {
    const detail::TiledRaster* base;
    const Image& source;
    const std::vector<std::uint8_t>& material;
    const SurfaceDraft& draft;
    SurfaceSampler sample;
    int width()const noexcept{return source.width();}
    int height()const noexcept{return source.height();}
    Pixel at(int x,int y)const{
        auto result=base?base->at(x,y):Pixel{};
        const auto& a=draft.paint.area;
        if(x<a.x0||x>=a.x1||y<a.y0||y>=a.y1)return result;
        auto i=static_cast<std::size_t>(y)*width()+x;
        if(!source.pixels()[i].a||(!material.empty()&&!material[i]))return result;
        const float coverage=draft.paint.style.opacity*(draft.selection?f(draft.selection->coverage(x,y)):1.f);
        if(!coverage)return result;
        return over(result,sample(x+.5f,y+.5f),coverage);
    }
};
void rasterize(detail::TiledRaster& target,const Stroke& s){
    if(s.surface){
        const auto& p=*s.surface;SurfaceSampler sample(p.style,p.start,p.end);
        if(!p.style.opacity)return;
        for(int y=p.area.y0;y<p.area.y1;++y){
            auto run=[&](int left,int right){
                for(int x=left;x<right;++x){
                    float coverage=p.style.opacity*(s.selection&&s.selection->hasCoverage()?f(s.selection->coverage(x,y)):1.f);
                    if(!coverage)continue;
                    auto color=sample(x+.5f,y+.5f);if(color.a)target.set(x,y,over(target.at(x,y),color,coverage));
                }
            };
            if(s.selection){for(auto span:s.selection->row(y))run(std::max(p.area.x0,span.x0),std::min(p.area.x1,span.x1));}
            else run(p.area.x0,p.area.x1);
        }
        return;
    }
    if(s.eraseSelection){
        for(auto run:s.selection->spans())for(int x=run.x0;x<run.x1;++x){
            auto p=target.at(x,run.y);
            p.a=static_cast<std::uint8_t>((static_cast<unsigned>(p.a)*(255-(s.selection->hasCoverage()?s.selection->coverage(x,run.y):255))+127)/255);
            target.set(x,run.y,p.a?p:Pixel{});
        }
        return;
    }
    if(s.patch){
        const auto& patch=*s.patch;auto area=patchRegion(patch,target.width(),target.height());
        for(int y=area.y0;y<area.y1;++y)for(int x=area.x0;x<area.x1;++x){
            auto p=patch.image->at(x-patch.x,y-patch.y);
            if(p.a)target.set(x,y,over(target.at(x,y),p,1));
        }
        return;
    }
    if(s.transform){rasterizeTransform(target,s);return;}
    if(!s.fill.empty()){
        for(auto run:s.fill)for(int x=run.x0;x<run.x1;++x){
            auto p=target.at(x,run.y);
            float flow=s.brush.flow*(s.selection?f(s.selection->coverage(x,run.y)):1.f);
            if(s.brush.erase){p.a=byte(f(p.a)*(1-flow*f(s.brush.color.a)));if(!p.a)p={};}
            else p=over(p,s.brush.color,flow);
            target.set(x,run.y,p);
        }
        return;
    }
    stamp(target,s.brush,s.points.front(),s.selection.get(),s.symmetry?&*s.symmetry:nullptr);
    for(std::size_t i=1;i<s.points.size();++i)segment(target,s.brush,s.points[i-1],s.points[i],s.selection.get(),s.symmetry?&*s.symmetry:nullptr);
}
Brush checkedBrush(Brush b){
    if (!std::isfinite(b.size)) throw std::invalid_argument("invalid brush size");
    b.size=std::clamp(b.size,1.0f,imageTip(b)?2000.f:500.f);
    b.softness=unit(b.softness);
    b.flow=unit(b.flow);
    if(b.tip<BrushTip::Round||b.tip>BrushTip::ImageColor||
       b.texture<BrushTexture::Solid||b.texture>BrushTexture::Fabric||
       b.pressureCurve<PressureCurve::Linear||b.pressureCurve>PressureCurve::Firm)
        throw std::invalid_argument("invalid brush option");
    if(imageTip(b)!=(b.image.get()!=nullptr))throw std::invalid_argument("brush image does not match tip");
    if(!std::isfinite(b.rotation))throw std::invalid_argument("invalid brush rotation");
    b.rotation=std::fmod(b.rotation,360.f);
    b.aspect=std::max(.1f,unit(b.aspect));
    b.spacing=std::max(.02f,unit(b.spacing));
    b.sizePressure=unit(b.sizePressure);b.flowPressure=unit(b.flowPressure);
    b.textureAmount=unit(b.textureAmount);
    return b;
}
Point checkedPoint(Point p,int width,int height){
    if(!std::isfinite(p.x)||!std::isfinite(p.y)||p.x<0||p.y<0||p.x>width||p.y>height)
        throw std::invalid_argument("point outside canvas");
    p.pressure=unit(p.pressure);return p;
}
Point checkedSurfaceEnd(Point start,Point end){
    if(!std::isfinite(end.x)||!std::isfinite(end.y)||
       std::hypot(end.x-start.x,end.y-start.y)>maxSurfaceLength+.01f)
        throw std::invalid_argument("surface axis outside allowed length");
    end.pressure=unit(end.pressure);return end;
}
void validate(Stroke& s,int width,int height){
    s.brush=checkedBrush(s.brush);
    if(s.symmetry){
        const auto& g=*s.symmetry;
        if((!g.vertical&&!g.horizontal)||!std::isfinite(g.axisX)||!std::isfinite(g.axisY)||g.axisX<0||g.axisX>width||g.axisY<0||g.axisY>height||
           s.eraseSelection||s.patch||s.transform||s.surface||!s.fill.empty())throw std::invalid_argument("invalid stroke symmetry");
    }
    if(s.selection&&(s.selection->width()!=width||s.selection->height()!=height||!s.selection->pixelCount()))
        throw std::invalid_argument("invalid stroke selection");
    if(s.surface){
        auto& p=*s.surface;
        if(s.eraseSelection||s.patch||s.transform||s.symmetry||!s.points.empty()||!s.fill.empty()||s.brush.image.get()||
           p.area.empty()||p.area.x0<0||p.area.y0<0||p.area.x1>width||p.area.y1>height)
            throw std::invalid_argument("invalid surface operation");
        if(static_cast<std::uint64_t>(p.area.width())*p.area.height()>16*1024*1024)
            throw std::length_error("surface area exceeds 16 million pixels");
        p.style=checkedSurfaceStyle(p.style);p.start=checkedPoint(p.start,width,height);p.end=checkedSurfaceEnd(p.start,p.end);
        if(std::hypot(p.end.x-p.start.x,p.end.y-p.start.y)<.01f)throw std::invalid_argument("surface direction is empty");
        return;
    }
    if(s.eraseSelection){
        if(!s.selection||!s.points.empty()||!s.fill.empty()||s.transform||s.patch||s.brush.image.get())
            throw std::invalid_argument("invalid selection erasure");
        return;
    }
    if(s.patch){
        const auto& p=*s.patch;
        if(!p.image||p.image->pixels().size()>maxPatchPixels||p.x<-8192||p.x>8192||p.y<-8192||p.y>8192||
           !s.points.empty()||!s.fill.empty()||s.selection||s.transform||s.brush.image.get()||patchRegion(p,width,height).empty())
            throw std::invalid_argument("invalid raster patch");
        return;
    }
    if(s.transform){
        if(!s.selection||!s.points.empty()||!s.fill.empty()||s.brush.image.get())throw std::invalid_argument("invalid transform operation");
        *s.transform=checkedTransform(*s.transform);
        auto bounds=selectionBounds(*s.selection);
        if(static_cast<std::uint64_t>(bounds.width())*bounds.height()>16*1024*1024)throw std::length_error("selection transform area too large");
        // Validate destination fragmentation before history or pixels are modified.
        (void)transformedSelection(*s.selection,*s.transform);return;
    }
    if(!s.fill.empty()){
        if(!s.points.empty()||s.fill.size()>maxFillSpans||s.brush.image.get()||(s.selection&&!s.selection->hasCoverage()))throw std::invalid_argument("invalid fill operation");
        FillSpan prev{-1,0,0};
        for(auto run:s.fill){
            if(run.y<0||run.y>=height||run.x0<0||run.x1>width||run.x0>=run.x1||
               run.y<prev.y||(run.y==prev.y&&run.x0<prev.x1))throw std::invalid_argument("invalid fill span");
            prev=run;
        }
        return;
    }
    if(s.points.empty()||s.points.size()>maxPoints)throw std::invalid_argument("invalid stroke point count");
    for(auto& p:s.points)p=checkedPoint(p,width,height);
}
void sameSize(const Image& a,const Image& b) {
    if(a.width()!=b.width()||a.height()!=b.height()) throw std::invalid_argument("image size mismatch");
}
void validateMask(const Image& image,const std::vector<std::uint8_t>& mask) {
    if(!mask.empty()&&mask.size()!=image.pixels().size()) throw std::invalid_argument("mask size mismatch");
}
template<class Raster>
Pixel blurred(const Raster& image,int x,int y,int dx,int dy){
    float a=0,r=0,g=0,b=0;
    for(int j=-1;j<=1;++j)for(int i=-1;i<=1;++i){
        auto p=image.at(std::clamp(x+i*dx,0,image.width()-1),std::clamp(y+j*dy,0,image.height()-1));
        float w=(i==0?2:1)*(j==0?2:1)*f(p.a);
        a+=w;r+=w*f(p.r);g+=w*f(p.g);b+=w*f(p.b);
    }
    return a>0?Pixel{byte(r/a),byte(g/a),byte(b/a),byte(a/16.f)}:Pixel{};
}
// The destination is a crop; overlay and mask retain original canvas coordinates.
template<class Raster>
void applyRegion(Image& image,int ox,int oy,const Raster& overlay,Blend mode,float opacity,
                 const std::vector<std::uint8_t>& mask,float blur,Rect affected,std::optional<Pixel> tint={}) {
    opacity=unit(opacity);
    const int dx=static_cast<int>(std::lround(blur*.018f*overlay.width())),dy=static_cast<int>(std::lround(blur*.018f*overlay.height()));
    if(affected.empty())return;
    Rect region=intersect({ox,oy,ox+image.width(),oy+image.height()},
                          {affected.x0-dx,affected.y0-dy,affected.x1+dx,affected.y1+dy});
    if(region.empty())return;
    for(int y=region.y0;y<region.y1;++y)for(int x=region.x0;x<region.x1;++x){
        auto i=static_cast<std::size_t>(y)*overlay.width()+x;
        auto& p=image.data()[static_cast<std::size_t>(y-oy)*image.width()+x-ox];
        if(!p.a||(!mask.empty()&&!mask[i]))continue;
        auto sample=dx||dy?blurred(overlay,x,y,dx,dy):overlay.at(x,y);
        if(tint){sample.r=tint->r;sample.g=tint->g;sample.b=tint->b;}
        p=clipped(p,sample,
                  opacity*(mask.empty()?1.f:f(mask[i])),mode);
    }
}
void apply(Image& image,const Image& overlay,Blend mode,float opacity,
           const std::vector<std::uint8_t>& mask,float blur=0) {
    sameSize(image,overlay);validateMask(image,mask);
    applyRegion(image,0,0,overlay,mode,opacity,mask,blur,{0,0,image.width(),image.height()});
}
Pixel weavePixel(int x,int y,Pixel color,float spacing,float intensity){
    float a=std::fmod(x/spacing,2.f),b=std::fmod(y/spacing,2.f);
    float v=.20f+.80f*std::abs((a<1?0:1)-(b<1?0:1));
    return {color.r,color.g,color.b,byte(f(color.a)*intensity*v)};
}
} // namespace

std::span<const BrushPreset> brushPresets() noexcept{
    static const auto presets=[]{
        std::array<BrushPreset,9> p{{
            {"ink","Nanquin",{}},{"soft","Sombra suave",{}},
            {"airbrush","Aerografo",{}},{"flat","Marcador plano",{}},
            {"square","Quadrado",{}},{"diamond","Losango",{}},
            {"chalk","Giz",{}},{"fabric","Tecido",{}},{"eraser","Borracha",{}}
        }};
        p[0].brush.size=6;p[0].brush.softness=.05f;p[0].brush.flowPressure=.15f;
        p[1].brush.size=80;p[1].brush.softness=.8f;p[1].brush.flow=.2f;
        p[2].brush.size=120;p[2].brush.softness=1;p[2].brush.flow=.08f;
        p[2].brush.sizePressure=.25f;p[2].brush.pressureCurve=PressureCurve::Soft;
        p[3].brush.size=30;p[3].brush.aspect=.25f;p[3].brush.rotation=35;p[3].brush.softness=.08f;
        p[4].brush.tip=BrushTip::Square;p[4].brush.softness=.05f;
        p[5].brush.tip=BrushTip::Diamond;p[5].brush.softness=.1f;
        p[6].brush.texture=BrushTexture::Chalk;p[6].brush.textureAmount=.85f;p[6].brush.flow=.45f;
        p[7].brush.texture=BrushTexture::Fabric;p[7].brush.textureAmount=.8f;p[7].brush.flow=.6f;
        p[8].brush.erase=true;p[8].brush.size=40;
        return p;
    }();
    return presets;
}
Brush normalizeBrush(Brush brush){return checkedBrush(std::move(brush));}
Brush makeBrushPreset(std::string_view id,Pixel color){
    for(const auto& preset:brushPresets())if(preset.id==id){
        Brush brush=preset.brush;brush.color=color;return brush;
    }
    throw std::invalid_argument("unknown brush preset");
}

SurfaceStyle normalizeSurfaceStyle(SurfaceStyle style){return checkedSurfaceStyle(std::move(style));}
SurfaceGeometry normalizeSurfaceGeometry(SurfaceGeometry geometry){
    if(!std::isfinite(geometry.angle)||!std::isfinite(geometry.length)||geometry.length<.01f||geometry.length>maxSurfaceLength)
        throw std::invalid_argument("invalid material scale or angle");
    geometry.angle=std::fmod(geometry.angle,360.f);if(geometry.angle<0)geometry.angle+=360.f;
    return geometry;
}
Point surfaceEndpoint(Point origin,SurfaceGeometry geometry){
    auto g=normalizeSurfaceGeometry(geometry);
    constexpr double radians=3.14159265358979323846/180;
    double a=g.angle*radians;
    return {origin.x+static_cast<float>(g.length*std::cos(a)),origin.y+static_cast<float>(g.length*std::sin(a)),1};
}
SurfaceGeometry surfaceGeometryFromAxis(Point start,Point end,bool precise){
    float dx=end.x-start.x,dy=end.y-start.y;
    return normalizeSurfaceGeometry({std::clamp(std::hypot(dx,dy),.01f,maxSurfaceLength),std::atan2(dy,dx)*57.295779513f,precise});
}
Image surfacePreview(const SurfaceStyle& style,int width,int height){
    if(width<1||height<1||width>512||height>512)throw std::invalid_argument("invalid surface swatch size");
    auto s=checkedSurfaceStyle(style);Image image(width,height);
    Point a{.0f,height*.5f,1},b{static_cast<float>(width),height*.5f,1};
    if(s.mode==SurfaceMode::Radial){a.x=width*.5f;b.x=a.x+std::min(width,height)*.5f;}
    else if(s.mode>=SurfaceMode::Stripes)b.x=std::max(4.f,height*(s.mode>=SurfaceMode::Woven?.18f:.5f));
    SurfaceSampler sample(s,a,b);
    for(int y=0;y<height;++y)for(int x=0;x<width;++x){auto p=sample(x+.5f,y+.5f);p.a=byte(f(p.a)*s.opacity);image.at(x,y)=p.a?p:Pixel{};}
    return image;
}
BrushImage::BrushImage(Image image){
    if(image.width()>maxDimension||image.height()>maxDimension)
        throw std::invalid_argument("brush image exceeds 512 pixels");
    image_=std::make_shared<const Image>(std::move(image));
}
bool BrushImage::operator==(const BrushImage& other)const{
    if(image_==other.image_)return true;
    return image_&&other.image_&&image_->width()==other.image_->width()&&
           image_->height()==other.image_->height()&&image_->pixels()==other.image_->pixels();
}
Brush makeImageBrush(Image image,ImageBrushMode mode,Pixel color){
    if(mode<ImageBrushMode::AlphaMask||mode>ImageBrushMode::ColorStamp)
        throw std::invalid_argument("invalid image brush mode");
    Brush brush;
    brush.size=static_cast<float>(std::max(image.width(),image.height()));
    brush.color=color;brush.softness=0;
    brush.tip=mode==ImageBrushMode::ColorStamp?BrushTip::ImageColor:BrushTip::ImageMask;
    if(mode!=ImageBrushMode::ColorStamp){
        for(int y=0;y<image.height();++y)for(int x=0;x<image.width();++x){
            auto& p=image.at(x,y);
            if(mode==ImageBrushMode::LuminanceMask)
                p.a=byte(f(p.a)*(1-(.2126f*f(p.r)+.7152f*f(p.g)+.0722f*f(p.b))));
            p.r=p.g=p.b=0;
        }
    }else{
        brush.spacing=1;brush.usePressure=false;
    }
    brush.image=BrushImage(std::move(image));
    return brush;
}

Image::Image(int w,int h,Pixel fill):width_(w),height_(h),pixels_(count(w,h),fill){}
Pixel& Image::at(int x,int y) {
    if(x<0||y<0||x>=width_||y>=height_) throw std::out_of_range("pixel outside image");
    return pixels_[static_cast<std::size_t>(y)*width_+x];
}
const Pixel& Image::at(int x,int y) const {
    if(x<0||y<0||x>=width_||y>=height_) throw std::out_of_range("pixel outside image");
    return pixels_[static_cast<std::size_t>(y)*width_+x];
}
Rect Image::alphaBounds() const noexcept {
    Rect bounds{width_,height_,0,0};
    for(int y=0;y<height_;++y)for(int x=0;x<width_;++x)if(pixels_[static_cast<std::size_t>(y)*width_+x].a){
        bounds.x0=std::min(bounds.x0,x);bounds.y0=std::min(bounds.y0,y);
        bounds.x1=std::max(bounds.x1,x+1);bounds.y1=std::max(bounds.y1,y+1);
    }
    return bounds.empty()?Rect{}:bounds;
}
bool PieceKey::operator<(const PieceKey& o) const {return std::tie(catalog,category,id)<std::tie(o.catalog,o.category,o.id);}
detail::TiledRaster::TiledRaster(int w,int h)
    :width_(w),height_(h),columns_(0),rows_(0){
    count(w,h);
    columns_=(w+tileSize-1)/tileSize;rows_=(h+tileSize-1)/tileSize;
}
std::size_t detail::TiledRaster::index(int x,int y)const noexcept{
    return static_cast<std::size_t>(y/tileSize)*columns_+x/tileSize;
}
std::size_t detail::TiledRaster::offset(int x,int y)noexcept{
    return static_cast<std::size_t>(y%tileSize)*tileSize+x%tileSize;
}
Pixel detail::TiledRaster::at(int x,int y)const noexcept{
    if(blocks_.empty())return {};
    const auto& block=blocks_[index(x,y)];
    return block?block->pixels[offset(x,y)]:Pixel{};
}
std::size_t detail::TiledRaster::Delta::bytes()const noexcept{
    // Conservative: reserve two full block payloads per touched tile,
    // even when a side is null or shared with another cached operation.
    return changes.size()*(2*sizeof(Block)+sizeof(Change));
}
std::size_t detail::TiledRaster::recordingBytes()const noexcept{
    return recording_?recording_->bytes():0;
}
void detail::TiledRaster::beginDelta(std::size_t budget){
    recording_.reset();touched_.clear();
    recordLimit_=budget/(2*sizeof(Block)+sizeof(Change));
    if(budget&&recordLimit_){
        touched_.resize(static_cast<std::size_t>(columns_)*rows_,0);
        recording_.emplace();
    }
}
void detail::TiledRaster::record(std::size_t idx,const std::shared_ptr<Block>& before){
    if(!recording_||touched_[idx])return;
    if(recording_->changes.size()>=recordLimit_){
        recording_.reset();touched_.clear();return;
    }
    recording_->changes.push_back({idx,before,{}});
    touched_[idx]=1;
}
std::optional<detail::TiledRaster::Delta> detail::TiledRaster::finishDelta(){
    if(recording_)for(auto& change:recording_->changes)change.after=blocks_[change.index];
    auto result=std::move(recording_);recording_.reset();touched_.clear();return result;
}
void detail::TiledRaster::refreshFlatBlock(std::size_t idx){
    if(!flat_)return;
    int x0=static_cast<int>(idx%columns_)*tileSize,y0=static_cast<int>(idx/columns_)*tileSize;
    int w=std::min(tileSize,width_-x0),h=std::min(tileSize,height_-y0);
    auto& block=blocks_[idx];
    for(int y=0;y<h;++y){
        auto* dest=flat_->data()+static_cast<std::size_t>(y0+y)*width_+x0;
        if(block)std::copy_n(block->pixels.data()+y*tileSize,w,dest);
        else std::fill_n(dest,w,Pixel{});
    }
}
void detail::TiledRaster::applyDelta(const Delta& delta,bool forward){
    if(delta.changes.empty())return;
    if(blocks_.empty())blocks_.resize(static_cast<std::size_t>(columns_)*rows_);
    for(const auto& change:delta.changes){
        auto& block=blocks_[change.index];
        const auto& next=forward?change.after:change.before;
        if(block&&!next)--occupied_;
        if(!block&&next)++occupied_;
        block=next;
        refreshFlatBlock(change.index);
    }
}
detail::TiledRaster detail::TiledRaster::sharedBlocks()const{
    TiledRaster result(width_,height_);result.blocks_=blocks_;result.occupied_=occupied_;return result;
}
void detail::TiledRaster::set(int x,int y,Pixel pixel){
    const bool nonzero=pixel!=Pixel{};
    if(blocks_.empty()){
        if(!nonzero)return;
        blocks_.resize(static_cast<std::size_t>(columns_)*rows_);
    }
    const auto idx=index(x,y),pos=offset(x,y);
    auto& block=blocks_[idx];
    const auto previous=block?block->pixels[pos]:Pixel{};
    if(previous==pixel)return;
    record(idx,block);
    if(!block){
        block=std::make_shared<Block>();++occupied_;
    }else if(block.use_count()!=1)block=std::make_shared<Block>(*block);
    const bool wasNonzero=previous!=Pixel{};
    block->pixels[pos]=pixel;
    if(nonzero&&!wasNonzero)++block->nonzero;
    if(!nonzero&&wasNonzero)--block->nonzero;
    if(!block->nonzero){block.reset();--occupied_;}
    if(flat_)flat_->data()[static_cast<std::size_t>(y)*width_+x]=pixel;
}
void detail::TiledRaster::clear()noexcept{
    blocks_.clear();occupied_=0;
    if(flat_)std::fill_n(flat_->data(),flat_->pixels().size(),Pixel{});
}
std::vector<Rect> detail::TiledRaster::tileBounds()const{
    std::vector<Rect> out;out.reserve(occupied_);
    if(blocks_.empty())return out;
    for(int ty=0;ty<rows_;++ty)for(int tx=0;tx<columns_;++tx){
        if(!blocks_[static_cast<std::size_t>(ty)*columns_+tx])continue;
        out.push_back({tx*tileSize,ty*tileSize,std::min(width_,(tx+1)*tileSize),std::min(height_,(ty+1)*tileSize)});
    }
    return out;
}
const Image& detail::TiledRaster::snapshot()const{
    if(!flat_){
        flat_.emplace(width_,height_);
        for(auto rect:tileBounds())for(int y=rect.y0;y<rect.y1;++y)
            for(int x=rect.x0;x<rect.x1;++x)flat_->data()[static_cast<std::size_t>(y)*width_+x]=at(x,y);
    }
    return *flat_;
}
std::size_t detail::TiledRaster::allocatedBytes()const noexcept{
    return occupied_*tileSize*tileSize*sizeof(Pixel)+(flat_?flat_->pixels().size()*sizeof(Pixel):0);
}
SelectionMask::SelectionMask(int width,int height,std::vector<FillSpan> runs,std::vector<std::uint8_t> coverage):width_(width),height_(height),runs_(std::move(runs)),coverage_(std::move(coverage)){
    if(width<1||width>8192||height<1||height>8192||runs_.size()>maxFillSpans)throw std::invalid_argument("invalid selection dimensions or span count");
    rows_.resize(static_cast<std::size_t>(height)+1);
    FillSpan prev{-1,0,0};
    for(auto run:runs_){
        if(run.y<0||run.y>=height||run.x0<0||run.x0>=run.x1||run.x1>width||
           run.y<prev.y||(run.y==prev.y&&run.x0<prev.x1))throw std::invalid_argument("invalid selection run");
        ++rows_[static_cast<std::size_t>(run.y)+1];pixels_+=static_cast<std::size_t>(run.x1-run.x0);prev=run;
    }
    for(std::size_t i=1;i<rows_.size();++i)rows_[i]+=rows_[i-1];
    if(!coverage_.empty()){
        if(coverage_.size()!=pixels_||pixels_>maxSoftSelectionPixels||
           std::any_of(coverage_.begin(),coverage_.end(),[](auto a){return a==0;}))
            throw std::invalid_argument("invalid selection coverage");
        if(std::all_of(coverage_.begin(),coverage_.end(),[](auto a){return a==255;})){std::vector<std::uint8_t>().swap(coverage_);return;}
        offsets_.reserve(runs_.size());std::uint32_t offset=0;
        for(auto run:runs_){offsets_.push_back(offset);offset+=static_cast<std::uint32_t>(run.x1-run.x0);}
    }
}
std::span<const FillSpan> SelectionMask::row(int y)const noexcept{
    if(y<0||y>=height_)return {};
    return std::span<const FillSpan>(runs_).subspan(rows_[y],rows_[y+1]-rows_[y]);
}
std::uint8_t SelectionMask::coverage(int x,int y)const noexcept{
    auto runs=row(y);auto it=std::lower_bound(runs.begin(),runs.end(),x,[](FillSpan run,int px){return run.x1<=px;});
    if(it==runs.end()||x<it->x0)return 0;
    if(coverage_.empty())return 255;
    return coverage_[offsets_[rows_[static_cast<std::size_t>(y)]+static_cast<std::size_t>(it-runs.begin())]+static_cast<std::size_t>(x-it->x0)];
}
bool SelectionMask::contains(int x,int y)const noexcept{
    auto runs=row(y);auto it=std::lower_bound(runs.begin(),runs.end(),x,[](FillSpan run,int px){return run.x1<=px;});
    return it!=runs.end()&&x>=it->x0;
}
namespace {
struct CoverageBuilder{
    std::vector<FillSpan> runs;
    std::vector<std::uint8_t> values;
    void add(int x,int y,std::uint8_t q){
        if(!q)return;
        if(values.size()>=maxSoftSelectionPixels)throw std::length_error("soft selection area too large");
        if(!runs.empty()&&runs.back().y==y&&runs.back().x1==x)++runs.back().x1;
        else{if(runs.size()>=maxFillSpans)throw std::length_error("selection too fragmented");runs.push_back({y,x,x+1});}
        values.push_back(q);
    }
    SelectionPtr finish(int w,int h){return std::make_shared<SelectionMask>(w,h,std::move(runs),std::move(values));}
};
}
SelectionPtr rectangleSelection(int w,int h,Rect area){
    if(w<1||w>8192||h<1||h>8192)throw std::invalid_argument("invalid selection canvas");
    area.x0=std::clamp(area.x0,0,w);area.x1=std::clamp(area.x1,0,w);
    area.y0=std::clamp(area.y0,0,h);area.y1=std::clamp(area.y1,0,h);
    std::vector<FillSpan> runs;
    if(!area.empty())for(int y=area.y0;y<area.y1;++y)runs.push_back({y,area.x0,area.x1});
    return std::make_shared<SelectionMask>(w,h,std::move(runs));
}
SelectionPtr combineSelection(SelectionPtr current,SelectionPtr incoming,SelectionMode mode){
    if(!incoming||mode<SelectionMode::Replace||mode>SelectionMode::Intersect)throw std::invalid_argument("invalid selection operation");
    if(current&&(current->width()!=incoming->width()||current->height()!=incoming->height()))throw std::invalid_argument("selection canvas mismatch");
    if(mode==SelectionMode::Replace||(!current&&mode==SelectionMode::Add))return incoming;
    if(!current)return std::make_shared<SelectionMask>(incoming->width(),incoming->height(),std::vector<FillSpan>{});
    if(current->hasCoverage()||incoming->hasCoverage()){
        // Compute a binary candidate support, then calculate exact coverage inside it.
        auto a=std::make_shared<SelectionMask>(current->width(),current->height(),current->spans());
        auto b=std::make_shared<SelectionMask>(incoming->width(),incoming->height(),incoming->spans());
        auto support=mode==SelectionMode::Subtract?a:combineSelection(a,b,mode);
        CoverageBuilder out;
        for(auto run:support->spans())for(int x=run.x0;x<run.x1;++x){
            int u=current->coverage(x,run.y),v=incoming->coverage(x,run.y);
            int q=mode==SelectionMode::Add?std::max(u,v):mode==SelectionMode::Intersect?std::min(u,v):std::max(0,u-v);
            out.add(x,run.y,static_cast<std::uint8_t>(q));
        }
        return out.finish(incoming->width(),incoming->height());
    }
    std::vector<FillSpan> result;
    for(int y=0;y<incoming->height();++y){
        auto a=current->row(y),b=incoming->row(y);
        // Sweep ordered endpoints of both masks; adjacent runs are coalesced.
        std::size_t i=0,j=0;bool insideA=false,insideB=false;
        int x=0;
        while(i<2*a.size()||j<2*b.size()){
            int ea=i<2*a.size()?(i%2?a[i/2].x1:a[i/2].x0):incoming->width();
            int eb=j<2*b.size()?(j%2?b[j/2].x1:b[j/2].x0):incoming->width();
            int next=std::min(ea,eb);
            bool keep=mode==SelectionMode::Add?(insideA||insideB):mode==SelectionMode::Subtract?(insideA&&!insideB):(insideA&&insideB);
            if(keep&&x<next){
                if(!result.empty()&&result.back().y==y&&result.back().x1==x)result.back().x1=next;
                else{if(result.size()>=maxFillSpans)throw std::length_error("selection too fragmented");result.push_back({y,x,next});}
            }
            if(i<2*a.size()&&ea==next){insideA=!insideA;++i;}
            if(j<2*b.size()&&eb==next){insideB=!insideB;++j;}
            x=next;
        }
    }
    return std::make_shared<SelectionMask>(incoming->width(),incoming->height(),std::move(result));
}
SelectionPtr invertSelection(const SelectionMask& mask){
    auto full=rectangleSelection(mask.width(),mask.height(),{0,0,mask.width(),mask.height()});
    // Alias for the duration of this synchronous operation; result owns its runs.
    SelectionPtr view(&mask,[](const SelectionMask*){});
    return combineSelection(std::move(full),std::move(view),SelectionMode::Subtract);
}
namespace {
SelectionPtr growMask(const SelectionMask& mask,int radius){
    std::vector<FillSpan> result;
    auto bounds=selectionBounds(mask);
    if(bounds.empty())return rectangleSelection(mask.width(),mask.height(),{});
    std::vector<int> reach(radius+1);
    for(int i=0;i<=radius;++i)reach[i]=static_cast<int>(std::floor(std::sqrt(radius*radius-i*i)));
    std::vector<std::pair<int,int>> intervals;
    for(int y=std::max(0,bounds.y0-radius);y<std::min(mask.height(),bounds.y1+radius);++y){
        intervals.clear();
        for(int sy=std::max(0,y-radius);sy<=std::min(mask.height()-1,y+radius);++sy){
            int dx=reach[std::abs(sy-y)];
            for(auto run:mask.row(sy))intervals.emplace_back(std::max(0,run.x0-dx),std::min(mask.width(),run.x1+dx));
        }
        std::sort(intervals.begin(),intervals.end());
        for(auto [x0,x1]:intervals){
            if(!result.empty()&&result.back().y==y&&x0<=result.back().x1)result.back().x1=std::max(result.back().x1,x1);
            else{
                if(result.size()>=maxFillSpans)throw std::length_error("refined selection too fragmented");
                result.push_back({y,x0,x1});
            }
        }
    }
    return std::make_shared<SelectionMask>(mask.width(),mask.height(),std::move(result));
}
SelectionPtr shrinkMask(const SelectionMask& mask,int radius){
    // Outside the artwork is unselected; strip the canvas edge as well as holes.
    auto inner=rectangleSelection(mask.width(),mask.height(),{radius,radius,mask.width()-radius,mask.height()-radius});
    if(!inner->pixelCount()||!mask.pixelCount())return rectangleSelection(mask.width(),mask.height(),{});
    auto outside=invertSelection(mask);
    auto grown=growMask(*outside,radius);
    return combineSelection(std::move(inner),std::move(grown),SelectionMode::Subtract);
}
}
SelectionPtr refineSelection(const SelectionMask& mask,SelectionRefinement operation,int radius){
    if(radius<1||radius>32||operation<SelectionRefinement::Grow||operation>SelectionRefinement::Smooth)
        throw std::invalid_argument("invalid selection refinement");
    if(mask.hasCoverage()){
        SelectionMask support(mask.width(),mask.height(),mask.spans());
        return refineSelection(support,operation,radius);
    }
    if(operation==SelectionRefinement::Grow)return growMask(mask,radius);
    if(operation==SelectionRefinement::Shrink)return shrinkMask(mask,radius);
    // Opening removes small protrusions; closing fills narrow gaps. Mask remains binary.
    auto opened=growMask(*shrinkMask(mask,radius),radius);
    return shrinkMask(*growMask(*opened,radius),radius);
}
SelectionPtr featherSelection(const SelectionMask& mask,int radius){
    if(radius<1||radius>32)throw std::invalid_argument("invalid feather radius");
    auto b=selectionBounds(mask);int w=mask.width(),h=mask.height();
    if(b.empty())return rectangleSelection(w,h,{});
    Rect area=intersect({b.x0-radius,b.y0-radius,b.x1+radius,b.y1+radius},{0,0,w,h});
    if(static_cast<std::size_t>(area.width())*area.height()>maxSoftSelectionPixels)throw std::length_error("soft selection area too large");
    int width=area.width(),height=area.height(),size=2*radius+1,divisor=size*size;
    std::vector<std::uint16_t> horizontal(static_cast<std::size_t>(width)*height);
    for(int y=area.y0;y<area.y1;++y){
        int sum=0;for(int x=area.x0-radius;x<=area.x0+radius;++x)sum+=mask.coverage(x,y);
        for(int x=area.x0;x<area.x1;++x){
            horizontal[static_cast<std::size_t>(y-area.y0)*width+x-area.x0]=static_cast<std::uint16_t>(sum);
            sum+=mask.coverage(x+radius+1,y)-mask.coverage(x-radius,y);
        }
    }
    std::vector<int> vertical(width);CoverageBuilder out;
    auto rowAdd=[&](int y,int direction){
        if(y<0||y>=height)return;
        for(int x=0;x<width;++x)vertical[x]+=direction*horizontal[static_cast<std::size_t>(y)*width+x];
    };
    for(int y=0;y<=radius;++y)rowAdd(y,1);
    for(int y=0;y<height;++y){
        for(int x=0;x<width;++x)out.add(x+area.x0,y+area.y0,static_cast<std::uint8_t>((vertical[x]+divisor/2)/divisor));
        rowAdd(y-radius,-1);rowAdd(y+radius+1,1);
    }
    return out.finish(w,h);
}
Rect selectionBounds(const SelectionMask& mask)noexcept{
    Rect r{};for(auto run:mask.spans())r=unite(r,{run.x0,run.y,run.x1,run.y+1});return r;
}
SelectionPtr polygonSelection(int w,int h,std::span<const Point> polygon){
    if(w<1||w>8192||h<1||h>8192||polygon.size()>4096)throw std::invalid_argument("invalid lasso");
    for(auto p:polygon)if(!std::isfinite(p.x)||!std::isfinite(p.y)||p.x<0||p.y<0||p.x>w||p.y>h)throw std::invalid_argument("invalid lasso point");
    std::vector<FillSpan> runs;
    if(polygon.size()>=3){
        float minY=polygon.front().y,maxY=minY;
        for(auto p:polygon){minY=std::min(minY,p.y);maxY=std::max(maxY,p.y);}
        std::vector<double> crossings;crossings.reserve(polygon.size());
        for(int y=std::max(0,static_cast<int>(std::floor(minY)));y<std::min(h,static_cast<int>(std::ceil(maxY)));++y){
            crossings.clear();double scan=y+.5;
            for(std::size_t i=0,j=polygon.size()-1;i<polygon.size();j=i++){
                auto a=polygon[j],b=polygon[i];
                if((a.y>scan)==(b.y>scan))continue;
                crossings.push_back(a.x+(scan-a.y)*(b.x-a.x)/(b.y-a.y));
            }
            std::sort(crossings.begin(),crossings.end());
            for(std::size_t i=1;i<crossings.size();i+=2){
                int x0=std::clamp(static_cast<int>(std::ceil(crossings[i-1]-.5)),0,w),x1=std::clamp(static_cast<int>(std::ceil(crossings[i]-.5)),0,w);
                if(x0>=x1)continue;
                if(!runs.empty()&&runs.back().y==y&&runs.back().x1==x0)runs.back().x1=x1;
                else{if(runs.size()>=maxFillSpans)throw std::length_error("lasso too fragmented");runs.push_back({y,x0,x1});}
            }
        }
    }
    return std::make_shared<SelectionMask>(w,h,std::move(runs));
}
SelectionPtr transformedSelection(const SelectionMask& mask,SelectionTransform t){
    TransformMap mapping(mask,t);auto area=mapping.destination(mask.width(),mask.height());
    std::vector<FillSpan> runs;
    if(mask.hasCoverage()){
        CoverageBuilder out;
        for(int y=area.y0;y<area.y1;++y)for(int x=area.x0;x<area.x1;++x){
            double q=0;
            if(mapping.t.sampling==TransformSampling::Nearest||mapping.integerTranslation()){
                auto [sx,sy]=mapping.inverse(x,y);q=mask.coverage(sx,sy);
            }else mapping.bilinear(x,y,[&](int sx,int sy,double weight){q+=weight*mask.coverage(sx,sy);});
            out.add(x,y,static_cast<std::uint8_t>(std::clamp(std::lround(q),0l,255l)));
        }
        return out.finish(mask.width(),mask.height());
    }
    // Integer moves preserve exact pixels and run lengths, without scanning the canvas.
    if(mapping.integerTranslation()){
        int dx=static_cast<int>(mapping.t.dx),dy=static_cast<int>(mapping.t.dy);
        for(auto run:mask.spans()){
            int y=run.y+dy,x0=std::max(0,run.x0+dx),x1=std::min(mask.width(),run.x1+dx);
            if(y>=0&&y<mask.height()&&x0<x1)runs.push_back({y,x0,x1});
        }
        return std::make_shared<SelectionMask>(mask.width(),mask.height(),std::move(runs));
    }
    auto contains=[&](int x,int y){
        if(mapping.t.sampling==TransformSampling::Nearest){auto [sx,sy]=mapping.inverse(x,y);return mask.contains(sx,sy);}
        double coverage=0;mapping.bilinear(x,y,[&](int sx,int sy,double weight){if(mask.contains(sx,sy))coverage+=weight;});
        return coverage>=.5/255;
    };
    for(int y=area.y0;y<area.y1;++y)for(int x=area.x0;x<area.x1;){
        if(!contains(x,y)){++x;continue;}
        int start=x++;while(x<area.x1&&contains(x,y))++x;
        if(runs.size()>=maxFillSpans)throw std::length_error("transformed selection too fragmented");
        runs.push_back({y,start,x});
    }
    return std::make_shared<SelectionMask>(mask.width(),mask.height(),std::move(runs));
}
std::vector<Point> transformOutline(const SelectionMask& mask,SelectionTransform t){
    TransformMap m(mask,t);auto b=m.source;if(b.empty())return {};
    auto a=m.forward(b.x0,b.y0);
    return {a,m.forward(b.x1,b.y0),m.forward(b.x1,b.y1),m.forward(b.x0,b.y1),a};
}
SelectionTransform dragTransformHandle(const SelectionMask& mask,SelectionTransform initial,TransformHandle handle,Point start,Point current){
    TransformMap m(mask,initial);auto t=m.t;
    if(m.source.empty()||!std::isfinite(start.x)||!std::isfinite(start.y)||!std::isfinite(current.x)||!std::isfinite(current.y))
        throw std::invalid_argument("invalid transform handle");
    if(handle==TransformHandle::Rotate){
        auto angle=[&](Point p){return std::atan2(p.y-m.cy-t.dy,p.x-m.cx-t.dx);};
        if(std::hypot(current.x-m.cx-t.dx,current.y-m.cy-t.dy)>.01)
            t.angle=static_cast<float>(std::remainder(t.angle+(angle(current)-angle(start))*180/3.14159265358979323846,360.0));
    }else{
        if(handle<TransformHandle::TopLeft||handle>TransformHandle::BottomLeft)throw std::invalid_argument("invalid transform handle");
        double dx=current.x-start.x,dy=current.y-start.y;
        double signX=(handle==TransformHandle::TopLeft||handle==TransformHandle::BottomLeft)?-1:1;
        double signY=(handle==TransformHandle::TopLeft||handle==TransformHandle::TopRight)?-1:1;
        t.scaleX=static_cast<float>(std::clamp(t.scaleX+signX*(dx*m.c+dy*m.s)*2/m.source.width(),.1,4.));
        t.scaleY=static_cast<float>(std::clamp(t.scaleY+signY*(-dx*m.s+dy*m.c)*2/m.source.height(),.1,4.));
    }
    return t;
}
Layer::Layer(int w,int h,Blend b):raster_(w,h),blend_(b){changed();}
const Image& Layer::raster()const{return raster_.snapshot();}
Pixel Layer::pixelAt(int x,int y)const{
    if(x<0||y<0||x>=raster_.width()||y>=raster_.height())throw std::out_of_range("pixel outside layer");
    return raster_.at(x,y);
}
std::size_t Layer::allocatedRasterBytes()const noexcept{return raster_.allocatedBytes();}
void Layer::changed() noexcept{revision_=avatar::revision();}
void Layer::setTint(std::optional<Pixel> color)noexcept{
    if(color)color->a=255;
    if(tint_!=color){tint_=color;changed();}
}
void Layer::clearPainting(){
    cancelStroke();history_.clear();redo_.clear();historyCache_.clear();historyBytes_=0;
    committedPoints_=committedFillSpans_=0;raster_.clear();affected_={};activeBefore_={};changed();
}
void Layer::setOpacity(float value){value=unit(value);if(opacity_!=value){opacity_=value;changed();}}
void Layer::setBlur(float value){value=unit(value);if(blur_!=value){blur_=value;changed();}}
void Layer::setBlend(Blend value) noexcept{if(blend_!=value){blend_=value;changed();}}
void Layer::setVisible(bool value) noexcept{if(visible_!=value){visible_=value;changed();}}
void Layer::include(const Brush& brush,Point point,const StrokeSymmetry* symmetry){
    symmetricPoints(point,symmetry,[&](Point p,bool,bool){
    const float radius=(std::max(.5f,brush.size*.5f)+.5f)*tipExtent(brush)+2;
    Rect region{std::max(0,static_cast<int>(std::floor(p.x-radius))),std::max(0,static_cast<int>(std::floor(p.y-radius))),
                std::min(raster_.width(),static_cast<int>(std::ceil(p.x+radius+1))),
                std::min(raster_.height(),static_cast<int>(std::ceil(p.y+radius+1)))};
    if(!region.empty())affected_=unite(affected_,region);
    });
}
void Layer::include(const Stroke& stroke){
    if(stroke.surface)affected_=unite(affected_,stroke.surface->area);
    if(stroke.eraseSelection)affected_=unite(affected_,selectionBounds(*stroke.selection));
    if(stroke.patch)affected_=unite(affected_,patchRegion(*stroke.patch,raster_.width(),raster_.height()));
    if(stroke.transform){
        TransformMap mapping(*stroke.selection,*stroke.transform);
        affected_=unite(affected_,mapping.source);
        affected_=unite(affected_,mapping.destination(raster_.width(),raster_.height()));
    }
    for(auto p:stroke.points)include(stroke.brush,p,stroke.symmetry?&*stroke.symmetry:nullptr);
    for(auto run:stroke.fill)affected_=unite(affected_,{run.x0,run.y,run.x1,run.y+1});
}
void Layer::setHistoryCacheBudget(std::size_t bytes){
    if(active_)throw std::logic_error("stroke active");
    historyBudget_=bytes;trimHistoryCache();
}
void Layer::trimHistoryCacheTo(std::size_t bytes){
    const auto active=raster_.recordingBytes();
    while(!historyCache_.empty()&&(!bytes||active>bytes||historyBytes_>bytes-active)){
        auto it=historyCache_.begin();
        historyBytes_-=it->second.delta.bytes();historyCache_.erase(it);
    }
}
void Layer::trimHistoryCache(){
    while(!historyCache_.empty()&&(!historyBudget_||historyBytes_>historyBudget_-raster_.recordingBytes())){
        auto it=historyCache_.begin();
        historyBytes_-=it->second.delta.bytes();historyCache_.erase(it);
    }
}
void Layer::beginDelta(){activeBefore_=affected_;raster_.beginDelta(historyBudget_);}
void Layer::discardRedoDeltas(std::size_t index){
    auto it=historyCache_.lower_bound(index);
    while(it!=historyCache_.end()){
        historyBytes_-=it->second.delta.bytes();it=historyCache_.erase(it);
    }
}
void Layer::remember(std::size_t index,std::optional<detail::TiledRaster::Delta> delta,Rect before){
    if(!delta||!historyBudget_)return;
    auto cost=delta->bytes();
    if(cost>historyBudget_)return;
    auto it=historyCache_.find(index);
    if(it!=historyCache_.end()){historyBytes_-=it->second.delta.bytes();historyCache_.erase(it);}
    // Evict oldest cached operations before adding the new one.
    while(!historyCache_.empty()&&historyBytes_>historyBudget_-cost){
        auto first=historyCache_.begin();historyBytes_-=first->second.delta.bytes();historyCache_.erase(first);
    }
    historyCache_.emplace(index,CachedDelta{std::move(*delta),before,affected_});
    historyBytes_+=cost;
}
void Layer::checkSelectionBudget(const SelectionPtr& selection)const{
    if(!selection)return;
    std::vector<const SelectionMask*> seen;std::size_t count=0,bytes=selection->coverageBytes();
    for(const auto& stroke:history_){
        auto p=stroke.selection.get();if(!p||p==selection.get()||std::find(seen.begin(),seen.end(),p)!=seen.end())continue;
        seen.push_back(p);count+=p->spans().size();bytes+=p->coverageBytes();
    }
    if(bytes>maxLayerSelectionCoverage)throw std::length_error("layer selection coverage memory limit");
    if(count+selection->spans().size()>maxLayerFillSpans)throw std::length_error("layer selection history full");
}
void Layer::beginStroke(Brush brush,Point point,SelectionPtr selection,std::optional<StrokeSymmetry> symmetry){
    if(active_)throw std::logic_error("stroke already active");
    Stroke s{brush,{point},{},std::move(selection)};s.symmetry=symmetry;validate(s,raster_.width(),raster_.height());
    checkSelectionBudget(s.selection);
    std::size_t n=committedPoints_+1;
    if(history_.size()>=maxStrokes||n>maxPoints)throw std::length_error("layer painting history full");
    beginDelta();active_=std::move(s);
    stamp(raster_,active_->brush,active_->points.front(),active_->selection.get(),active_->symmetry?&*active_->symmetry:nullptr);include(active_->brush,active_->points.front(),active_->symmetry?&*active_->symmetry:nullptr);trimHistoryCache();changed();
}
void Layer::appendPoint(Point point){appendPoints({&point,1});}
void Layer::appendPoints(std::span<const Point> points){
    if(!active_)throw std::logic_error("no active stroke");
    // Validate the entire batch and count unique consecutive samples before changing pixels.
    auto same=[](Point a,Point b){return a.x==b.x&&a.y==b.y&&a.pressure==b.pressure;};
    Point prev=active_->points.back();std::size_t count=0;
    for(auto p:points){
        p=checkedPoint(p,raster_.width(),raster_.height());
        if(!same(prev,p)){++count;prev=p;}
    }
    if(!count)return;
    if(count>maxPoints-committedPoints_-active_->points.size())throw std::length_error("layer painting history full");
    auto& samples=active_->points;
    if(samples.size()+count>samples.capacity())
        samples.reserve(std::min(maxPoints,std::max(samples.size()+count,samples.capacity()*2)));
    prev=samples.back();
    for(auto p:points){
        p=checkedPoint(p,raster_.width(),raster_.height());
        if(same(prev,p))continue;
        samples.push_back(p);segment(raster_,active_->brush,prev,p,active_->selection.get(),active_->symmetry?&*active_->symmetry:nullptr);include(active_->brush,p,active_->symmetry?&*active_->symmetry:nullptr);prev=p;
    }
    trimHistoryCache();changed();
}
void Layer::endStroke(){
    if(!active_)throw std::logic_error("no active stroke");
    auto index=history_.size();
    history_.push_back(std::move(*active_));committedPoints_+=history_.back().points.size();active_.reset();
    redo_.clear();discardRedoDeltas(index);
    remember(index,raster_.finishDelta(),activeBefore_);
}
void Layer::cancelStroke(){
    if(!active_)return;
    active_.reset();
    if(auto delta=raster_.finishDelta()){
        raster_.applyDelta(*delta,false);affected_=activeBefore_;
        ++historyStats_.cachedCancel;changed();
    }else{++historyStats_.replayedCancel;rebuild();}
}
std::optional<SurfaceEditBase> Layer::prepareSurfaceEdit()const{
    if(!canEditLastSurface())return {};
    const auto index=history_.size()-1;
    if(auto it=historyCache_.find(index);it!=historyCache_.end()){
        auto base=raster_.sharedBlocks();base.applyDelta(it->second.delta,false);
        return SurfaceEditBase(std::move(base),it->second.before,revision_);
    }
    // The base is replayed at most once per edit session when its delta was evicted.
    Layer reconstructed(raster_.width(),raster_.height(),blend_);
    for(std::size_t i=0;i<index;++i){rasterize(reconstructed.raster_,history_[i]);reconstructed.include(history_[i]);}
    return SurfaceEditBase(std::move(reconstructed.raster_),reconstructed.affected_,revision_);
}
bool Layer::replaceLastSurface(const SurfaceEditBase& base,SurfaceStyle style,Point start,Point end){
    if(!canEditLastSurface()||base.revision_!=revision_)return false;
    Stroke updated;updated.selection=history_.back().selection;
    updated.surface.emplace(SurfacePaint{std::move(style),start,end,history_.back().surface->area});
    validate(updated,raster_.width(),raster_.height());
    // Prepare the new pixels and delta first; the original history stays intact if validation or rendering fails.
    auto fresh=base.raster_.sharedBlocks();fresh.beginDelta(historyBudget_);
    rasterize(fresh,updated);auto delta=fresh.finishDelta();
    const auto index=history_.size()-1;
    raster_=std::move(fresh);history_.back()=std::move(updated);affected_=base.bounds_;include(history_.back());
    redo_.clear();discardRedoDeltas(index);remember(index,std::move(delta),base.bounds_);changed();return true;
}
bool Layer::transformSelection(SelectionPtr selection,SelectionTransform transform){
    if(!selection||!selection->pixelCount())return false;
    if(active_)throw std::logic_error("stroke active");
    if(selection->width()!=raster_.width()||selection->height()!=raster_.height())throw std::invalid_argument("selection canvas mismatch");
    transform=checkedTransform(transform);
    if(transform.dx==0&&transform.dy==0&&transform.angle==0&&transform.scaleX==1&&transform.scaleY==1)return false;
    bool painted=false;
    for(auto run:selection->spans()){
        for(int x=run.x0;x<run.x1;++x)if(raster_.at(x,run.y).a){painted=true;break;}
        if(painted)break;
    }
    if(!painted)return false;
    Stroke operation;operation.selection=std::move(selection);operation.transform=transform;
    paint(std::move(operation));return true;
}
Image Layer::previewTransform(SelectionPtr selection,SelectionTransform transform,const std::function<Image()>& render){
    if(active_)throw std::logic_error("stroke active");
    if(!selection||!selection->pixelCount())return render();
    Stroke operation;operation.selection=std::move(selection);operation.transform=transform;
    validate(operation,raster_.width(),raster_.height());
    // Sparse blocks are shared copy-on-write; no history or redo entries are touched.
    auto original=raster_;auto before=affected_;
    try{
        rasterize(raster_,operation);include(operation);changed();
        auto image=render();
        raster_=std::move(original);affected_=before;changed();return image;
    }catch(...){raster_=std::move(original);affected_=before;changed();throw;}
}
SelectionPtr Layer::selectAlpha()const{
    if(active_)throw std::logic_error("stroke active");
    CoverageBuilder out;
    for(int y=affected_.y0;y<affected_.y1;++y)for(int x=affected_.x0;x<affected_.x1;++x)
        out.add(x,y,raster_.at(x,y).a);
    return out.finish(raster_.width(),raster_.height());
}
bool Layer::eraseSelected(SelectionPtr selection){
    if(active_)throw std::logic_error("stroke active");
    if(!selection||!selection->pixelCount())return false;
    if(selection->width()!=raster_.width()||selection->height()!=raster_.height())throw std::invalid_argument("selection canvas mismatch");
    bool changed=false;
    for(auto run:selection->spans()){
        for(int x=run.x0;x<run.x1;++x){
            unsigned a=raster_.at(x,run.y).a,q=selection->hasCoverage()?selection->coverage(x,run.y):255;
            if((a*q+127)/255){changed=true;break;}
        }
        if(changed)break;
    }
    if(!changed)return false;
    Stroke s;s.selection=std::move(selection);s.eraseSelection=true;paint(std::move(s));return true;
}
std::optional<RasterPatch> Layer::copySelection(SelectionPtr selection)const{
    if(active_)throw std::logic_error("stroke active");
    if(selection&&(selection->width()!=raster_.width()||selection->height()!=raster_.height()))
        throw std::invalid_argument("selection canvas mismatch");
    if(!selection)selection=rectangleSelection(raster_.width(),raster_.height(),affected_);
    Rect bounds{};
    for(auto run:selection->spans()){
        if(run.y<affected_.y0||run.y>=affected_.y1)continue;
        for(int x=std::max(run.x0,affected_.x0);x<std::min(run.x1,affected_.x1);++x)
            if((static_cast<unsigned>(raster_.at(x,run.y).a)*(selection->hasCoverage()?selection->coverage(x,run.y):255)+127)/255)bounds=unite(bounds,{x,run.y,x+1,run.y+1});
    }
    if(bounds.empty())return {};
    if(static_cast<std::size_t>(bounds.width())*bounds.height()>maxPatchPixels)throw std::length_error("copied paint area too large");
    Image crop(bounds.width(),bounds.height());
    for(int y=bounds.y0;y<bounds.y1;++y)for(auto run:selection->row(y))
        for(int x=std::max(run.x0,bounds.x0);x<std::min(run.x1,bounds.x1);++x)
        {
            auto p=raster_.at(x,y);p.a=static_cast<std::uint8_t>((static_cast<unsigned>(p.a)*(selection->hasCoverage()?selection->coverage(x,y):255)+127)/255);
            crop.at(x-bounds.x0,y-bounds.y0)=p.a?p:Pixel{};
        }
    return RasterPatch{std::make_shared<const Image>(std::move(crop)),bounds.x0,bounds.y0};
}
bool Layer::pastePatch(RasterPatch patch){
    if(active_)throw std::logic_error("stroke active");
    if(!patch.image)return false;
    if(patch.x<-8192||patch.x>8192||patch.y<-8192||patch.y>8192||patch.image->pixels().size()>maxPatchPixels)
        throw std::invalid_argument("invalid raster patch");
    auto area=patchRegion(patch,raster_.width(),raster_.height());
    if(area.empty())return false;
    bool visible=false;
    for(int y=area.y0;y<area.y1&&!visible;++y)
        for(int x=area.x0;x<area.x1;++x)if(patch.image->at(x-patch.x,y-patch.y).a){visible=true;break;}
    if(!visible)return false;
    Stroke s;s.patch=std::move(patch);paint(std::move(s));return true;
}
std::size_t Layer::rasterPatchBytes()const noexcept{
    // Fixed array avoids allocating from the noexcept memory-statistics path.
    std::array<const Image*,maxStrokes> seen{};std::size_t n=0,bytes=0;
    auto add=[&](const std::vector<Stroke>& strokes){
        for(const auto& s:strokes)if(s.patch){
            const auto* image=s.patch->image.get();
            if(std::find(seen.begin(),seen.begin()+n,image)==seen.begin()+n){
                if(n<seen.size())seen[n++]=image;
                bytes+=image->pixels().size()*sizeof(Pixel);
            }
        }
    };
    add(history_);add(redo_);return bytes;
}
std::size_t Layer::selectionCoverageBytes()const noexcept{
    std::array<const SelectionMask*,maxStrokes+1> seen{};std::size_t n=0,bytes=0;
    auto add=[&](const Stroke& s){
        auto* mask=s.selection.get();if(!mask||!mask->hasCoverage())return;
        if(std::find(seen.begin(),seen.begin()+n,mask)==seen.begin()+n){
            if(n<seen.size())seen[n++]=mask;
            bytes+=mask->coverageBytes();
        }
    };
    for(const auto& s:history_)add(s);
    for(const auto& s:redo_)add(s);
    if(active_)add(*active_);
    return bytes;
}
void Layer::checkPatchBudget(const std::optional<RasterPatch>& patch)const{
    if(!patch)return;
    std::array<const Image*,maxStrokes+1> seen{};std::size_t n=1,bytes=patch->image->pixels().size()*sizeof(Pixel);
    seen[0]=patch->image.get();
    for(const auto& s:history_)if(s.patch){
        const auto* image=s.patch->image.get();
        if(std::find(seen.begin(),seen.begin()+n,image)==seen.begin()+n){
            seen[n++]=image;bytes+=image->pixels().size()*sizeof(Pixel);
        }
    }
    if(bytes>maxLayerPatchBytes)throw std::length_error("layer raster patch memory limit");
}
void Layer::paint(Stroke s) {
    if(active_)throw std::logic_error("stroke already active");
    validate(s,raster_.width(),raster_.height());checkSelectionBudget(s.selection);checkPatchBudget(s.patch);
    std::size_t points=s.points.size()+committedPoints_;
    if(history_.size()>=maxStrokes||points>maxPoints||s.fill.size()>maxLayerFillSpans-committedFillSpans_) throw std::length_error("layer painting history full");
    const auto index=history_.size();
    beginDelta();
    history_.push_back(std::move(s));
    redo_.clear();discardRedoDeltas(index);
    committedPoints_=points;committedFillSpans_+=history_.back().fill.size();
    rasterize(raster_,history_.back());
    include(history_.back());
    remember(index,raster_.finishDelta(),activeBefore_);changed();
}
void Layer::rebuild() {
    raster_.clear();affected_={};
    for(const auto& s:history_){rasterize(raster_,s);include(s);}
    changed();
}
bool Layer::undo(){
    if(active_)throw std::logic_error("stroke active");
    if(history_.empty())return false;
    auto index=history_.size()-1;
    const auto points=history_.back().points.size();
    committedFillSpans_-=history_.back().fill.size();
    redo_.push_back(std::move(history_.back()));history_.pop_back();committedPoints_-=points;
    if(auto it=historyCache_.find(index);it!=historyCache_.end()){
        raster_.applyDelta(it->second.delta,false);affected_=it->second.before;
        ++historyStats_.cachedUndo;changed();
    }else{++historyStats_.replayedUndo;rebuild();}
    return true;
}
bool Layer::redo(){
    if(active_)throw std::logic_error("stroke active");
    if(redo_.empty())return false;
    auto index=history_.size();
    history_.push_back(std::move(redo_.back()));redo_.pop_back();committedPoints_+=history_.back().points.size();committedFillSpans_+=history_.back().fill.size();
    if(auto it=historyCache_.find(index);it!=historyCache_.end()){
        raster_.applyDelta(it->second.delta,true);affected_=it->second.after;
        ++historyStats_.cachedRedo;
    }else{
        beginDelta();rasterize(raster_,history_.back());
        include(history_.back());
        remember(index,raster_.finishDelta(),activeBefore_);++historyStats_.replayedRedo;
    }
    changed();return true;
}
std::vector<FillSpan> findFillSpans(const Image& image,std::span<const std::uint8_t> mask,int x,int y,int tolerance,bool contiguous){
    const int w=image.width(),h=image.height();
    if(!mask.empty()&&mask.size()!=image.pixels().size())throw std::invalid_argument("invalid fill mask");
    if(tolerance<0||tolerance>255)throw std::invalid_argument("invalid fill tolerance");
    if(x<0||x>=w||y<0||y>=h)return {};
    const auto seedIndex=static_cast<std::size_t>(y)*w+x;
    const auto seed=image.pixels()[seedIndex];
    if(!seed.a||(!mask.empty()&&!mask[seedIndex]))return {};
    std::vector<FillSpan> spans;
    auto matches=[&](int px,int py){
        auto i=static_cast<std::size_t>(py)*w+px;auto p=image.pixels()[i];
        if(!p.a||(!mask.empty()&&!mask[i]))return false;
        auto diff=[](int a,int b){return std::abs(a-b);};
        return std::max({diff(p.r,seed.r),diff(p.g,seed.g),diff(p.b,seed.b),diff(p.a,seed.a)})<=tolerance;
    };
    auto add=[&](int py,int a,int b){
        if(spans.size()>=maxFillSpans)throw std::length_error("fill region too fragmented");
        spans.push_back({py,a,b});
    };
    if(!contiguous){
        for(int py=0;py<h;++py)for(int px=0;px<w;){
            if(!matches(px,py)){++px;continue;}
            int a=px++;while(px<w&&matches(px,py))++px;add(py,a,px);
        }
        return spans;
    }
    std::vector<std::uint8_t> visited(image.pixels().size());
    auto available=[&](int px,int py){return !visited[static_cast<std::size_t>(py)*w+px]&&matches(px,py);};
    auto expand=[&](int px,int py){
        int a=px,b=px+1;
        while(a>0&&available(a-1,py))--a;
        while(b<w&&available(b,py))++b;
        add(py,a,b);
        std::fill_n(visited.data()+static_cast<std::size_t>(py)*w+a,b-a,std::uint8_t{1});
        return b;
    };
    expand(x,y);
    for(std::size_t i=0;i<spans.size();++i){
        auto run=spans[i];
        for(int py:{run.y-1,run.y+1}){
            if(py<0||py>=h)continue;
            for(int px=run.x0;px<run.x1;){
                if(available(px,py))px=expand(px,py);else ++px;
            }
        }
    }
    std::sort(spans.begin(),spans.end(),[](FillSpan a,FillSpan b){return a.y<b.y||(a.y==b.y&&a.x0<b.x0);});
    return spans;
}
Image Piece::fillReference(Channel channel)const{
    Image reference=source_;auto current=layers_.find(channel);
    if(current!=layers_.end()){
        const auto& overlay=current->second;
        for(auto tile:overlay.raster_.tileBounds())for(int py=tile.y0;py<tile.y1;++py)for(int px=tile.x0;px<tile.x1;++px){
            auto& p=reference.at(px,py);if(p.a)p=over(p,overlay.raster_.at(px,py),1);
        }
    }
    return reference;
}
SelectionPtr Piece::selectRegion(Channel channel,int x,int y,int tolerance,bool contiguous)const{
    return std::make_shared<SelectionMask>(source_.width(),source_.height(),findFillSpans(fillReference(channel),editableMask_,x,y,tolerance,contiguous));
}
bool Piece::paintSurface(Channel channel,SurfaceStyle style,Point start,Point end,SelectionPtr selection){
    auto current=layers_.find(channel);
    if(current!=layers_.end()&&(!current->second.visible()||current->second.strokeActive()))return false;
    style=checkedSurfaceStyle(std::move(style));
    start=checkedPoint(start,source_.width(),source_.height());end=checkedSurfaceEnd(start,end);
    if(!style.opacity||(style.mode!=SurfaceMode::ImagePattern&&!style.first.a&&!style.second.a)||
       sourceBounds_.empty()||std::hypot(end.x-start.x,end.y-start.y)<.01f)return false;
    if(selection&&(selection->width()!=source_.width()||selection->height()!=source_.height()))
        throw std::invalid_argument("surface selection canvas mismatch");
    if(!surfaceMask_){
        std::vector<FillSpan> spans;
        auto supported=[&](int x,int y){
            auto i=static_cast<std::size_t>(y)*source_.width()+x;
            return source_.pixels()[i].a&&(editableMask_.empty()||editableMask_[i]);
        };
        for(int y=sourceBounds_.y0;y<sourceBounds_.y1;++y){
            int x=sourceBounds_.x0;
            while(x<sourceBounds_.x1){
                while(x<sourceBounds_.x1&&!supported(x,y))++x;
                int left=x;
                while(x<sourceBounds_.x1&&supported(x,y))++x;
                if(left<x){if(spans.size()>=maxFillSpans)throw std::length_error("surface silhouette too fragmented");spans.push_back({y,left,x});}
            }
        }
        surfaceMask_=std::make_shared<SelectionMask>(source_.width(),source_.height(),std::move(spans));
    }
    auto mask=selection?combineSelection(surfaceMask_,std::move(selection),SelectionMode::Intersect):surfaceMask_;
    if(!mask->pixelCount())return false;
    Stroke stroke;stroke.selection=mask;stroke.surface=SurfacePaint{std::move(style),start,end,selectionBounds(*mask)};
    layer(channel).paint(std::move(stroke));return true;
}
bool Piece::floodFill(Channel channel,int x,int y,Pixel color,FillOptions options,SelectionPtr selection){
    if(x<0||x>=source_.width()||y<0||y>=source_.height())return false;
    options.opacity=unit(options.opacity);
    if(!options.opacity||!color.a)return false;
    auto current=layers_.find(channel);
    if(current!=layers_.end()&&(!current->second.visible()||current->second.strokeActive()))return false;
    std::vector<std::uint8_t> clippedMask;
    std::span<const std::uint8_t> mask=editableMask_;
    if(selection){
        if(selection->width()!=source_.width()||selection->height()!=source_.height())throw std::invalid_argument("selection canvas mismatch");
        if(!selection->contains(x,y))return false;
        clippedMask.resize(source_.pixels().size());
        for(auto run:selection->spans()){
            auto start=static_cast<std::size_t>(run.y)*source_.width()+run.x0;
            auto count=run.x1-run.x0;
            if(mask.empty())std::fill_n(clippedMask.data()+start,count,std::uint8_t{255});
            else std::copy_n(mask.data()+start,count,clippedMask.data()+start);
        }
        mask=clippedMask;
    }
    auto spans=findFillSpans(fillReference(channel),mask,x,y,options.tolerance,options.contiguous);
    if(spans.empty())return false;
    Brush brush;brush.color=color;brush.flow=options.opacity;brush.erase=options.erase;brush.usePressure=false;
    layer(channel).paint({brush,{},std::move(spans),selection&&selection->hasCoverage()?selection:SelectionPtr{}});return true;
}
Piece::Piece(Image source,std::vector<std::uint8_t> mask):source_(std::move(source)),editableMask_(std::move(mask)){
    validateMask(source_,editableMask_);
    sourceBounds_=source_.alphaBounds();sourceRevision_=avatar::revision();
}
void Piece::setEditableMask(std::vector<std::uint8_t> mask){
    validateMask(source_,mask);editableMask_=std::move(mask);surfaceMask_.reset();weaveRevision_=avatar::revision();
}
Layer& Piece::layer(Channel ch) {
    Blend b=Blend::Normal;
    if(ch==Channel::Shadow||ch==Channel::Texture) b=Blend::Multiply;
    else if(ch==Channel::Light) b=Blend::Screen;
    return layers_.try_emplace(ch,source_.width(),source_.height(),b).first->second;
}
const Layer& Piece::layer(Channel ch) const {return layers_.at(ch);}
void Piece::setWeave(Weave settings) {
    if(!std::isfinite(settings.spacing)||settings.spacing<1||settings.spacing>maxDimension)
        throw std::invalid_argument("invalid texture spacing");
    settings.intensity=unit(settings.intensity);
    settings.opacity=unit(settings.opacity);
    weave_=settings;weaveRevision_=avatar::revision();
}
void Piece::clearWeave() noexcept{if(weave_){weave_.reset();weaveRevision_=avatar::revision();}}
std::array<std::uint64_t,6> Piece::renderStamp() const noexcept{
    std::array<std::uint64_t,6> stamp{sourceRevision_,weaveRevision_};
    for(const auto& [channel,layer]:layers_){auto i=static_cast<int>(channel);if(i>=0&&i<4)stamp[i+2]=layer.revision();}
    return stamp;
}
Image Piece::render() const { return renderOn(source_); }
Image Piece::renderOn(const Image& recolored) const{
    sameSize(source_,recolored);return renderRegion(recolored,0,0);
}
Image Piece::renderRegion(const Image& recolored,int ox,int oy) const{
    if(ox<0||oy<0||ox>source_.width()-recolored.width()||oy>source_.height()-recolored.height())
        throw std::out_of_range("invalid piece crop");
    Image out=recolored;
    for(Channel ch:{Channel::Drawing,Channel::Texture,Channel::Shadow,Channel::Light}) {
        if(ch==Channel::Texture&&weave_&&weave_->opacity>0&&weave_->intensity>0){
            auto w=*weave_;
            for(int y=0;y<out.height();++y)for(int x=0;x<out.width();++x){
                auto& p=out.data()[static_cast<std::size_t>(y)*out.width()+x];
                auto i=static_cast<std::size_t>(oy+y)*source_.width()+ox+x;
                if(!p.a||(!editableMask_.empty()&&!editableMask_[i]))continue;
                p=clipped(p,weavePixel(ox+x,oy+y,w.color,w.spacing,w.intensity),
                          w.opacity*(editableMask_.empty()?1.f:f(editableMask_[i])),w.blend);
            }
        }
        auto it=layers_.find(ch);
        if(it!=layers_.end()&&it->second.visible()&&it->second.opacity()>0&&(!it->second.strokes().empty()||it->second.strokeActive())){
            const auto& layer=it->second;
            if(!layer.allocatedTileCount())continue;
            if(layer.blur()==0){
                // Disjoint tiles skip untouched gaps between distant strokes.
                for(auto bounds:layer.raster_.tileBounds())
                    applyRegion(out,ox,oy,layer.raster_,layer.blend(),layer.opacity(),editableMask_,0,bounds,layer.tint());
            }else{
                // Read neighbouring tiles for the existing nine-sample blur.
                applyRegion(out,ox,oy,layer.raster_,layer.blend(),layer.opacity(),editableMask_,layer.blur(),layer.affectedBounds(),layer.tint());
            }
        }
    }
    return out;
}
Image Piece::renderPreviewRegion(const Image& recolored,int ox,int oy,int width,int height)const{
    return renderSampledRegion(recolored,ox,oy,width,height,Channel::Drawing,nullptr);
}
Image Piece::renderSurfacePreviewRegion(const Image& recolored,int ox,int oy,int width,int height,Channel channel,const SurfaceDraft& request)const{
    auto draft=request;
    auto it=layers_.find(channel);
    if(it!=layers_.end()&&!it->second.visible())return renderPreviewRegion(recolored,ox,oy,width,height);
    if(draft.replacing&&(it==layers_.end()||!it->second.canEditLastSurface()||it->second.revision()!=draft.replacing->revision_))
        return renderPreviewRegion(recolored,ox,oy,width,height);
    if(!draft.replacing){
        draft.paint.area=sourceBounds_;
        if(draft.selection)draft.paint.area=intersect(draft.paint.area,selectionBounds(*draft.selection));
    }
    if(draft.paint.area.empty()||(draft.selection&&!draft.selection->pixelCount())||
        std::hypot(draft.paint.end.x-draft.paint.start.x,draft.paint.end.y-draft.paint.start.y)<.01f)
        return renderPreviewRegion(recolored,ox,oy,width,height);
    Stroke validation;validation.surface=draft.paint;validation.selection=draft.selection;
    validate(validation,source_.width(),source_.height());draft.paint=*validation.surface;
    return renderSampledRegion(recolored,ox,oy,width,height,channel,&draft);
}
Image Piece::renderSampledRegion(const Image& recolored,int ox,int oy,int width,int height,Channel channel,const SurfaceDraft* draft)const{
    if(width<1||height<1||width>source_.width()||height>source_.height()||
       ox<0||oy<0||ox>width-recolored.width()||oy>height-recolored.height())
        throw std::out_of_range("invalid preview crop");
    if(!draft&&width==source_.width()&&height==source_.height())return renderRegion(recolored,ox,oy);
    Image out=recolored;
    for(Channel ch:{Channel::Drawing,Channel::Texture,Channel::Shadow,Channel::Light}){
        auto it=layers_.find(ch);
        const Layer* layer=it==layers_.end()?nullptr:&it->second;
        const bool staging=draft&&ch==channel&&(!layer||layer->visible());
        const float opacity=layer?layer->opacity():1.f;
        const bool painted=opacity>0&&(staging||(layer&&layer->visible()&&layer->allocatedTileCount()));
        const bool weave=ch==Channel::Texture&&weave_&&weave_->opacity>0&&weave_->intensity>0;
        if(!painted&&!weave)continue;
        const int dx=painted&&layer?static_cast<int>(std::lround(layer->blur()*.018f*source_.width())):0;
        const int dy=painted&&layer?static_cast<int>(std::lround(layer->blur()*.018f*source_.height())):0;
        const auto blend=layer?layer->blend():ch==Channel::Shadow||ch==Channel::Texture?Blend::Multiply:ch==Channel::Light?Blend::Screen:Blend::Normal;
        auto bounds=painted&&layer?layer->affectedBounds():Rect{};
        std::optional<SurfacePreviewRaster> staged;
        if(staging){
            const auto* base=draft->replacing?&draft->replacing->raster_:layer?&layer->raster_:nullptr;
            if(draft->replacing)bounds=draft->replacing->bounds_;
            bounds=unite(bounds,draft->paint.area);
            staged.emplace(SurfacePreviewRaster{base,source_,editableMask_,*draft,SurfaceSampler(draft->paint.style,draft->paint.start,draft->paint.end)});
        }
        for(int y=0;y<out.height();++y){
            int ny=detail::nativeCoordinate(y+oy,height,source_.height());
            for(int x=0;x<out.width();++x){
                int nx=detail::nativeCoordinate(x+ox,width,source_.width());
                auto& p=out.data()[static_cast<std::size_t>(y)*out.width()+x];
                auto i=static_cast<std::size_t>(ny)*source_.width()+nx;
                if(!p.a||(!editableMask_.empty()&&!editableMask_[i]))continue;
                float m=editableMask_.empty()?1.f:f(editableMask_[i]);
                if(weave){
                    const auto& w=*weave_;
                    p=clipped(p,weavePixel(nx,ny,w.color,w.spacing,w.intensity),w.opacity*m,w.blend);
                }
                if(painted&&nx>=bounds.x0-dx&&nx<bounds.x1+dx&&ny>=bounds.y0-dy&&ny<bounds.y1+dy){
                    auto overlay=staged?(dx||dy?blurred(*staged,nx,ny,dx,dy):staged->at(nx,ny)):
                        (dx||dy?blurred(layer->raster_,nx,ny,dx,dy):layer->raster_.at(nx,ny));
                    if(layer&&layer->tint()){auto c=*layer->tint();overlay.r=c.r;overlay.g=c.g;overlay.b=c.b;}
                    p=clipped(p,overlay,opacity*m,blend);
                }
            }
        }
    }
    return out;
}
Piece& PaintEngine::addPiece(PieceKey key,Image source,std::vector<std::uint8_t> mask) {
    if(key.catalog.empty()||key.category<=0||key.id<=0) throw std::invalid_argument("invalid piece key");
    auto [it,inserted]=pieces_.try_emplace(std::move(key),std::move(source),std::move(mask));
    if(!inserted) throw std::invalid_argument("piece already exists");
    return it->second;
}
Piece& PaintEngine::piece(const PieceKey& key){return pieces_.at(key);}
const Piece& PaintEngine::piece(const PieceKey& key)const{return pieces_.at(key);}
void compositeOverAt(Image& dst,const Image& src,int ox,int oy){
    if(ox<0||oy<0||ox>dst.width()-src.width()||oy>dst.height()-src.height())throw std::out_of_range("invalid composite offset");
    for(int y=0;y<src.height();++y)for(int x=0;x<src.width();++x){
        auto& p=dst.data()[static_cast<std::size_t>(y+oy)*dst.width()+x+ox];
        p=over(p,src.data()[static_cast<std::size_t>(y)*src.width()+x],1);
    }
}
void compositeOver(Image& dst,const Image& src){sameSize(dst,src);compositeOverAt(dst,src,0,0);}
void compositeOverBounds(Image& dst,const Image& src,Rect bounds){
    sameSize(dst,src);
    if(bounds.x0<0||bounds.y0<0||bounds.x1>src.width()||bounds.y1>src.height())throw std::out_of_range("invalid composite bounds");
    for(int y=bounds.y0;y<bounds.y1;++y)for(int x=bounds.x0;x<bounds.x1;++x){
        auto i=static_cast<std::size_t>(y)*src.width()+x;
        dst.data()[i]=over(dst.data()[i],src.data()[i],1);
    }
}
Image weaveTexture(int w,int h,Pixel color,float spacing,float intensity) {
    if(!std::isfinite(spacing)||spacing<1||spacing>maxDimension) throw std::invalid_argument("invalid texture spacing");
    intensity=unit(intensity);
    Image out(w,h);
    for(int y=0;y<h;++y) for(int x=0;x<w;++x) {
        out.at(x,y)=weavePixel(x,y,color,spacing,intensity);
    }
    return out;
}
Image applyTexture(const Image& source,const Image& texture,Blend blend,float opacity,const std::vector<std::uint8_t>& mask){
    Image out=source; apply(out,texture,blend,opacity,mask); return out;
}
}
