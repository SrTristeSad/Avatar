#include "avatar/paint.hpp"
#include "blend.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace avatar {
namespace {
constexpr int maxDimension = 8192;
constexpr std::size_t maxStrokes = 600, maxPoints = 12000;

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
void stamp(Image& target, const Brush& brush, Point p) {
    const float pressure = brush.usePressure ? p.pressure : 1;
    if (pressure <= 0 || brush.flow <= 0 || brush.color.a == 0) return;
    const float radius = std::max(0.5f, brush.size * pressure * 0.5f);
    const float inner = radius * (1 - brush.softness);
    const float edge = std::max(0.5f, radius - inner);
    int x0 = std::max(0, static_cast<int>(std::floor(p.x-radius-1)));
    int y0 = std::max(0, static_cast<int>(std::floor(p.y-radius-1)));
    int x1 = std::min(target.width()-1, static_cast<int>(std::ceil(p.x+radius+1)));
    int y1 = std::min(target.height()-1, static_cast<int>(std::ceil(p.y+radius+1)));
    for (int y=y0;y<=y1;++y) for (int x=x0;x<=x1;++x) {
        float d = std::hypot(x+0.5f-p.x,y+0.5f-p.y);
        float alpha = std::clamp((radius+0.5f-d)/edge,0.0f,1.0f)
                    * brush.flow * pressure;
        if (alpha <= 0) continue;
        auto& pixel = target.at(x,y);
        if (brush.erase) {
            pixel.a = byte(f(pixel.a) * (1-alpha*f(brush.color.a)));
            if (!pixel.a) pixel = {};
        } else {
            pixel = over(pixel,brush.color,alpha);
        }
    }
}
void rasterize(Image& target, const Stroke& s) {
    stamp(target,s.brush,s.points.front());
    for (std::size_t i=1;i<s.points.size();++i) {
        Point a=s.points[i-1], b=s.points[i];
        float d=std::hypot(b.x-a.x,b.y-a.y);
        if (d==0 && a.pressure==b.pressure) continue;
        // Interpolate pressure as well as position.
        const float minPressure=s.brush.usePressure ? std::max(0.05f,std::min(a.pressure,b.pressure)):1;
        int steps=std::max(1,static_cast<int>(std::ceil(d/std::max(0.75f,s.brush.size*minPressure*0.15f))));
        for(int n=1;n<=steps;++n) {
            float t=static_cast<float>(n)/steps;
            stamp(target,s.brush,{a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.pressure+(b.pressure-a.pressure)*t});
        }
    }
}
void validate(Stroke& s, const Image& target) {
    if (s.points.empty() || s.points.size()>maxPoints) throw std::invalid_argument("invalid stroke point count");
    if (!std::isfinite(s.brush.size)) throw std::invalid_argument("invalid brush size");
    s.brush.size=std::clamp(s.brush.size,1.0f,500.0f);
    s.brush.softness=unit(s.brush.softness);
    s.brush.flow=unit(s.brush.flow);
    for(auto& p:s.points) {
        if(!std::isfinite(p.x)||!std::isfinite(p.y)||p.x<0||p.y<0||p.x>target.width()||p.y>target.height())
            throw std::invalid_argument("point outside canvas");
        p.pressure=unit(p.pressure);
    }
}
void sameSize(const Image& a,const Image& b) {
    if(a.width()!=b.width()||a.height()!=b.height()) throw std::invalid_argument("image size mismatch");
}
void validateMask(const Image& image,const std::vector<std::uint8_t>& mask) {
    if(!mask.empty()&&mask.size()!=image.pixels().size()) throw std::invalid_argument("mask size mismatch");
}
void apply(Image& image,const Image& overlay,Blend mode,float opacity,const std::vector<std::uint8_t>& mask) {
    sameSize(image,overlay);
    validateMask(image,mask);
    opacity=unit(opacity);
    for(int y=0;y<image.height();++y) for(int x=0;x<image.width();++x) {
        auto i=static_cast<std::size_t>(y)*image.width()+x;
        auto& p=image.at(x,y);
        p=clipped(p,overlay.at(x,y),opacity*(mask.empty()?1.0f:f(mask[i])),mode);
    }
}
} // namespace

