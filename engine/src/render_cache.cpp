#include "avatar/character.hpp"
#include "visual_math.hpp"
#include "parallel_rows.hpp"
#include "sampling.hpp"

#include <algorithm>

namespace avatar {
namespace {
std::size_t ci(Category cat){return static_cast<std::size_t>(static_cast<int>(cat)-1);}
bool materialCategory(Category c){
    return c==Category::Body||visual::isHair(c)||visual::isCloth(c)||visual::isFoot(c)||c==Category::Accessory;
}
// The key contains only colors actually read by the material/finish shader.
// Unrelated palette changes must not invalidate another piece.
Palette relevantPalette(const Palette& p,Mode mode,Category c){
    Palette out;
    out.lineColor=p.lineColor;
    if(materialCategory(c))out.shadowColor=p.shadowColor;
    if(c==Category::Body){out.skin=p.skin;out.blushColor=p.blushColor;}
    else if(visual::isHair(c)){
        out.hair=p.hair;out.accessory=p.accessory;
        if(mode==Mode::WholeBody){out.hairExtra=p.hairExtra;out.hairExtra2=p.hairExtra2;}
    }else if(visual::isCloth(c)||visual::isFoot(c)||c==Category::Accessory){
        if(c==Category::Accessory)out.accessory=p.accessory;
        else if(mode==Mode::WholeBody&&c==Category::Upper)out.upper=p.upper;
        else if(mode==Mode::WholeBody&&c==Category::Lower)out.lower=p.lower;
        else if(mode==Mode::WholeBody&&visual::isFoot(c))out.shoe=p.shoe;
        else out.outfit=p.outfit;
        if(mode==Mode::Portrait)out.accessory=p.accessory;
        if(visual::isFoot(c))out.shoeDetail=p.shoeDetail;
        else if(mode==Mode::WholeBody)out.clothWhite=p.clothWhite;
    }else if(c==Category::Eyes){
        out.iris=p.iris;out.irisRight=p.irisRight;
    }else if(c==Category::Brows){
        out.linkBrows=p.linkBrows;out.brow=p.brow;out.hair=p.hair;
    }else{
        // Mouth/nose use skin-tinted line mode.
        out.skin=p.skin;
    }
    return out;
}
Effects relevantEffects(const Effects& source,bool enabled,Category c){
    Effects e;
    if(!enabled)return e;
    e.lineMode=source.lineMode;e.lineTolerance=source.lineTolerance;
    if(c==Category::Eyes)e.lineEyes=source.lineEyes;
    if(c==Category::Mouth)e.lineMouth=source.lineMouth;
    if(materialCategory(c)){
        e.strength=source.strength;e.cel=source.cel;e.gloss=source.gloss;e.warmth=source.warmth;
        e.castStrength=source.castStrength;e.volume=source.volume;e.angle=source.angle;e.elevation=source.elevation;
        if(c==Category::Body){e.blush=source.blush;e.spread=source.spread;}
    }
    return e;
}
std::size_t bytes(const std::optional<Image>& i){return i?i->pixels().size()*sizeof(Pixel):0;}
}
std::size_t CharacterEngine::pieceCacheBytes()const noexcept{
    std::size_t n=0;
    for(const auto& entry:renderCache_)if(entry)n+=bytes(entry->material)+bytes(entry->painted);
    return n;
}
void CharacterEngine::trimCache(){
    while(pieceCacheBytes()>cacheBudget_){
        auto it=renderCache_.end();
        for(auto p=renderCache_.begin();p!=renderCache_.end();++p)
            if(*p&&(it==renderCache_.end()||(*p)->lastUsed<(*it)->lastUsed))it=p;
        if(it==renderCache_.end())break;
        it->reset();++renderStats_.evictions;
    }
    if(!cacheBudget_){
        for(auto& entry:renderCache_)entry.reset();
        frameCache_.reset();
    }
}
void CharacterEngine::setRenderWorkers(unsigned workers){detail::resolveRenderWorkers(workers);renderWorkers_=workers;}
void CharacterEngine::setRenderCacheBudget(std::size_t bytes){cacheBudget_=bytes;trimCache();trimMemory();}
void CharacterEngine::clearRenderCache()noexcept{
    for(auto& entry:renderCache_)entry.reset();
    frameCache_.reset();
}
RenderStats CharacterEngine::renderStats()const noexcept{
    auto stats=renderStats_;stats.cachedPieceBytes=pieceCacheBytes();
    stats.cachedFrameBytes=frameCache_?frameCache_->image.pixels().size()*sizeof(Pixel):0;
    return stats;
}
MemoryStats CharacterEngine::memoryStats()const noexcept{
    MemoryStats stats;stats.targetBytes=memoryTarget_;
    stats.pieceCacheBytes=pieceCacheBytes();
    stats.frameCacheBytes=frameCache_?frameCache_->image.pixels().size()*sizeof(Pixel):0;
    for(const auto& [key,loaded]:loaded_){
        const auto& piece=loaded.piece;
        stats.sourceBytes+=piece.source().pixels().size()*sizeof(Pixel);
        stats.maskBytes+=piece.editableMaskBytes();
        for(const auto& [ch,layer]:piece.layers()){
            stats.paintBytes+=layer.allocatedRasterBytes()+layer.rasterPatchBytes()+layer.selectionCoverageBytes();
            stats.historyCacheBytes+=layer.historyCacheBytes();
        }
    }
    return stats;
}
void CharacterEngine::setMemoryTarget(std::size_t bytes){memoryTarget_=bytes;trimMemory();}
void CharacterEngine::trimMemory(){
    if(!memoryTarget_)return;
    auto stats=memoryStats();
    if(!stats.overTarget())return;
    // Frame and material caches are reconstructible. Never invalidate a
    // Piece reference or remove original art, painted tiles, or strokes.
    if(frameCache_){frameCache_.reset();stats.frameCacheBytes=0;}
    while(stats.overTarget()&&stats.pieceCacheBytes){
        auto it=renderCache_.end();
        for(auto p=renderCache_.begin();p!=renderCache_.end();++p)
            if(*p&&(it==renderCache_.end()||(*p)->lastUsed<(*it)->lastUsed))it=p;
        if(it==renderCache_.end())break;
        stats.pieceCacheBytes-=bytes((*it)->material)+bytes((*it)->painted);
        it->reset();++renderStats_.evictions;
    }
    // Drop undo acceleration first on pieces outside the current selection.
    for(bool selectedPass:{false,true})for(auto& [key,loaded]:loaded_){
        if(!stats.overTarget())return;
        const bool current=key.mode==mode_&&selected(key.category)>0&&
            catalog_.at(mode_,key.category,selected(key.category)).filename==key.filename;
        if(current!=selectedPass)continue;
        for(const auto& [ch,constLayer]:loaded.piece.layers()){
            if(!stats.overTarget())return;
            auto before=constLayer.historyCacheBytes();
            auto excess=stats.estimatedBytes()-memoryTarget_;
            auto& layer=loaded.piece.layer(ch);
            layer.trimHistoryCacheTo(before>excess?before-excess:0);
            stats.historyCacheBytes-=before-layer.historyCacheBytes();
        }
    }
}
void CharacterEngine::resetRenderStats()noexcept{renderStats_={};}
Image CharacterEngine::render(){return renderAtSize(size_);}
Image CharacterEngine::renderPreview(int resolution){
    if(resolution<1||resolution>size_)throw std::invalid_argument("preview size outside canvas");
    return renderAtSize(resolution);
}
Image CharacterEngine::renderSurfacePreview(int resolution,Category category,Channel channel,const SurfaceDraft& draft){
    if(resolution<1||resolution>size_)throw std::invalid_argument("preview size outside canvas");
    if(category==Category::Eyes||category==Category::Brows||category==Category::Mouth||category==Category::Nose||
        channel<Channel::Drawing||channel>Channel::Light||!selected(category))
        throw std::invalid_argument("invalid surface preview target");
    auto& loaded=load(category);prepareEditable(loaded,mode_,category,selected(category));
    return renderAtSize(resolution,category,channel,&draft);
}
Image CharacterEngine::renderAtSize(int resolution,Category draftCategory,Channel draftChannel,const SurfaceDraft* draft){
    ++renderStats_.frames;
    FrameSignature signature;
    signature.mode=mode_;signature.resolution=resolution;signature.state=state();
    std::array<Loaded*,categoryCount> selectedPieces{};
    for(int n=1;n<=static_cast<int>(categoryCount);++n){
        auto c=static_cast<Category>(n);auto at=ci(c);int ordinal=selected(c);
        if(!ordinal)continue;
        auto& loaded=load(c);selectedPieces[at]=&loaded;
        signature.stamps[at]=loaded.piece.renderStamp();
        if(c==Category::Body)signature.finishes[at].textureAmount=.35f;
        auto it=finishes_.find(Key{mode_,c,catalog_.at(mode_,c,ordinal).filename});
        if(it!=finishes_.end())signature.finishes[at]=it->second;
    }
    if(!draft&&frameCache_&&frameCache_->signature==signature){
        ++renderStats_.frameHits;Image result=frameCache_->image;trimMemory();return result;
    }
    if(!draft)frameCache_.reset();
    auto bg=state().palette.background;bg.a=255;
    Image result(resolution,resolution,state().backgroundOn?bg:Pixel{});
    auto draw=[&](Category c){
        const auto at=ci(c);
        const auto* loaded=selectedPieces[at];if(!loaded)return;
        const auto& piece=loaded->piece;
        const Rect nativeBounds=piece.sourceBounds();
        if(nativeBounds.empty())return;
        const Rect bounds=detail::scaledBounds(nativeBounds,size_,resolution);
        if(state().rawPreview){
            if(resolution==size_)compositeOverBounds(result,piece.source(),bounds);
            else{
                Image sampled(bounds.width(),bounds.height());
                for(int y=0;y<sampled.height();++y)for(int x=0;x<sampled.width();++x)
                    sampled.at(x,y)=piece.source().at(detail::nativeCoordinate(x+bounds.x0,resolution,size_),
                                                     detail::nativeCoordinate(y+bounds.y0,resolution,size_));
                compositeOverAt(result,sampled,bounds.x0,bounds.y0);
            }
            return;
        }
        VisualContext visual;
        visual.eyes=state().eyes;visual.effects=state().effects;visual.effectsEnabled=state().effectsEnabled;
        visual.finish=signature.finishes[at];
        std::array<std::uint64_t,3> casters{};
        if(visual.effectsEnabled&&visual.effects.castStrength>0){
            auto image=[&](Category cat,int slot)->const Image*{
                auto p=selectedPieces[ci(cat)];
                if(!p)return nullptr;
                casters[slot]=p->piece.renderStamp()[0];return &p->piece.source();
            };
            if(c==Category::Body||c==Category::Outfit||c==Category::Upper||c==Category::Lower)
                visual.hairCaster=image(selected(Category::CompleteHair)?Category::CompleteHair:Category::FrontHair,0);
            if(c==Category::Body)visual.garmentCaster=image(selected(Category::Outfit)?Category::Outfit:Category::Lower,1);
            if(c==Category::Body||c==Category::Lower)visual.upperCaster=image(Category::Upper,2);
        }
        // Validate/clamp before checking cache, including settings not used by this category.
        visual=visual::normalized(visual);
        MaterialSignature key;
        key.mode=mode_;key.ordinal=selected(c);key.resolution=resolution;key.sourceRevision=signature.stamps[at][0];
        key.palette=relevantPalette(state().palette,mode_,c);
        if(c==Category::Eyes)key.eyes=visual.eyes;
        key.effects=relevantEffects(visual.effects,visual.effectsEnabled,c);
        key.enabled=visual.effectsEnabled;
        key.finish=key.enabled?visual.finish:Finish{};
        key.casters=casters;
        auto& entry=renderCache_[at];
        if(entry&&entry->signature==key&&entry->material){
            ++renderStats_.materialHits;
        }else{
            ++renderStats_.materialMisses;
            CachedPiece fresh;fresh.signature=key;fresh.bounds=bounds;
            fresh.material=recolorPreviewRegion(piece.source(),bounds,resolution,resolution,mode_,c,key.ordinal,state().palette,&visual,renderWorkers_);
            entry=std::move(fresh);
        }
        entry->lastUsed=++cacheClock_;
        const Image* image=&*entry->material;
        // Preview the one draft without publishing draft pixels to either render cache.
        if(draft&&c==draftCategory&&visual.effectsEnabled){
            auto staged=piece.renderSurfacePreviewRegion(*entry->material,bounds.x0,bounds.y0,resolution,resolution,draftChannel,*draft);
            compositeOverAt(result,staged,bounds.x0,bounds.y0);trimCache();return;
        }
        if(visual.effectsEnabled&&loaded->edited&&(!piece.layers().empty()||piece.weave())){
            if(entry->painted&&entry->paintStamp==signature.stamps[at]){
                ++renderStats_.paintHits;
            }else{
                ++renderStats_.paintMisses;
                entry->painted=piece.renderPreviewRegion(*entry->material,bounds.x0,bounds.y0,resolution,resolution);
                entry->paintStamp=signature.stamps[at];
            }
            image=&*entry->painted;
        }
        compositeOverAt(result,*image,bounds.x0,bounds.y0);
        trimCache();
    };
    // Authored layer order from 1.6.
    for(auto c:{Category::Body,Category::BackHair,Category::Socks,Category::Lower,Category::Upper,Category::Outfit,Category::Shoes})draw(c);
    if(state().effectsEnabled&&!state().rawPreview&&selected(Category::Body)&&state().effects.freckles>0)
        applyFreckles(result,mode_,state().palette,state().effects,size_,size_);
    for(auto c:{Category::Eyes,Category::Mouth,Category::Nose})draw(c);
    if(!state().browsInFront)draw(Category::Brows);
    draw(Category::FrontHair);draw(Category::CompleteHair);
    if(state().browsInFront)draw(Category::Brows);
    draw(Category::Accessory);
    if(!draft&&cacheBudget_)frameCache_=CachedFrame{std::move(signature),result};
    trimMemory();
    return result;
}
}
