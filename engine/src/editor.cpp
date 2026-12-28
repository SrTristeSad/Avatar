#include "avatar/editor.hpp"
#include "avatar/png.hpp"
#include <algorithm>
#include <stdexcept>

namespace avatar {
EditorSession::EditorSession(const std::filesystem::path& root,int size):engine_(root,size){}
void EditorSession::setCategory(Category c){categoryDirectory(c);cancelStroke();category_=c;}
void EditorSession::setChannel(Channel c){
    if(c<Channel::Drawing||c>Channel::Light)throw std::invalid_argument("invalid painting channel");
    cancelStroke();channel_=c;
}
void EditorSession::setMode(Mode m){cancelStroke();engine_.switchMode(m);markDirty();}
void EditorSession::select(int ordinal){cancelStroke();engine_.select(category_,ordinal);markDirty();}
void EditorSession::usePreset(std::string_view id){cancelStroke();brush_=makeBrushPreset(id,brush_.color);}
unsigned EditorSession::colorCount()const noexcept{
    switch(category_){
        case Category::Outfit:case Category::Upper:case Category::Lower:case Category::Socks:case Category::Shoes:return 3;
        case Category::Eyes:return 2;
        case Category::BackHair:case Category::FrontHair:case Category::CompleteHair:return engine_.mode()==Mode::WholeBody?3:1;
        case Category::Body:case Category::Brows:case Category::Accessory:return 1;
        default:return 0;
    }
}
namespace {
template<class P> auto& slotFor(P& p,Category category,Mode mode,unsigned slot){
    switch(category){
        case Category::Body:return p.skin;
        case Category::BackHair:case Category::FrontHair:case Category::CompleteHair:return slot==0?p.hair:slot==1?p.hairExtra:p.hairExtra2;
        case Category::Eyes:return slot==0?p.iris:p.irisRight;
        case Category::Brows:return p.brow;
        case Category::Accessory:return p.accessory;
        default:{
            auto& colors=mode==Mode::Portrait?p.outfit:
                category==Category::Upper?p.upper:category==Category::Lower?p.lower:
                (category==Category::Shoes||category==Category::Socks)?p.shoe:p.outfit;
            return slot==0?colors.primary:slot==1?colors.secondary:colors.third;
        }
    }
}
}
Pixel& EditorSession::paletteSlot(unsigned slot){
    if(slot>=colorCount())throw std::out_of_range("unavailable palette slot");
    return slotFor(engine_.palette(),category_,engine_.mode(),slot);
}
Pixel EditorSession::color(unsigned slot)const{
    if(slot>=colorCount())throw std::out_of_range("unavailable palette slot");
    return slotFor(engine_.state().palette,category_,engine_.mode(),slot);
}
void EditorSession::setColor(unsigned slot,Pixel c){
    paletteSlot(slot)=c;
    if(category_==Category::Brows)engine_.palette().linkBrows=false;
    if(category_==Category::Eyes&&slot==1)engine_.eyes().heterochromia=true;
    markDirty();
}
bool EditorSession::canPaint()const{
    if(!engine_.selected(category_))return false;
    switch(category_){case Category::Eyes:case Category::Brows:case Category::Mouth:case Category::Nose:return false;default:return true;}
}
Layer& EditorSession::layer(){
    if(!canPaint())throw std::logic_error("select an editable piece");
    return engine_.edit(category_).layer(channel_);
}
Point EditorSession::point(Rect viewport,int x,int y,float pressure)const{
    if(viewport.empty())throw std::invalid_argument("empty canvas viewport");
    const auto coord=[&](int v,int start,int extent){
        return static_cast<float>(std::clamp(v-start,0,extent))*engine_.canvasSize()/extent;
    };
    return {coord(x,viewport.x0,viewport.width()),coord(y,viewport.y0,viewport.height()),pressure};
}
bool EditorSession::beginStroke(Rect viewport,int x,int y,float pressure){
    if(strokeActive()||!canPaint()||viewport.empty()||x<viewport.x0||y<viewport.y0||x>=viewport.x1||y>=viewport.y1)return false;
    auto& target=layer();target.beginStroke(brush_,point(viewport,x,y,pressure));strokeLayer_=&target;
    return true;
}
void EditorSession::appendStroke(Rect viewport,int x,int y,float pressure){if(strokeLayer_&&!viewport.empty())strokeLayer_->appendPoint(point(viewport,x,y,pressure));}
void EditorSession::endStroke(){if(strokeLayer_){strokeLayer_->endStroke();strokeLayer_=nullptr;markDirty();}}
void EditorSession::cancelStroke(){if(strokeLayer_){strokeLayer_->cancelStroke();strokeLayer_=nullptr;}}
bool EditorSession::undo(){cancelStroke();if(!canPaint())return false;bool result=layer().undo();if(result)markDirty();return result;}
bool EditorSession::redo(){cancelStroke();if(!canPaint())return false;bool result=layer().redo();if(result)markDirty();return result;}
void EditorSession::stampImage(const std::filesystem::path& png){cancelStroke();brush_=loadImageBrush(png,ImageBrushMode::ColorStamp);}
float EditorSession::layerOpacity()const{
    if(auto* piece=engine_.editedPiece(category_)){
        auto it=piece->layers().find(channel_);
        if(it!=piece->layers().end())return it->second.opacity();
    }
    return 1;
}
void EditorSession::setLayerOpacity(float value){cancelStroke();layer().setOpacity(value);markDirty();}
void EditorSession::save(const std::filesystem::path& path){endStroke();engine_.saveProject(path);dirty_=false;}
ProjectLoadReport EditorSession::open(const std::filesystem::path& path){cancelStroke();auto report=engine_.loadProject(path);dirty_=false;return report;}
}
