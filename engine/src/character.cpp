#include "avatar/character.hpp"
#include "avatar/png.hpp"

#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <tuple>

namespace avatar {
namespace {
constexpr std::array<std::string_view,categoryCount> directories={
    "corpos","cabelos/atras","cabelos/frente","cabelos/completos","olhos","sobrancelhas",
    "bocas","narizes","roupas/completas","roupas/superiores","roupas/inferiores",
    "acessorios","meias","calcados"
};
std::size_t index(Mode mode){
    switch(mode){case Mode::Portrait:return 0;case Mode::WholeBody:return 1;}
    throw std::invalid_argument("invalid character mode");
}
std::size_t index(Category category){
    const auto n=static_cast<int>(category);
    if(n<1||n>static_cast<int>(categoryCount))throw std::invalid_argument("invalid category");
    return static_cast<std::size_t>(n-1);
}
bool pngExtension(const std::filesystem::path& path){
    auto ext=path.extension().u8string();
    for(auto& c:ext)if(c>=u8'A'&&c<=u8'Z')c+=u8'a'-u8'A';
    return ext==u8".png";
}
}
std::string_view modeDirectory(Mode mode){return index(mode)==0?"Retrato":"corpo_inteiro";}
std::string_view categoryDirectory(Category category){return directories[index(category)];}
Catalog::Catalog(const std::filesystem::path& root){
    for(auto mode:{Mode::Portrait,Mode::WholeBody})for(std::size_t i=0;i<categoryCount;++i){
        auto dir=root/"assets"/modeDirectory(mode)/directories[i];
        if(!std::filesystem::exists(dir))continue;
        if(!std::filesystem::is_directory(dir))throw std::runtime_error("asset directory is not a directory");
        auto& list=lists_[index(mode)][i];
        for(const auto& entry:std::filesystem::directory_iterator(dir))
            if(entry.is_regular_file()&&pngExtension(entry.path()))
                list.push_back({entry.path(),entry.path().filename()});
        std::sort(list.begin(),list.end(),[](const Asset& a,const Asset& b){
            return a.filename.u8string()<b.filename.u8string();
        });
    }
}
const std::vector<Asset>& Catalog::list(Mode m,Category c)const{return lists_[index(m)][index(c)];}
const Asset& Catalog::at(Mode m,Category c,int ordinal)const{
    if(ordinal<=0)throw std::out_of_range("no selected piece");
    return list(m,c).at(static_cast<std::size_t>(ordinal-1));
}
bool CharacterEngine::Key::operator<(const Key& o)const{
    return std::tie(mode,category,filename)<std::tie(o.mode,o.category,o.filename);
}
CharacterEngine::CharacterEngine(const std::filesystem::path& root,int size):projectRoot_(std::filesystem::absolute(root)),catalog_(projectRoot_),size_(size){
    if(size<=0||size>8192)throw std::invalid_argument("invalid canvas size");
    for(auto mode:{Mode::Portrait,Mode::WholeBody}){
        auto& s=states_[index(mode)];
        for(auto cat:{Category::Body,Category::CompleteHair,Category::Eyes,Category::Brows,
                     Category::Mouth,Category::Nose,Category::Outfit,Category::Shoes})
            if(!catalog_.list(mode,cat).empty())s.selected[index(cat)]=1;
    }
}
CharacterState& CharacterEngine::current(){return states_[index(mode_)];}
const CharacterState& CharacterEngine::state()const{return states_[index(mode_)];}
Palette& CharacterEngine::palette(){return current().palette;}
EyeSettings& CharacterEngine::eyes(){return current().eyes;}
Effects& CharacterEngine::effects(){return current().effects;}
Finish& CharacterEngine::finish(Category category){
    const auto& asset=catalog_.at(mode_,category,selected(category));
    Finish defaults;
    if(category==Category::Body)defaults.textureAmount=.35f;
    return finishes_.try_emplace(Key{mode_,category,asset.filename},defaults).first->second;
}
void CharacterEngine::switchMode(Mode mode){index(mode);mode_=mode;prune();}
void CharacterEngine::setBackground(bool enabled){current().backgroundOn=enabled;}
void CharacterEngine::setBrowsInFront(bool enabled){current().browsInFront=enabled;}
void CharacterEngine::setRawPreview(bool enabled){current().rawPreview=enabled;}
void CharacterEngine::setEffectsEnabled(bool enabled){current().effectsEnabled=enabled;}
int CharacterEngine::selected(Category category)const{return state().selected[index(category)];}
void CharacterEngine::select(Category category,int ordinal){
    auto& s=current().selected;
    auto i=index(category);
    if(ordinal<0||static_cast<std::size_t>(ordinal)>catalog_.list(mode_,category).size())
        throw std::out_of_range("invalid selection");
    if(category==Category::Body&&ordinal==0&&!catalog_.list(mode_,category).empty())
        throw std::invalid_argument("body cannot be deselected");
    s[i]=ordinal;
    if(ordinal>0){
        auto clear=[&](Category c){s[index(c)]=0;};
        if(category==Category::CompleteHair){clear(Category::FrontHair);clear(Category::BackHair);}
        if(category==Category::FrontHair||category==Category::BackHair)clear(Category::CompleteHair);
        if(category==Category::Outfit){clear(Category::Upper);clear(Category::Lower);}
        if(category==Category::Upper||category==Category::Lower)clear(Category::Outfit);
    }
    prune();
}
void CharacterEngine::prune(){
    // Only the selected unedited originals are cached. Explicitly edited
    // pieces stay resident so references and strokes survive mode toggles.
    for(auto it=loaded_.begin();it!=loaded_.end();){
        const auto& k=it->first;
        bool keep=it->second.edited;
        if(!keep&&k.mode==mode_){
            int n=selected(k.category);
            keep=n>0&&catalog_.at(mode_,k.category,n).filename==k.filename;
        }
        if(keep)++it;else it=loaded_.erase(it);
    }
}
CharacterEngine::Loaded& CharacterEngine::load(Category category){
    return load(mode_,category,selected(category));
}
CharacterEngine::Loaded& CharacterEngine::load(Mode mode,Category category,int n){
    const auto& asset=catalog_.at(mode,category,n);
    Key key{mode,category,asset.filename};
    auto it=loaded_.find(key);
    if(it!=loaded_.end())return it->second;
    auto original=loadPng(asset.path);
    if(original.width()!=size_||original.height()!=size_)
        throw std::runtime_error("asset must match the avatar canvas dimensions");
    auto material=recolor(original,mode,category,n,states_[index(mode)].palette);
    return loaded_.emplace(std::move(key),Loaded{Piece(std::move(original),std::move(material.editableMask)),false}).first->second;
}
Piece& CharacterEngine::edit(Category category){
    switch(category){
        case Category::Eyes:case Category::Brows:case Category::Mouth:case Category::Nose:
            throw std::invalid_argument("category does not support material painting");
        default:break;
    }
    auto& p=load(category);
    p.edited=true;
    return p.piece;
}
Image CharacterEngine::render(){
    auto bg=state().palette.background;
    bg.a=255;
    Image result(size_,size_,state().backgroundOn?bg:Pixel{});
    auto draw=[&](Category c){
        int n=selected(c);
        if(!n)return;
        const auto& loaded=load(c);
        const auto& piece=loaded.piece;
        if(state().rawPreview){compositeOver(result,piece.source());return;}
        VisualContext visual;
        visual.eyes=state().eyes;visual.effects=state().effects;visual.effectsEnabled=state().effectsEnabled;
        if(c==Category::Body)visual.finish.textureAmount=.35f;
        auto it=finishes_.find(Key{mode_,c,catalog_.at(mode_,c,n).filename});
        if(it!=finishes_.end())visual.finish=it->second;
        if(visual.effectsEnabled&&visual.effects.castStrength>0){
            auto image=[&](Category cat)->const Image*{return selected(cat)?&load(cat).piece.source():nullptr;};
            if(c==Category::Body||c==Category::Outfit||c==Category::Upper||c==Category::Lower)
                visual.hairCaster=selected(Category::CompleteHair)?image(Category::CompleteHair):image(Category::FrontHair);
            if(c==Category::Body){
                visual.garmentCaster=selected(Category::Outfit)?image(Category::Outfit):image(Category::Lower);
            }
            if(c==Category::Body||c==Category::Lower)visual.upperCaster=image(Category::Upper);
        }
        auto material=recolor(piece.source(),mode_,c,n,state().palette,&visual);
        if(state().effectsEnabled&&loaded.edited) {
            auto rendered=piece.renderOn(material.image);
            compositeOver(result,rendered);
        }else compositeOver(result,material.image);
    };
    // Match the original Lua body-first authoring order exactly.
    for(auto c:{Category::Body,Category::BackHair,Category::Socks,Category::Lower,
               Category::Upper,Category::Outfit,Category::Shoes})draw(c);
    if(state().effectsEnabled&&!state().rawPreview&&selected(Category::Body)&&state().effects.freckles>0)
        applyFreckles(result,mode_,state().palette,state().effects);
    for(auto c:{Category::Eyes,Category::Mouth,Category::Nose})draw(c);
    if(!state().browsInFront)draw(Category::Brows);
    draw(Category::FrontHair);
    draw(Category::CompleteHair);
    if(state().browsInFront)draw(Category::Brows);
    draw(Category::Accessory);
    return result;
}
void CharacterEngine::exportPng(const std::filesystem::path& path){savePng(path,render());}
}
