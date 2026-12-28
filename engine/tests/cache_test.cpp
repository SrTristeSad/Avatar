#include "avatar/character.hpp"
#include "avatar/png.hpp"
#include <chrono>
#include <filesystem>
#include <iostream>
#include <stdexcept>
using namespace avatar;
namespace fs=std::filesystem;
#define CHECK(x) do{if(!(x))throw std::runtime_error("check failed: " #x);}while(0)
namespace{
constexpr int size=256;
struct Temp{
    fs::path path;
    Temp(){path=fs::temp_directory_path()/("avatar-cache-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));fs::create_directory(path);}
    ~Temp(){std::error_code ec;fs::remove_all(path,ec);}
};
Image area(int x0,int y0,int x1,int y1,Pixel color){
    Image out(size,size);for(int y=y0;y<y1;++y)for(int x=x0;x<x1;++x)out.at(x,y)=color;return out;
}
void asset(const fs::path& root,Mode mode,Category c,const char* name,const Image& image){
    auto p=root/"assets"/modeDirectory(mode)/categoryDirectory(c);
    fs::create_directories(p);savePng(p/name,image);
}
void sameCrop(const Image& full,const Image& crop,Rect rect){
    CHECK(crop.width()==rect.width()&&crop.height()==rect.height());
    for(int y=0;y<crop.height();++y)for(int x=0;x<crop.width();++x)
        CHECK(crop.at(x,y)==full.at(x+rect.x0,y+rect.y0));
}
}
int main(){
    Temp t;
    constexpr Pixel white{255,255,255,255}, yellow{255,255,0,255},green{0,255,0,255},red{255,0,0,255};
    for(auto mode:{Mode::Portrait,Mode::WholeBody}){
        asset(t.path,mode,Category::Body,"001.png",area(48,20,208,236,white));
        asset(t.path,mode,Category::Outfit,"001.png",area(48,128,208,236,yellow));
        asset(t.path,mode,Category::FrontHair,"001.png",area(60,10,200,120,red));
        asset(t.path,mode,Category::FrontHair,"002.png",area(80,20,220,125,red));
        asset(t.path,mode,Category::Eyes,"001.png",area(105,100,155,116,{0,255,255,255}));
        asset(t.path,mode,Category::Mouth,"001.png",area(110,119,147,125,{128,128,128,255}));
    }
    CharacterEngine engine(t.path,size);
    engine.select(Category::FrontHair,1);engine.effects().castStrength=.8f;engine.effects().angle=0;
    auto first=engine.render();auto s=engine.renderStats();CHECK(s.materialMisses==5&&s.frameHits==0);
    auto copy=engine.render();CHECK(copy.pixels()==first.pixels());
    CHECK(engine.renderStats().frameHits==1);
    copy.at(10,10)=green;CHECK(engine.render().pixels()==first.pixels());
    // Mutable API references must still invalidate the proper cache.
    auto& p=engine.palette();
    p.outfit.primary={100,90,180,255};
    engine.resetRenderStats();
    auto recolored=engine.render();s=engine.renderStats();
    CHECK(recolored.pixels()!=first.pixels());CHECK(s.materialMisses==1&&s.materialHits==4);
    engine.eyes().style=3;
    engine.resetRenderStats();
    auto eye=engine.render();s=engine.renderStats();
    CHECK(s.materialMisses==1&&s.materialHits==4);
    auto& layer=engine.edit(Category::Outfit).layer(Channel::Drawing);
    auto statsBefore=engine.render();
    engine.resetRenderStats();
    layer.beginStroke(Brush{green,14,.3f,1,false,false},{120,175,1});
    auto stamp=engine.render();s=engine.renderStats();
    CHECK(stamp.pixels()!=statsBefore.pixels());CHECK(s.materialMisses==0&&s.materialHits==5&&s.paintMisses==1);
    layer.appendPoint({145,182,1});auto live=engine.render();
    CHECK(live.pixels()!=stamp.pixels());
    layer.endStroke();CHECK(engine.render().pixels()==live.pixels());
    CHECK(layer.undo());CHECK(engine.render().pixels()==statsBefore.pixels());
    CHECK(layer.redo());CHECK(engine.render().pixels()==live.pixels());
    layer.setBlur(.8f);auto blurred=engine.render();
    CHECK(blurred.pixels()!=live.pixels());
    layer.setVisible(false);CHECK(engine.render().pixels()==statsBefore.pixels());
    layer.setVisible(true);CHECK(engine.render().pixels()==blurred.pixels());
    engine.select(Category::FrontHair,2);engine.resetRenderStats();
    auto cast=engine.render();s=engine.renderStats();
    CHECK(cast.pixels()!=blurred.pixels());CHECK(s.materialMisses==3&&s.materialHits==2);
    // Compare cached output to freshly calculated output for all major states.
    engine.setRenderCacheBudget(0);auto uncached=engine.render();
    CHECK(cast.pixels()==uncached.pixels());
    CHECK(engine.renderStats().cachedPieceBytes==0&&engine.renderStats().cachedFrameBytes==0);
    engine.setRenderCacheBudget(1024);
    engine.resetRenderStats();
    CHECK(engine.render().pixels()==uncached.pixels());
    CHECK(engine.renderStats().evictions>0&&engine.renderStats().cachedPieceBytes<=1024);
    engine.setRenderCacheBudget(64*1024*1024);
    engine.switchMode(Mode::WholeBody);
    engine.select(Category::FrontHair,1);
    engine.setRawPreview(true);auto raw=engine.render();
    engine.setRenderCacheBudget(0);CHECK(engine.render().pixels()==raw.pixels());
    engine.setRawPreview(false);
    engine.switchMode(Mode::Portrait);
    CHECK(engine.render().pixels()==uncached.pixels());
    // Region renderer must equal the full material shader, including
    // canvas-space UVs and the protected alpha/ink pixels.
    VisualContext opts;opts.effects.strength=.5f;opts.effects.gloss=.5f;
    opts.finish.textureStyle=2;opts.finish.textureAmount=.9f;
    auto material=area(30,40,200,180,yellow);
    material.at(45,50)={255,0,0,200};
    auto region=material.alphaBounds();
    CHECK(region==Rect(30,40,200,180));
    auto full=recolor(material,Mode::WholeBody,Category::Outfit,1,p,&opts);
    auto crop=recolorRegion(material,region,Mode::WholeBody,Category::Outfit,1,p,&opts);
    sameCrop(full.image,crop,region);
    Piece piece(material,full.editableMask);
    auto& draw=piece.layer(Channel::Drawing);
    draw.paint({Brush{green,30,.4f,.8f,false,true},{{28,40,.4f},{65,70,1},{180,155,.6f}}});
    auto exact=applyTexture(full.image,draw.raster(),Blend::Normal,1,full.editableMask);
    CHECK(piece.renderOn(full.image).pixels()==exact.pixels());
    draw.setBlur(1);piece.setWeave({{25,40,60,255},5,.7f,.5f,Blend::Multiply});
    sameCrop(piece.renderOn(full.image),piece.renderRegion(crop,region.x0,region.y0),region);
    std::cout<<"Avatar region rendering and cache invalidation tests passed\n";
}
