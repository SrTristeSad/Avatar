#include "avatar/editor.hpp"
#include "avatar/png.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace avatar {
void CanvasViewport::setArea(int width,int height){
    width_=std::max(1,width);height_=std::max(1,height);clampPan();
}
void CanvasViewport::reset()noexcept{zoom_=1;panX_=panY_=0;}
Rect CanvasViewport::artwork()const noexcept{
    int fit=std::max(1,std::min(width_,height_)-36);
    int side=std::max(1,static_cast<int>(std::lround(fit*zoom_)));
    int x=static_cast<int>(std::lround((width_-side)*.5+panX_));
    int y=static_cast<int>(std::lround((height_-side)*.5+panY_));
    return {x,y,x+side,y+side};
}
void CanvasViewport::clampPan()noexcept{
    int side=artwork().width();
    const auto limit=[&](int area){return std::max(0.0,(area+side)*.5-std::min({24,area,side}));};
    panX_=std::clamp(panX_,-limit(width_),limit(width_));
    panY_=std::clamp(panY_,-limit(height_),limit(height_));
}
void CanvasViewport::zoomAt(int x,int y,double factor){
    if(!std::isfinite(factor)||factor<=0)throw std::invalid_argument("invalid zoom factor");
    auto old=artwork();
    double u=(x-old.x0)/static_cast<double>(old.width()),v=(y-old.y0)/static_cast<double>(old.height());
    zoom_=std::clamp(zoom_*factor,.5,8.0);
    if(zoom_==1){panX_=panY_=0;return;}
    auto next=artwork();
    panX_+=x-u*next.width()-next.x0;
    panY_+=y-v*next.height()-next.y0;
    clampPan();
}
void CanvasViewport::panBy(int dx,int dy)noexcept{panX_+=dx;panY_+=dy;clampPan();}
Image makeThumbnail(const Image& source,int size){
    if(size<16||size>192)throw std::invalid_argument("thumbnail size must be 16 to 192");
    Image out(size,size);
    auto bounds=source.alphaBounds();if(bounds.empty())return out;
    int maxSide=size-8;
    double scale=static_cast<double>(maxSide)/std::max(bounds.width(),bounds.height());
    int w=std::max(1,static_cast<int>(std::lround(bounds.width()*scale)));
    int h=std::max(1,static_cast<int>(std::lround(bounds.height()*scale)));
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        int x0=bounds.x0+x*bounds.width()/w;
        int x1=bounds.x0+((x+1)*bounds.width()+w-1)/w;
        int y0=bounds.y0+y*bounds.height()/h;
        int y1=bounds.y0+((y+1)*bounds.height()+h-1)/h;
        std::uint64_t a=0,r=0,g=0,b=0,n=0;
        for(int sy=y0;sy<y1;++sy)for(int sx=x0;sx<x1;++sx){
            auto p=source.at(sx,sy);a+=p.a;r+=p.r*p.a;g+=p.g*p.a;b+=p.b*p.a;++n;
        }
        if(a){
            auto div=[](std::uint64_t v,std::uint64_t d){return static_cast<std::uint8_t>((v+d/2)/d);};
            out.at((size-w)/2+x,(size-h)/2+y)={div(r,a),div(g,a),div(b,a),div(a,n)};
        }
    }
    return out;
}
std::vector<Point> shapePath(PaintTool tool,Point start,Point end){
    auto valid=[](float n){return std::isfinite(n)&&n>=0&&n<=8192;};
    if(!valid(start.x)||!valid(start.y)||!valid(end.x)||!valid(end.y))
        throw std::invalid_argument("invalid shape coordinates");
    start.pressure=end.pressure=1;
    if(tool==PaintTool::Stamp)return {end};
    if(tool==PaintTool::Line)return {start,end};
    if(tool!=PaintTool::Rectangle&&tool!=PaintTool::Ellipse)throw std::invalid_argument("invalid geometric tool");
    float left=std::min(start.x,end.x),right=std::max(start.x,end.x);
    float top=std::min(start.y,end.y),bottom=std::max(start.y,end.y);
    if(right-left<.01f||bottom-top<.01f)return {start,end};
    if(tool==PaintTool::Rectangle)return {{left,top,1},{right,top,1},{right,bottom,1},{left,bottom,1},{left,top,1}};
    constexpr float pi=3.14159265358979323846f;
    float rx=(right-left)*.5f,ry=(bottom-top)*.5f,cx=left+rx,cy=top+ry;
    // Smooth the outline without creating unbounded numbers of history points.
    int count=static_cast<int>(std::clamp(std::ceil(2*pi*std::max(rx,ry)/5),24.f,512.f));
    std::vector<Point> path;path.reserve(static_cast<std::size_t>(count)+1);
    for(int i=0;i<count;++i){
        float a=2*pi*i/count;
        path.push_back({std::clamp(cx+rx*std::cos(a),left,right),std::clamp(cy+ry*std::sin(a),top,bottom),1});
    }
    path.push_back(path.front());return path;
}
EditorSession::EditorSession(const std::filesystem::path& root,int size):engine_(root,size){}
void EditorSession::setCategory(Category c){categoryDirectory(c);cancelStroke();if(category_!=c)selection_.reset();category_=c;}
void EditorSession::setChannel(Channel c){
    if(c<Channel::Drawing||c>Channel::Light)throw std::invalid_argument("invalid painting channel");
    cancelStroke();channel_=c;
}
void EditorSession::setMode(Mode m){cancelStroke();auto before=engine_.mode();engine_.switchMode(m);if(before!=m){selection_.reset();markDirty();}}
void EditorSession::select(int ordinal){cancelStroke();auto before=engine_.selected(category_);engine_.select(category_,ordinal);if(before!=ordinal){selection_.reset();markDirty();}}
void EditorSession::rememberBrush(){
    if(activePreset_==brushPresets().size())imageBrush_=brush_;
    else modifiedPresets_[activePreset_]=brush_;
}
void EditorSession::usePreset(std::string_view id){
    auto presets=brushPresets();
    auto it=std::find_if(presets.begin(),presets.end(),[&](const BrushPreset& p){return p.id==id;});
    if(it==presets.end())throw std::invalid_argument("unknown brush preset");
    const auto index=static_cast<std::size_t>(it-presets.begin());
    if(index==activePreset_)return;
    cancelStroke();auto color=brush_.color;rememberBrush();
    if(!brush_.erase)previousPaintPreset_=activePreset_;
    auto saved=modifiedPresets_.find(index);
    brush_=saved==modifiedPresets_.end()?makeBrushPreset(id,color):saved->second;
    brush_.color=color;activePreset_=index;
}
void EditorSession::useImageBrush(){
    if(activePreset_==brushPresets().size())return;
    if(!imageBrush_)throw std::logic_error("no imported brush");
    cancelStroke();auto color=brush_.color;rememberBrush();
    if(!brush_.erase)previousPaintPreset_=activePreset_;
    brush_=*imageBrush_;brush_.color=color;activePreset_=brushPresets().size();
}
void EditorSession::toggleEraser(){
    if(!brush_.erase){usePreset("eraser");return;}
    if(previousPaintPreset_==brushPresets().size()&&imageBrush_)useImageBrush();
    else usePreset(brushPresets()[previousPaintPreset_].id);
}
void EditorSession::resetBrush(){
    cancelStroke();auto color=brush_.color;
    brush_=activePreset_==brushPresets().size()?imageDefault_.value():makeBrushPreset(brushPresets()[activePreset_].id,color);
    brush_.color=color;
}
void EditorSession::copyBrushPreferencesFrom(const EditorSession& other){
    if(this==&other)return;
    cancelStroke();brush_=other.brush_;activePreset_=other.activePreset_;
    previousPaintPreset_=other.previousPaintPreset_;modifiedPresets_=other.modifiedPresets_;
    imageBrush_=other.imageBrush_;imageDefault_=other.imageDefault_;
}
Image EditorSession::brushPreview(int width,int height)const{
    if(width<32||width>512||height<24||height>192)throw std::invalid_argument("invalid brush preview size");
    Layer preview(width,height,Blend::Normal);
    Brush sample=brush_;
    sample.size=std::min(sample.size,static_cast<float>(height)*.7f);
    if(sample.erase){
        Brush fill;fill.color={103,112,128,255};fill.size=static_cast<float>(height)*2;fill.usePressure=false;
        preview.paint({fill,{{0,height*.5f,1},{static_cast<float>(width),height*.5f,1}}});
    }
    preview.paint({sample,{{width*.10f,height*.65f,.25f},{width*.35f,height*.32f,.6f},
                          {width*.65f,height*.68f,1},{width*.90f,height*.35f,.4f}}});
    return preview.raster();
}
int EditorSession::previewResolution(int requested,bool adaptive)const{
    if(requested<1)throw std::invalid_argument("invalid preview resolution");
    return std::min({engine_.canvasSize(),requested,adaptive&&strokeLayer_?500:engine_.canvasSize()});
}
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
namespace {
template<class P> auto& fullPaletteSlot(P& p,PaletteField f){
    switch(f){
        case PaletteField::Skin:return p.skin;case PaletteField::Hair:return p.hair;
        case PaletteField::Iris:return p.iris;case PaletteField::Brow:return p.brow;
        case PaletteField::Outfit1:return p.outfit.primary;case PaletteField::Outfit2:return p.outfit.secondary;case PaletteField::Outfit3:return p.outfit.third;
        case PaletteField::Accessory:return p.accessory;case PaletteField::Blush:return p.blushColor;case PaletteField::IrisRight:return p.irisRight;
        case PaletteField::Line:return p.lineColor;case PaletteField::Background:return p.background;
        case PaletteField::HairExtra:return p.hairExtra;case PaletteField::HairExtra2:return p.hairExtra2;case PaletteField::ClothWhite:return p.clothWhite;
        case PaletteField::Shoe1:return p.shoe.primary;case PaletteField::Shoe2:return p.shoe.secondary;case PaletteField::Shoe3:return p.shoe.third;
        case PaletteField::ShoeDetail:return p.shoeDetail;
        case PaletteField::Upper1:return p.upper.primary;case PaletteField::Upper2:return p.upper.secondary;case PaletteField::Upper3:return p.upper.third;
        case PaletteField::Lower1:return p.lower.primary;case PaletteField::Lower2:return p.lower.secondary;case PaletteField::Lower3:return p.lower.third;
        case PaletteField::Shadow:return p.shadowColor;
    }
    throw std::out_of_range("unknown palette field");
}
}
Pixel paletteColor(const Palette& p,PaletteField field){return fullPaletteSlot(p,field);}
Pixel parseHexColor(std::string_view value){
    if(!value.empty()&&value.front()=='#')value.remove_prefix(1);
    if(value.size()!=6)throw std::invalid_argument("HEX requires six digits");
    unsigned rgb=0;
    for(char c:value){unsigned digit;
        if(c>='0'&&c<='9')digit=c-'0';else if(c>='a'&&c<='f')digit=c-'a'+10;
        else if(c>='A'&&c<='F')digit=c-'A'+10;else throw std::invalid_argument("invalid HEX color");
        rgb=rgb*16+digit;
    }
    return {static_cast<std::uint8_t>(rgb>>16),static_cast<std::uint8_t>(rgb>>8),static_cast<std::uint8_t>(rgb),255};
}
void EditorSession::setPaletteColor(PaletteField field,Pixel color){
    cancelStroke();color.a=255;fullPaletteSlot(engine_.palette(),field)=color;
    switch(field){
        case PaletteField::Brow:engine_.palette().linkBrows=false;break;
        case PaletteField::IrisRight:engine_.eyes().heterochromia=true;break;
        case PaletteField::Background:engine_.setBackground(true);break;
        case PaletteField::Line:engine_.effects().lineMode=1;engine_.setEffectsEnabled(true);engine_.setRawPreview(false);break;
        case PaletteField::Blush:if(engine_.effects().blush==0)engine_.effects().blush=.65f;engine_.setEffectsEnabled(true);engine_.setRawPreview(false);break;
        case PaletteField::Shadow:{auto& f=engine_.effects();if(f.strength==0&&f.cel==0&&f.castStrength==0)f.cel=.65f;
            engine_.setEffectsEnabled(true);engine_.setRawPreview(false);break;}
        default:break;
    }
    markDirty();
}
void EditorSession::resetAvatar(){cancelStroke();selection_.reset();engine_.resetCurrentMode();markDirty();}
void EditorSession::resetEffects(){cancelStroke();selection_.reset();engine_.resetEffects();markDirty();}
bool EditorSession::clearLayerPainting(){
    cancelStroke();auto p=existingLayer();if(!p||(!p->canUndo()&&!p->canRedo()))return false;
    layer().clearPainting();markDirty();return true;
}
std::optional<Pixel> EditorSession::layerTint()const{auto p=existingLayer();return p?p->tint():std::optional<Pixel>{};}
void EditorSession::setLayerTint(std::optional<Pixel> value){cancelStroke();layer().setTint(value);markDirty();}
AvatarExport EditorSession::exportPair(const std::filesystem::path& directory,std::string_view stem){
    endStroke();cancelSurfaceEdit();return engine_.exportPair(directory,stem);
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
bool EditorSession::pickBrushColor(Rect viewport,int x,int y,int previewSize){
    if(strokeActive()||viewport.empty()||x<viewport.x0||y<viewport.y0||x>=viewport.x1||y>=viewport.y1)return false;
    auto image=engine_.renderPreview(previewResolution(previewSize,false));
    int sx=static_cast<int>(static_cast<std::int64_t>(x-viewport.x0)*image.width()/viewport.width());
    int sy=static_cast<int>(static_cast<std::int64_t>(y-viewport.y0)*image.height()/viewport.height());
    const auto p=image.at(sx,sy);
    if(!p.a)return false;
    brush_.color={p.r,p.g,p.b,255};return true;
}
bool EditorSession::fillAt(Rect viewport,int x,int y){
    if(strokeActive()||!canPaint()||!layerVisible()||viewport.empty()||x<viewport.x0||y<viewport.y0||x>=viewport.x1||y>=viewport.y1)return false;
    auto p=point(viewport,x,y,1);int size=engine_.canvasSize();
    int px=std::clamp(static_cast<int>(p.x),0,size-1),py=std::clamp(static_cast<int>(p.y),0,size-1);
    bool changed=engine_.edit(category_).floodFill(channel_,px,py,brush_.color,fillOptions_,selection_);
    if(changed)markDirty();
    return changed;
}
void EditorSession::setSelectionMode(SelectionMode mode){
    if(mode<SelectionMode::Replace||mode>SelectionMode::Intersect)throw std::invalid_argument("invalid selection mode");
    cancelStroke();selectionMode_=mode;
}
void EditorSession::selectAll(){
    cancelStroke();int size=engine_.canvasSize();selection_=rectangleSelection(size,size,{0,0,size,size});
}
void EditorSession::clearSelection(){cancelStroke();selection_.reset();}
void EditorSession::invertCurrentSelection(){
    cancelStroke();int size=engine_.canvasSize();
    selection_=selection_?invertSelection(*selection_):rectangleSelection(size,size,{});
}
bool EditorSession::refineCurrentSelection(SelectionRefinement operation,int radius){
    if(!selection_)return false;
    cancelStroke();
    auto refined=refineSelection(*selection_,operation,radius);
    if(refined->spans()==selection_->spans()&&refined->coverages()==selection_->coverages())return false;
    selection_=std::move(refined);return true;
}
bool EditorSession::featherCurrentSelection(int radius){
    if(!selection_)return false;
    cancelStroke();auto refined=featherSelection(*selection_,radius);
    if(refined->spans()==selection_->spans()&&refined->coverages()==selection_->coverages())return false;
    selection_=std::move(refined);return true;
}
bool EditorSession::selectCurrentAlpha(){
    if(strokeActive()||!canPaint())return false;
    int size=engine_.canvasSize();auto existing=existingLayer();
    selection_=existing?existing->selectAlpha():rectangleSelection(size,size,{});
    return true;
}
bool EditorSession::deleteCurrentSelection(){
    if(strokeActive()||!canPaint()||!layerVisible()||!selection_||!selection_->pixelCount()||!existingLayer())return false;
    if(!layer().eraseSelected(selection_))return false;
    markDirty();return true;
}
bool EditorSession::cutCurrentSelection(){
    if(strokeActive()||!canPaint()||!layerVisible()||!selection_||!selection_->pixelCount()||!existingLayer())return false;
    auto crop=existingLayer()->copySelection(selection_);
    if(!crop||!layer().eraseSelected(selection_))return false;
    clipboard_=std::move(crop);markDirty();return true;
}
Rect EditorSession::clipboardBounds()const noexcept{
    if(!clipboard_)return {};
    const auto& p=*clipboard_;
    return {p.x,p.y,p.x+p.image->width(),p.y+p.image->height()};
}
bool EditorSession::copyCurrentSelection(){
    if(strokeActive()||!canPaint()||!layerVisible()||!existingLayer())return false;
    auto crop=existingLayer()->copySelection(selection_);
    if(!crop)return false;
    clipboard_=std::move(crop);return true;
}
bool EditorSession::pasteClipboard(){
    if(strokeActive()||!canPaint()||!layerVisible()||!clipboard_)return false;
    int size=engine_.canvasSize();
    auto next=rectangleSelection(size,size,clipboardBounds());
    if(!next->pixelCount()||!layer().pastePatch(*clipboard_))return false;
    selection_=std::move(next);markDirty();return true;
}
bool EditorSession::wandAt(Rect viewport,int x,int y){
    if(strokeActive()||!canPaint()||viewport.empty()||x<viewport.x0||y<viewport.y0||x>=viewport.x1||y>=viewport.y1)return false;
    auto p=point(viewport,x,y,1);int size=engine_.canvasSize();
    auto incoming=engine_.edit(category_).selectRegion(channel_,std::clamp(static_cast<int>(p.x),0,size-1),std::clamp(static_cast<int>(p.y),0,size-1),fillOptions_.tolerance,fillOptions_.contiguous);
    selection_=combineSelection(selection_,std::move(incoming),selectionMode_);return true;
}
void EditorSession::setPaintTool(PaintTool tool){
    if(tool<PaintTool::Freehand||tool>PaintTool::Surface)throw std::invalid_argument("invalid paint tool");
    cancelStroke();paintTool_=tool;
}
void EditorSession::setSurfaceStyle(SurfaceStyle style){
    if(style.mode<SurfaceMode::Linear||style.mode>SurfaceMode::Knit||!std::isfinite(style.opacity)||
       (style.mode==SurfaceMode::ImagePattern&&!style.image.get()))
        throw std::invalid_argument("invalid surface style");
    style.opacity=std::clamp(style.opacity,0.f,1.f);
    if(surfaceEdit_){pendingShape_.reset();surfaceEdit_->paint.style=style;}
    else cancelStroke();
    surfaceStyle_=std::move(style);
}
std::span<const SurfacePreset> builtInSurfacePresets(){
    static const std::array<SurfacePreset,8> presets{{
        {"Sombra suave",{SurfaceMode::Linear,{45,35,55,210},{45,35,55,0},.8f},{120,90,true}},
        {"Luz radial",{SurfaceMode::Radial,{255,240,210,230},{255,240,210,0},.65f},{100,0,true}},
        {"Listras clássicas",{SurfaceMode::Stripes,{40,50,85,255},{235,225,210,255},.9f},{48,0,true}},
        {"Xadrez",{SurfaceMode::Checker,{80,35,45,255},{220,195,160,255},.85f},{24,0,true}},
        {"Poá",{SurfaceMode::Dots,{255,240,210,255},{110,50,75,255},.9f},{32,0,true}},
        {"Algodão tramado",{SurfaceMode::Woven,{110,94,80,200},{220,202,180,190},.45f},{8,0,true}},
        {"Sarja / jeans",{SurfaceMode::Twill,{30,55,100,220},{110,150,195,210},.55f},{9,0,true}},
        {"Malha de tricô",{SurfaceMode::Knit,{200,170,130,255},{95,65,50,220},.7f},{20,0,true}}
    }};
    return presets;
}
void EditorSession::setSurfaceGeometry(SurfaceGeometry value){
    value=normalizeSurfaceGeometry(value);
    if(surfaceEdit_){
        pendingShape_.reset();
        if(value.length!=surfaceGeometry_.length||value.angle!=surfaceGeometry_.angle)
            surfaceEdit_->paint.end=surfaceEndpoint(surfaceEdit_->paint.start,value);
    }else cancelStroke();
    surfaceGeometry_=value;
}
namespace {
bool validMaterialName(std::string_view name){
    if(name.empty()||name.size()>96||name.front()==' '||name.back()==' ')return false;
    // Valid UTF-8 scalar values, excluding ASCII controls; names stay portable across Win32 and Linux.
    for(std::size_t i=0;i<name.size();){
        unsigned char lead=static_cast<unsigned char>(name[i++]);
        if(lead<0x80){if(lead<32||lead==127)return false;continue;}
        int extra=lead>=0xc2&&lead<=0xdf?1:lead>=0xe0&&lead<=0xef?2:lead>=0xf0&&lead<=0xf4?3:0;
        if(!extra||i+extra>name.size())return false;
        unsigned cp=lead&((1u<<(6-extra))-1);
        for(int n=0;n<extra;++n){unsigned char c=static_cast<unsigned char>(name[i++]);if((c&0xc0)!=0x80)return false;cp=(cp<<6)|(c&63);}
        if(cp<(extra==1?0x80u:extra==2?0x800u:0x10000u)||cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff))return false;
    }
    return true;
}
}
void EditorSession::validateMaterials(std::vector<SurfacePreset>& list){
    if(list.size()>maxCustomMaterials)throw std::length_error("material library has too many presets");
    std::vector<const Image*> images;std::size_t bytes=0;
    for(auto it=list.begin();it!=list.end();++it){
        if(!validMaterialName(it->name)||std::any_of(list.begin(),it,[&](const auto& p){return p.name==it->name;}))
            throw std::invalid_argument("invalid or duplicate material name");
        it->style=normalizeSurfaceStyle(it->style);it->geometry=normalizeSurfaceGeometry(it->geometry);
        auto* image=it->style.image.get();
        if(image&&std::find(images.begin(),images.end(),image)==images.end()){
            images.push_back(image);bytes+=image->pixels().size()*sizeof(Pixel);
            if(bytes>maxMaterialImageBytes)throw std::length_error("material library PNG memory limit");
        }
    }
}
void EditorSession::useMaterialPreset(std::size_t index){
    auto built=builtInSurfacePresets();auto preset=index<built.size()?built[index]:materials_.at(index-built.size());
    if(paintTool_!=PaintTool::Surface)setPaintTool(PaintTool::Surface);
    setSurfaceStyle(preset.style);setSurfaceGeometry(preset.geometry);
}
std::size_t EditorSession::saveCustomMaterial(std::string name){
    auto next=materials_;
    auto found=std::find_if(next.begin(),next.end(),[&](const auto& p){return p.name==name;});
    auto index=static_cast<std::size_t>(found-next.begin());
    SurfacePreset preset{std::move(name),surfaceStyle_,surfaceGeometry_};
    if(found==next.end())next.push_back(std::move(preset));else *found=std::move(preset);
    validateMaterials(next);materials_=std::move(next);return index;
}
bool EditorSession::removeCustomMaterial(std::size_t index){
    if(index>=materials_.size())return false;
    materials_.erase(materials_.begin()+index);return true;
}
void EditorSession::copyMaterialLibraryFrom(const EditorSession& other){materials_=other.materials_;surfaceStyle_=other.surfaceStyle_;surfaceGeometry_=other.surfaceGeometry_;}
void EditorSession::importSurfaceImage(const std::filesystem::path& png){
    auto style=surfaceStyle_;style.image=BrushImage(loadPng(png,BrushImage::maxDimension));style.mode=SurfaceMode::ImagePattern;
    setSurfaceStyle(std::move(style));
}
bool EditorSession::canEditLastSurface()const{
    auto* l=existingLayer();return canPaint()&&l&&l->canEditLastSurface();
}
bool EditorSession::beginSurfaceEdit(){
    cancelStroke();if(!canEditLastSurface())return false;
    const auto* l=existingLayer();auto base=l->prepareSurfaceEdit();if(!base)return false;
    const auto& last=l->strokes().back();
    surfaceEdit_=SurfaceEditing{std::move(*base),*last.surface,last.selection,surfaceStyle_,surfaceGeometry_};
    surfaceGeometry_=surfaceGeometryFromAxis(last.surface->start,last.surface->end,surfaceGeometry_.precise);surfaceStyle_=last.surface->style;paintTool_=PaintTool::Surface;return true;
}
void EditorSession::cancelSurfaceEdit(){
    if(!surfaceEdit_)return;
    pendingShape_.reset();surfaceStyle_=std::move(surfaceEdit_->previousStyle);surfaceGeometry_=surfaceEdit_->previousGeometry;surfaceEdit_.reset();
}
bool EditorSession::applySurfaceEdit(){
    if(!surfaceEdit_||strokeActive())return false;
    const auto& s=*surfaceEdit_;
    if(!canEditLastSurface()||!layer().replaceLastSurface(s.base,s.paint.style,s.paint.start,s.paint.end)){
        cancelSurfaceEdit();return false;
    }
    surfaceEdit_.reset();markDirty();return true;
}
std::optional<SurfaceDraft> EditorSession::pendingSurface()const{
    if(pendingShape_&&pendingShape_->surface){
        const auto& shape=*pendingShape_;
        if(surfaceEdit_){
            auto draft=surfaceEdit_->paint;
            if(std::hypot(shape.end.x-shape.start.x,shape.end.y-shape.start.y)>=.01f){draft.start=shape.start;draft.end=shape.end;}
            return SurfaceDraft{draft,surfaceEdit_->selection,&surfaceEdit_->base};
        }
        if(std::hypot(shape.end.x-shape.start.x,shape.end.y-shape.start.y)<.01f)return {};
        return SurfaceDraft{SurfacePaint{*shape.surface,shape.start,shape.end,{}},shape.selection,nullptr};
    }
    if(surfaceEdit_)return SurfaceDraft{surfaceEdit_->paint,surfaceEdit_->selection,&surfaceEdit_->base};
    return {};
}
Image EditorSession::renderSurfacePreview(int size){
    auto draft=pendingSurface();
    if(!draft||!canPaint())return engine_.renderPreview(size);
    return engine_.renderSurfacePreview(size,category_,channel_,*draft);
}
void EditorSession::setDrawingAssist(DrawingAssist a){
    if(a.guide<GuideMode::None||a.guide>GuideMode::Diagonal45||!std::isfinite(a.gridSpacing)||!std::isfinite(a.axisX)||!std::isfinite(a.axisY))
        throw std::invalid_argument("invalid drawing assist");
    a.gridSpacing=std::clamp(a.gridSpacing,4.f,256.f);a.stabilization=std::clamp(a.stabilization,0,100);
    a.axisX=std::clamp(a.axisX,0.f,1.f);a.axisY=std::clamp(a.axisY,0.f,1.f);
    cancelStroke();assist_=a;
}
std::optional<StrokeSymmetry> EditorSession::symmetry()const{
    if(!assist_.verticalSymmetry&&!assist_.horizontalSymmetry)return {};
    float n=static_cast<float>(engine_.canvasSize());
    return StrokeSymmetry{assist_.verticalSymmetry,assist_.horizontalSymmetry,n*assist_.axisX,n*assist_.axisY};
}
Point EditorSession::constrain(Point p,Point anchor,bool directional)const{
    float n=static_cast<float>(engine_.canvasSize());
    if(!std::isfinite(p.pressure))throw std::invalid_argument("invalid pressure");
    p.pressure=std::clamp(p.pressure,0.f,1.f);
    if(assist_.guide==GuideMode::Grid){
        p.x=std::clamp(std::round(p.x/assist_.gridSpacing)*assist_.gridSpacing,0.f,n);
        p.y=std::clamp(std::round(p.y/assist_.gridSpacing)*assist_.gridSpacing,0.f,n);
    }else if(directional){
        if(assist_.guide==GuideMode::Horizontal)p.y=anchor.y;
        else if(assist_.guide==GuideMode::Vertical)p.x=anchor.x;
        else if(assist_.guide==GuideMode::Diagonal45){
            float dx=p.x-anchor.x,dy=p.y-anchor.y;
            int oct=static_cast<int>(std::lround(std::atan2(dy,dx)/.78539816339f));
            constexpr int xs[]{1,1,0,-1,-1,-1,0,1},ys[]{0,1,1,1,0,-1,-1,-1};
            int i=(oct+8)%8,x=xs[i],y=ys[i];
            float t=std::max(0.f,(dx*x+dy*y)/(x*x+y*y));
            if(x)t=std::min(t,x>0?n-anchor.x:anchor.x);
            if(y)t=std::min(t,y>0?n-anchor.y:anchor.y);
            p.x=anchor.x+t*x;p.y=anchor.y+t*y;
        }
    }
    return p;
}
std::vector<Point> EditorSession::shapePreview()const{
    if(!pendingShape_)return surfaceEdit_?std::vector<Point>{surfaceEdit_->paint.start,surfaceEdit_->paint.end}:std::vector<Point>{};
    if(paintTool_==PaintTool::Lasso){auto path=lassoPath_;if(path.size()>1)path.push_back(path.front());return path;}
    if(paintTool_==PaintTool::Surface)return {pendingShape_->start,pendingShape_->end};
    if(pendingShape_->currentTransform)return transformOutline(*pendingShape_->selection,*pendingShape_->currentTransform);
    return shapePath(paintTool_==PaintTool::SelectRectangle?PaintTool::Rectangle:paintTool_==PaintTool::Surface?PaintTool::Line:paintTool_,pendingShape_->start,pendingShape_->end);
}
bool EditorSession::beginStroke(Rect viewport,int x,int y,float pressure){
    if(strokeActive()||!canPaint()||viewport.empty()||x<viewport.x0||y<viewport.y0||x>=viewport.x1||y>=viewport.y1)return false;
    bool selecting=paintTool_==PaintTool::SelectRectangle||paintTool_==PaintTool::Lasso;
    if(!selecting&&(!layerVisible()||(!surfaceEdit_&&selection_&&!selection_->pixelCount())))return false;
    auto p=point(viewport,x,y,pressure);
    if(paintTool_==PaintTool::Eyedropper||paintTool_==PaintTool::Fill||paintTool_==PaintTool::MagicWand)return false;
    if(paintTool_==PaintTool::TransformMove)return beginTransformDrag(viewport,x,y);
    if(!selecting)p=constrain(p,p,false);
    if(paintTool_==PaintTool::Lasso)lassoPath_={p};
    if(paintTool_!=PaintTool::Freehand){
        pendingShape_=PendingShape{normalizeBrush(brush_),p,p,selection_};
        if(paintTool_==PaintTool::Surface){
            pendingShape_->surface=surfaceStyle_;if(surfaceEdit_)pendingShape_->selection=surfaceEdit_->selection;
            if(surfaceGeometry_.precise)pendingShape_->end=surfaceEndpoint(p,surfaceGeometry_);
        }
        return true;
    }
    auto& target=layer();target.beginStroke(brush_,p,selection_,symmetry());strokeLayer_=&target;
    guideAnchor_=filteredPoint_=lastRaw_=p;
    return true;
}
Point EditorSession::transformPoint(Rect viewport,int x,int y)const{
    if(viewport.empty())throw std::invalid_argument("empty canvas viewport");
    auto coord=[&](int p,int origin,int extent){
        return static_cast<float>(std::clamp((static_cast<double>(p)-origin)*engine_.canvasSize()/extent,-8192.,16384.));
    };
    return {coord(x,viewport.x0,viewport.width()),coord(y,viewport.y0,viewport.height()),1};
}
std::optional<SelectionTransform> EditorSession::pendingSelectionTransform()const noexcept{
    return pendingShape_?pendingShape_->currentTransform:std::nullopt;
}
bool EditorSession::beginTransformDrag(Rect viewport,int x,int y,SelectionTransform initial,std::optional<TransformHandle> handle){
    if(strokeActive()||paintTool_!=PaintTool::TransformMove||!canPaint()||!layerVisible()||
       !selection_||!selection_->pixelCount()||viewport.empty())return false;
    auto p=transformPoint(viewport,x,y);
    if(!handle){
        // Test the original mask at the inverse transformed click, including staged slider settings.
        auto outline=transformOutline(*selection_,initial);
        auto a=outline[0],b=outline[1],d=outline[3];auto bounds=selectionBounds(*selection_);
        double ux=b.x-a.x,uy=b.y-a.y,vx=d.x-a.x,vy=d.y-a.y;
        double u=((p.x-a.x)*ux+(p.y-a.y)*uy)/(ux*ux+uy*uy);
        double v=((p.x-a.x)*vx+(p.y-a.y)*vy)/(vx*vx+vy*vy);
        if(u<0||u>=1||v<0||v>=1||!selection_->contains(bounds.x0+static_cast<int>(u*bounds.width()),bounds.y0+static_cast<int>(v*bounds.height())))return false;
    }else{(void)dragTransformHandle(*selection_,initial,*handle,p,p);}
    pendingShape_=PendingShape{normalizeBrush(brush_),p,p,selection_,initial,initial,handle};return true;
}
Image EditorSession::renderTransformPreview(int size,SelectionTransform transform){
    if(!canPaint()||!layerVisible()||!selection_||!selection_->pixelCount()||!existingLayer()||strokeLayer_)
        return engine_.renderPreview(size);
    if(transform.dx==0&&transform.dy==0&&transform.angle==0&&transform.scaleX==1&&transform.scaleY==1)
        return engine_.renderPreview(size);
    return layer().previewTransform(selection_,transform,[&]{return engine_.renderPreview(size);});
}
void EditorSession::appendLasso(Point p){
    if(!lassoPath_.empty()&&std::hypot(p.x-lassoPath_.back().x,p.y-lassoPath_.back().y)<.5f)return;
    if(lassoPath_.size()>=4096){
        std::vector<Point> reduced;reduced.reserve(2049);
        for(std::size_t i=0;i<lassoPath_.size();i+=2)reduced.push_back(lassoPath_[i]);
        reduced.push_back(lassoPath_.back());lassoPath_=std::move(reduced);
    }
    lassoPath_.push_back(p);
}
bool EditorSession::transformCurrentSelection(SelectionTransform transform){
    if(strokeActive()||!canPaint()||!layerVisible()||!selection_||!selection_->pixelCount()||!existingLayer())return false;
    auto next=transformedSelection(*selection_,transform);
    if(!layer().transformSelection(selection_,transform))return false;
    selection_=std::move(next);markDirty();return true;
}
void EditorSession::appendStroke(Rect viewport,int x,int y,float pressure){
    if(viewport.empty())return;
    if(pendingShape_){
        auto& shape=*pendingShape_;
        if(shape.initialTransform){
            shape.end=transformPoint(viewport,x,y);auto t=*shape.initialTransform;
            if(shape.handle)t=dragTransformHandle(*shape.selection,t,*shape.handle,shape.start,shape.end);
            else{
                t.dx=std::clamp(t.dx+std::round(shape.end.x-shape.start.x),-8192.f,8192.f);
                t.dy=std::clamp(t.dy+std::round(shape.end.y-shape.start.y),-8192.f,8192.f);
            }
            shape.currentTransform=t;
        }else if(paintTool_==PaintTool::Surface&&surfaceGeometry_.precise){
            auto p=point(viewport,x,y,pressure);shape.start=constrain(p,p,false);shape.end=surfaceEndpoint(shape.start,surfaceGeometry_);
        }else{
            shape.end=point(viewport,x,y,pressure);
            if(paintTool_==PaintTool::Lasso)appendLasso(shape.end);
            else if(paintTool_!=PaintTool::SelectRectangle)shape.end=constrain(shape.end,shape.start,paintTool_==PaintTool::Line||paintTool_==PaintTool::Surface);
        }
    }
    else if(strokeLayer_){CanvasSample sample{x,y,pressure};appendStroke(viewport,std::span<const CanvasSample>(&sample,1));}
}
void EditorSession::appendStroke(Rect viewport,std::span<const CanvasSample> samples){
    if(viewport.empty()||samples.empty())return;
    if(pendingShape_&&paintTool_==PaintTool::Lasso){for(auto sample:samples)appendStroke(viewport,sample.x,sample.y,sample.pressure);return;}
    if(pendingShape_){auto sample=samples.back();appendStroke(viewport,sample.x,sample.y,sample.pressure);return;}
    if(!strokeLayer_)return;
    std::vector<Point> points;points.reserve(samples.size());
    Point filtered=filteredPoint_,raw=lastRaw_;
    const float gain=1.f/(1.f+assist_.stabilization*.1f);
    for(auto sample:samples){
        raw=constrain(point(viewport,sample.x,sample.y,sample.pressure),guideAnchor_,true);
        filtered=assist_.stabilization?Point{filtered.x+(raw.x-filtered.x)*gain,filtered.y+(raw.y-filtered.y)*gain,filtered.pressure+(raw.pressure-filtered.pressure)*gain}:raw;
        // Grid snapping must remain exact; directional guides project every filtered sample.
        points.push_back(constrain(filtered,guideAnchor_,true));
    }
    strokeLayer_->appendPoints(points);filteredPoint_=filtered;lastRaw_=raw;
}
void EditorSession::endStroke(){
    if(pendingShape_){
        if(paintTool_==PaintTool::Lasso){
            int size=engine_.canvasSize();auto incoming=polygonSelection(size,size,lassoPath_);
            selection_=combineSelection(selection_,std::move(incoming),selectionMode_);
            pendingShape_.reset();lassoPath_.clear();
        }else if(paintTool_==PaintTool::TransformMove){
            auto transform=*pendingShape_->currentTransform;pendingShape_.reset();
            transformCurrentSelection(transform);
        }else if(paintTool_==PaintTool::SelectRectangle){
            auto a=pendingShape_->start,b=pendingShape_->end;int size=engine_.canvasSize();
            Rect area{static_cast<int>(std::floor(std::min(a.x,b.x))),static_cast<int>(std::floor(std::min(a.y,b.y))),
                      static_cast<int>(std::ceil(std::max(a.x,b.x))),static_cast<int>(std::ceil(std::max(a.y,b.y)))};
            selection_=combineSelection(selection_,rectangleSelection(size,size,area),selectionMode_);
            pendingShape_.reset();
        }else if(paintTool_==PaintTool::Surface){
            auto shape=std::move(*pendingShape_);pendingShape_.reset();
            if(std::hypot(shape.end.x-shape.start.x,shape.end.y-shape.start.y)>=.01f){
                if(!surfaceGeometry_.precise)surfaceGeometry_=surfaceGeometryFromAxis(shape.start,shape.end);
                if(surfaceEdit_){surfaceEdit_->paint.start=shape.start;surfaceEdit_->paint.end=shape.end;}
                else if(engine_.edit(category_).paintSurface(channel_,*shape.surface,shape.start,shape.end,std::move(shape.selection)))markDirty();
            }
        }else{
            auto points=shapePreview();
            Stroke stroke{pendingShape_->brush,std::move(points),{},pendingShape_->selection};stroke.symmetry=symmetry();layer().paint(std::move(stroke));pendingShape_.reset();markDirty();
        }
    }else if(strokeLayer_){if(assist_.stabilization)strokeLayer_->appendPoint(lastRaw_);strokeLayer_->endStroke();strokeLayer_=nullptr;markDirty();}
}
void EditorSession::cancelStroke(){
    pendingShape_.reset();lassoPath_.clear();cancelSurfaceEdit();
    if(strokeLayer_){strokeLayer_->cancelStroke();strokeLayer_=nullptr;}
}
bool EditorSession::undo(){cancelStroke();if(!canPaint()||!canUndo())return false;bool result=layer().undo();if(result)markDirty();return result;}
bool EditorSession::redo(){cancelStroke();if(!canPaint()||!canRedo())return false;bool result=layer().redo();if(result)markDirty();return result;}
void EditorSession::stampImage(const std::filesystem::path& png,ImageBrushMode mode){
    auto imported=loadImageBrush(png,mode,brush_.color);
    cancelStroke();rememberBrush();
    if(!brush_.erase&&activePreset_!=brushPresets().size())previousPaintPreset_=activePreset_;
    brush_=imported;imageDefault_=imported;imageBrush_=imported;activePreset_=brushPresets().size();
}
const Layer* EditorSession::existingLayer()const{
    if(auto* piece=engine_.editedPiece(category_)){
        auto it=piece->layers().find(channel_);
        if(it!=piece->layers().end())return &it->second;
    }
    return nullptr;
}
bool EditorSession::canUndo()const{auto p=existingLayer();return p&&p->canUndo();}
bool EditorSession::canRedo()const{auto p=existingLayer();return p&&p->canRedo();}
float EditorSession::layerBlur()const{auto p=existingLayer();return p?p->blur():0;}
bool EditorSession::layerVisible()const{auto p=existingLayer();return !p||p->visible();}
void EditorSession::setLayerBlur(float value){cancelStroke();layer().setBlur(value);markDirty();}
void EditorSession::setLayerVisible(bool value){cancelStroke();layer().setVisible(value);markDirty();}
float EditorSession::layerOpacity()const{
    if(auto* piece=engine_.editedPiece(category_)){
        auto it=piece->layers().find(channel_);
        if(it!=piece->layers().end())return it->second.opacity();
    }
    return 1;
}
Blend EditorSession::layerBlend()const{
    if(auto* piece=engine_.editedPiece(category_)){
        auto it=piece->layers().find(channel_);
        if(it!=piece->layers().end())return it->second.blend();
    }
    return channel_==Channel::Light?Blend::Screen:
           (channel_==Channel::Shadow||channel_==Channel::Texture)?Blend::Multiply:Blend::Normal;
}
void EditorSession::setLayerBlend(Blend value){
    if(value<Blend::Normal||value>Blend::Add)throw std::invalid_argument("invalid blend");
    cancelStroke();layer().setBlend(value);markDirty();
}
Image EditorSession::assetThumbnail(int ordinal,int size){
    return assetThumbnail(category_,ordinal,size);
}
Image EditorSession::assetThumbnail(Category category,int ordinal,int size){
    const auto& asset=engine_.catalog().at(engine_.mode(),category,ordinal);
    auto it=std::find_if(thumbnails_.begin(),thumbnails_.end(),[&](const Thumb& entry){return entry.path==asset.path&&entry.size==size;});
    if(it!=thumbnails_.end()){it->used=++thumbnailClock_;return it->image;}
    auto image=makeThumbnail(loadPng(asset.path),size);
    if(thumbnails_.size()>=48){
        auto oldest=std::min_element(thumbnails_.begin(),thumbnails_.end(),[](const Thumb& a,const Thumb& b){return a.used<b.used;});
        thumbnails_.erase(oldest);
    }
    thumbnails_.push_back({asset.path,size,image,++thumbnailClock_});
    return image;
}
const std::array<int,38>& eyeStyleIds() noexcept{
    static constexpr auto ids=[]{
        std::array<int,38> result{};std::size_t index=0;
        for(int i=0;i<=38;++i)if(i!=7)result[index++]=i;
        return result;
    }();
    return ids;
}
std::optional<Pixel> suggestedEyeColor(int style) noexcept{
    static constexpr std::array<std::uint32_t,9> suggested{0xC9273C,0xB8223F,0xD33F48,0xAB94D1,0xDFDEED,0x71C8EF,0xEDB142,0xD96A35,0xE9C766};
    if(style<30||style>38)return {};
    auto c=suggested[style-30];
    return Pixel{static_cast<std::uint8_t>(c>>16),static_cast<std::uint8_t>(c>>8),static_cast<std::uint8_t>(c),255};
}
void EditorSession::selectEyeShape(int ordinal){
    cancelStroke();engine_.select(Category::Eyes,ordinal);markDirty();
}
int EditorSession::eyeStyle(EyeSide side)const noexcept{
    const auto& e=engine_.state().eyes;return side==EyeSide::Right?e.rightStyle:e.style;
}
Pixel EditorSession::eyeColor(EyeSide side)const noexcept{
    const auto& p=engine_.state().palette;return side==EyeSide::Right?p.irisRight:p.iris;
}
void EditorSession::setEyeStyle(EyeSide side,int style){
    if(style<0||style>38)throw std::out_of_range("invalid iris model");
    cancelStroke();
    auto& e=engine_.eyes();
    bool changedStyle=(side==EyeSide::Right?e.rightStyle:e.style)!=style;
    // Shapes 1–3 have one or both eyes closed. Model 4 has both open.
    int shape=engine_.selected(Category::Eyes);
    bool closed=shape<=1||(side==EyeSide::Left&&shape==2)||(side==EyeSide::Right&&shape==3);
    int count=static_cast<int>(engine_.catalog().list(engine_.mode(),Category::Eyes).size());
    if(closed&&count>=2)engine_.select(Category::Eyes,std::min(count,4));
    if(side==EyeSide::Right){e.rightStyle=style;e.heterochromia=true;}
    else{e.style=style;if(!e.heterochromia)e.rightStyle=style;}
    engine_.setRawPreview(false);
    if(changedStyle)if(auto value=suggestedEyeColor(style)){
        if(side==EyeSide::Right)engine_.palette().irisRight=*value;else engine_.palette().iris=*value;
    }
    markDirty();
}
void EditorSession::setEyeColor(EyeSide side,Pixel value){
    cancelStroke();
    auto& p=engine_.palette();
    if(side==EyeSide::Right){p.irisRight=value;engine_.eyes().heterochromia=true;}else p.iris=value;
    markDirty();
}
void EditorSession::setHeterochromia(bool enabled){cancelStroke();engine_.eyes().heterochromia=enabled;markDirty();}
void EditorSession::setEyePupil(float value){
    if(!std::isfinite(value)||value<.15f||value>.85f)throw std::invalid_argument("invalid pupil size");
    cancelStroke();engine_.eyes().pupil=value;engine_.setRawPreview(false);markDirty();
}
void EditorSession::setEyeShine(float value){
    if(!std::isfinite(value)||value<0||value>1)throw std::invalid_argument("invalid iris shine");
    cancelStroke();engine_.eyes().shine=value;engine_.setRawPreview(false);markDirty();
}
void EditorSession::resetEyes(){
    cancelStroke();engine_.eyes()=EyeSettings{};engine_.effects().lineEyes=false;
    auto& p=engine_.palette();p.iris=Palette{}.iris;p.irisRight=Palette{}.irisRight;
    markDirty();
}
Image EditorSession::eyeThumbnail(EyeSide side,int style,int size)const{
    if(size<16||size>192||style<0||style>38)throw std::invalid_argument("invalid iris thumbnail");
    const auto& e=engine_.state().eyes;
    auto color=style==eyeStyle(side)?eyeColor(side):suggestedEyeColor(style).value_or(eyeColor(side));
    return irisPreview(color,style,e.pupil,e.shine,size);
}
void EditorSession::setLayerOpacity(float value){cancelStroke();layer().setOpacity(value);markDirty();}
void EditorSession::save(const std::filesystem::path& path){endStroke();cancelSurfaceEdit();engine_.saveProject(path);dirty_=false;}
ProjectLoadReport EditorSession::open(const std::filesystem::path& path){cancelStroke();auto report=engine_.loadProject(path);selection_.reset();dirty_=false;return report;}
}
