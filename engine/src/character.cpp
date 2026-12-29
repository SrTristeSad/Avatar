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
void CharacterEngine::resetCurrentMode(){
    CharacterState defaults;
    for(auto cat:{Category::Body,Category::CompleteHair,Category::Eyes,Category::Brows,
                  Category::Mouth,Category::Nose,Category::Outfit,Category::Shoes})
        if(!catalog_.list(mode_,cat).empty())defaults.selected[index(cat)]=1;
    // Verify default assets before discarding edits.
    try{validateSelection(mode_,defaults);}catch(...){prune();throw;}
    std::erase_if(loaded_,[&](const auto& entry){return entry.first.mode==mode_;});
    std::erase_if(finishes_,[&](const auto& entry){return entry.first.mode==mode_;});
    current()=defaults;clearRenderCache();
}
void CharacterEngine::resetEffects(){
    std::erase_if(loaded_,[&](const auto& entry){return entry.first.mode==mode_;});
    std::erase_if(finishes_,[&](const auto& entry){return entry.first.mode==mode_;});
    current().effects=Effects{};current().palette.shadowColor=Palette{}.shadowColor;
    current().effectsEnabled=true;current().rawPreview=false;clearRenderCache();
}
void CharacterEngine::removeTextures(){
    for(auto& [key,finish]:finishes_)if(key.mode==mode_)finish.textureStyle=0;
    current().effectsEnabled=true;current().rawPreview=false;clearRenderCache();
}
void CharacterEngine::applyLightPreset(LightPreset preset){
    auto& f=effects();f.angle=315;f.elevation=38;f.volume=.8f;f.warmth=0;
    switch(preset){
        case LightPreset::Flat:f.strength=f.gloss=f.cel=f.castStrength=0;break;
        case LightPreset::Soft:f.strength=.65f;f.gloss=.35f;f.cel=0;f.castStrength=.40f;break;
        case LightPreset::Cartoon:f.strength=.75f;f.gloss=.18f;f.cel=.85f;f.castStrength=.70f;break;
        case LightPreset::Dramatic:f.strength=1;f.gloss=.58f;f.cel=.45f;f.castStrength=.85f;f.angle=220;break;
    }
    current().effectsEnabled=true;current().rawPreview=false;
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
void CharacterEngine::switchMode(Mode mode){
    auto i=index(mode);
    if(mode==mode_)return;
    try{validateSelection(mode,states_[i]);}catch(...){prune();throw;}
    mode_=mode;prune();
}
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
    if(ordinal>0)(void)load(mode_,category,ordinal); // Validate before changing mutually exclusive pieces.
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
void CharacterEngine::validateSelection(Mode mode,const CharacterState& state){
    for(int i=1;i<=static_cast<int>(categoryCount);++i)
        if(int n=state.selected[i-1];n>0)(void)load(mode,static_cast<Category>(i),n);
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
    auto original=[&]{try{
        auto image=loadPng(asset.path);
        if(image.width()!=size_||image.height()!=size_)
            throw std::runtime_error("PNG dimensions must match the avatar canvas ("+std::to_string(size_)+" x "+std::to_string(size_)+")");
        return image;
    }catch(const std::exception& error){
        auto path=asset.path.u8string();
        throw std::runtime_error(std::string(reinterpret_cast<const char*>(path.data()),path.size())+": "+error.what());
    }}();
    return loaded_.emplace(std::move(key),Loaded{Piece(std::move(original)),false}).first->second;
}
void CharacterEngine::prepareEditable(Loaded& loaded,Mode mode,Category category,int n){
    if(!loaded.maskReady){
        auto material=recolor(loaded.piece.source(),mode,category,n,states_[index(mode)].palette,nullptr,renderWorkers_);
        loaded.piece.setEditableMask(std::move(material.editableMask));loaded.maskReady=true;
    }
}
CharacterEngine::Loaded& CharacterEngine::loadEditable(Mode mode,Category category,int n){
    auto& loaded=load(mode,category,n);
    prepareEditable(loaded,mode,category,n);loaded.edited=true;
    return loaded;
}
Piece& CharacterEngine::edit(Category category){
    switch(category){
        case Category::Eyes:case Category::Brows:case Category::Mouth:case Category::Nose:
            throw std::invalid_argument("category does not support material painting");
        default:break;
    }
    return loadEditable(mode_,category,selected(category)).piece;
}
const Piece* CharacterEngine::editedPiece(Category category)const{
    const int n=selected(category);if(!n)return nullptr;
    auto it=loaded_.find(Key{mode_,category,catalog_.at(mode_,category,n).filename});
    return it!=loaded_.end()&&it->second.edited?&it->second.piece:nullptr;
}
void CharacterEngine::exportPng(const std::filesystem::path& path){savePng(path,render());}
}
