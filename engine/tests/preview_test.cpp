#include "avatar/character.hpp"
#include "avatar/png.hpp"
#include <chrono>
#include <filesystem>
#include <iostream>
#include <stdexcept>
using namespace avatar;
namespace fs=std::filesystem;
#define CHECK(x) do{if(!(x))throw std::runtime_error("check failed: " #x);}while(0)
namespace {
constexpr int side=257;
struct Temp{
    fs::path path=fs::temp_directory_path()/("avatar-preview-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Temp(){fs::create_directory(path);}
    ~Temp(){std::error_code ec;fs::remove_all(path,ec);}
};
void asset(const fs::path& root,Mode mode,Category cat,Rect bounds,Pixel pixel){
    auto folder=root/"assets"/modeDirectory(mode)/categoryDirectory(cat);
    fs::create_directories(folder);
    Image im(side,side);
    for(int y=bounds.y0;y<bounds.y1;++y)for(int x=bounds.x0;x<bounds.x1;++x){
        im.at(x,y)=pixel;
        if((x+y)%13==0)im.at(x,y).a=160;
    }
    savePng(folder/"001.png",im);
}
void sampled(const Image& full,const Image& preview){
    for(int y=0;y<preview.height();++y)for(int x=0;x<preview.width();++x){
        int nx=(2*x+1)*full.width()/(2*preview.width());
        int ny=(2*y+1)*full.height()/(2*preview.height());
        CHECK(preview.at(x,y)==full.at(nx,ny));
    }
}
}
int main(){
    Temp temp;
    for(auto mode:{Mode::Portrait,Mode::WholeBody}){
        asset(temp.path,mode,Category::Body,{17,9,240,252},{255,255,255,255});
        asset(temp.path,mode,Category::Outfit,{26,119,231,252},{255,255,0,255});
        asset(temp.path,mode,Category::FrontHair,{35,6,220,121},{255,0,0,255});
        asset(temp.path,mode,Category::Eyes,{80,100,174,123},{0,255,255,255});
    }
    CharacterEngine e(temp.path,side);
    e.select(Category::FrontHair,1);
    e.effects().strength=.6f;e.effects().cel=.35f;e.effects().castStrength=.77f;
    e.effects().gloss=.3f;e.effects().freckles=100;e.effects().freckleSize=4;
    e.effects().blush=.7f;e.effects().lineMode=2;e.eyes().style=23;
    e.finish(Category::Outfit).textureStyle=3;
    auto& piece=e.edit(Category::Outfit);
    piece.setWeave({{60,30,80,255},4,.7f,.5f,Blend::Multiply});
    auto& layer=piece.layer(Channel::Drawing);
    layer.paint({Brush{{40,80,200,255},35,.35f,.9f,false,false},{{52,155,1},{190,216,1}}});
    layer.setBlur(.7f);
    auto& light=piece.layer(Channel::Light);
    light.paint({Brush{{255,255,255,255},9,.15f,.7f,false,false},{{85,189,1},{196,149,1}}});
    auto full=e.render();
    for(int res:{97,33,1,side}){
        auto preview=e.renderPreview(res);CHECK(preview.width()==res&&preview.height()==res);
        sampled(full,preview);
    }
    for(bool raw:{true,false}){
        e.setRawPreview(raw);e.setBackground(true);sampled(e.render(),e.renderPreview(81));
    }
    e.setRawPreview(false);
    auto preview=e.renderPreview(97);auto count=e.renderStats().frameHits;
    CHECK(e.renderPreview(97).pixels()==preview.pixels()&&e.renderStats().frameHits==count+1);
    auto& brush=piece.layer(Channel::Texture);
    brush.beginStroke(Brush{{66,90,10,255},40,.25f,1,false,false},{110,160,1});
    CHECK(e.renderPreview(97).pixels()!=preview.pixels());
    brush.cancelStroke();CHECK(e.renderPreview(97).pixels()==preview.pixels());
    auto exportFile=temp.path/"export.png";e.exportPng(exportFile);
    auto exported=loadPng(exportFile);CHECK(exported.width()==side);
    CHECK(exported.pixels()==e.render().pixels());
    auto memory=e.memoryStats();
    CHECK(memory.sourceBytes==4u*side*side*sizeof(Pixel)&&memory.maskBytes==side*side);
    CHECK(memory.paintBytes>0&&memory.historyCacheBytes>0&&memory.frameCacheBytes==side*side*sizeof(Pixel));
    auto baseline=e.render();
    e.setMemoryTarget(1);
    auto trimmed=e.memoryStats();
    CHECK(trimmed.overTarget()&&trimmed.pieceCacheBytes==0&&trimmed.frameCacheBytes==0&&trimmed.historyCacheBytes==0);
    CHECK(trimmed.sourceBytes==memory.sourceBytes&&trimmed.paintBytes==memory.paintBytes);
    CHECK(e.render().pixels()==baseline.pixels());
    CHECK(e.memoryStats().pieceCacheBytes==0);
    CHECK(layer.undo()&&e.render().pixels()!=baseline.pixels());
    CHECK(layer.redo()&&e.render().pixels()==baseline.pixels());
    e.setMemoryTarget(0);CHECK(!e.memoryStats().overTarget());
    e.renderPreview(50);CHECK(e.memoryStats().frameCacheBytes==50u*50u*sizeof(Pixel));
    e.switchMode(Mode::WholeBody);e.select(Category::FrontHair,1);
    sampled(e.render(),e.renderPreview(111));
    bool rejected=false;try{e.renderPreview(side+1);}catch(const std::invalid_argument&){rejected=true;}
    CHECK(rejected);
    std::cout<<"Native-sampled preview, export resolution, cache separation and soft memory target tests passed\n";
}
