#include "avatar/character.hpp"
#include "visual_math.hpp"
#include "parallel_rows.hpp"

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
void CharacterEngine::setRenderCacheBudget(std::size_t bytes){cacheBudget_=bytes;trimCache();}
void CharacterEngine::clearRenderCache()noexcept{
    for(auto& entry:renderCache_)entry.reset();
    frameCache_.reset();
}
RenderStats CharacterEngine::renderStats()const noexcept{
    auto stats=renderStats_;stats.cachedPieceBytes=pieceCacheBytes();
    stats.cachedFrameBytes=frameCache_?frameCache_->image.pixels().size()*sizeof(Pixel):0;
    return stats;
}
void CharacterEngine::resetRenderStats()noexcept{renderStats_={};}
Image CharacterEngine::render(){
    ++renderStats_.frames;
    FrameSignature signature;
    signature.mode=mode_;signature.state=state();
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
    if(frameCache_&&frameCache_->signature==signature){
        ++renderStats_.frameHits;return frameCache_->image;
    }
    frameCache_.reset();
    auto bg=state().palette.background;bg.a=255;
    Image result(size_,size_,state().backgroundOn?bg:Pixel{});
    auto draw=[&](Category c){
        const auto at=ci(c);
        const auto* loaded=selectedPieces[at];if(!loaded)return;
        const auto& piece=loaded->piece;
        const Rect bounds=piece.sourceBounds();
        if(bounds.empty())return;
        if(state().rawPreview){compositeOverBounds(result,piece.source(),bounds);return;}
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
        key.mode=mode_;key.ordinal=selected(c);key.sourceRevision=signature.stamps[at][0];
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
            fresh.material=recolorRegion(piece.source(),bounds,mode_,c,key.ordinal,state().palette,&visual,renderWorkers_);
            entry=std::move(fresh);
        }
        entry->lastUsed=++cacheClock_;
        const Image* image=&*entry->material;
        if(visual.effectsEnabled&&loaded->edited&&(!piece.layers().empty()||piece.weave())){
            if(entry->painted&&entry->paintStamp==signature.stamps[at]){
                ++renderStats_.paintHits;
            }else{
                ++renderStats_.paintMisses;
                entry->painted=piece.renderRegion(*entry->material,bounds.x0,bounds.y0);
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
        applyFreckles(result,mode_,state().palette,state().effects);
    for(auto c:{Category::Eyes,Category::Mouth,Category::Nose})draw(c);
    if(!state().browsInFront)draw(Category::Brows);
    draw(Category::FrontHair);draw(Category::CompleteHair);
    if(state().browsInFront)draw(Category::Brows);
    draw(Category::Accessory);
    if(cacheBudget_)frameCache_=CachedFrame{std::move(signature),result};
    return result;
}
}