Image::Image(int w,int h,Pixel fill):width_(w),height_(h),pixels_(count(w,h),fill){}
Pixel& Image::at(int x,int y) {
    if(x<0||y<0||x>=width_||y>=height_) throw std::out_of_range("pixel outside image");
    return pixels_[static_cast<std::size_t>(y)*width_+x];
}
const Pixel& Image::at(int x,int y) const {
    if(x<0||y<0||x>=width_||y>=height_) throw std::out_of_range("pixel outside image");
    return pixels_[static_cast<std::size_t>(y)*width_+x];
}
bool PieceKey::operator<(const PieceKey& o) const {return std::tie(catalog,category,id)<std::tie(o.catalog,o.category,o.id);}
Layer::Layer(int w,int h,Blend b):raster_(w,h),blend_(b){}
void Layer::setOpacity(float value){opacity_=unit(value);}
void Layer::paint(Stroke s) {
    validate(s,raster_);
    std::size_t points=s.points.size();
    for(const auto& old:history_) points+=old.points.size();
    if(history_.size()>=maxStrokes||points>maxPoints) throw std::length_error("layer painting history full");
    history_.push_back(std::move(s));
    redo_.clear();
    rasterize(raster_,history_.back());
}
void Layer::rebuild() {
    raster_=Image(raster_.width(),raster_.height());
    for(const auto& s:history_) rasterize(raster_,s);
}
bool Layer::undo(){
    if(history_.empty()) return false;
    redo_.push_back(std::move(history_.back())); history_.pop_back(); rebuild(); return true;
}
bool Layer::redo(){
    if(redo_.empty()) return false;
    history_.push_back(std::move(redo_.back())); redo_.pop_back(); rasterize(raster_,history_.back()); return true;
}
Piece::Piece(Image source,std::vector<std::uint8_t> mask):source_(std::move(source)),editableMask_(std::move(mask)){
    validateMask(source_,editableMask_);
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
    weave_=settings;
}
Image Piece::render() const { return renderOn(source_); }
Image Piece::renderOn(const Image& recolored) const{
    sameSize(source_,recolored);
    Image out=recolored;
    // Drawing first; texture and finish channels affect the design too.
    for(Channel ch:{Channel::Drawing,Channel::Texture,Channel::Shadow,Channel::Light}) {
        if(ch==Channel::Texture && weave_ && weave_->opacity>0 && weave_->intensity>0) {
            auto texture=weaveTexture(source_.width(),source_.height(),weave_->color,weave_->spacing,weave_->intensity);
            apply(out,texture,weave_->blend,weave_->opacity,editableMask_);
        }
        auto it=layers_.find(ch);
        if(it!=layers_.end() && it->second.visible() && it->second.opacity()>0 && !it->second.strokes().empty())
            apply(out,it->second.raster(),it->second.blend(),it->second.opacity(),editableMask_);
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
void compositeOver(Image& dst,const Image& src){
    sameSize(dst,src);
    for(int y=0;y<dst.height();++y) for(int x=0;x<dst.width();++x) dst.at(x,y)=over(dst.at(x,y),src.at(x,y),1);
}
Image weaveTexture(int w,int h,Pixel color,float spacing,float intensity) {
    if(!std::isfinite(spacing)||spacing<1||spacing>maxDimension) throw std::invalid_argument("invalid texture spacing");
    intensity=unit(intensity);
    Image out(w,h);
    for(int y=0;y<h;++y) for(int x=0;x<w;++x) {
        float a=std::fmod(x/spacing,2.0f), b=std::fmod(y/spacing,2.0f);
        float v=0.20f+0.80f*std::abs((a<1?0:1)-(b<1?0:1));
        out.at(x,y)={color.r,color.g,color.b,byte(f(color.a)*intensity*v)};
    }
    return out;
}
Image applyTexture(const Image& source,const Image& texture,Blend blend,float opacity,const std::vector<std::uint8_t>& mask){
    Image out=source; apply(out,texture,blend,opacity,mask); return out;
}
}
