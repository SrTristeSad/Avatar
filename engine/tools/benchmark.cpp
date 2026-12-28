#include "avatar/character.hpp"
#include "avatar/png.hpp"
#include <chrono>
#include <filesystem>
#include <iostream>
#include <stdexcept>
using namespace avatar;
namespace fs=std::filesystem;
namespace {
struct Temp{
    fs::path path;
    Temp(){path=fs::temp_directory_path()/("avatar-bench-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));fs::create_directory(path);}
    ~Temp(){std::error_code ec;fs::remove_all(path,ec);}
};
constexpr int side=2000;
void asset(const fs::path& root,Category c,int x0,int y0,int x1,int y1,Pixel color){
    auto d=root/"assets"/modeDirectory(Mode::Portrait)/categoryDirectory(c);
    fs::create_directories(d);
    Image im(side,side);
    for(int y=y0;y<y1;++y)for(int x=x0;x<x1;++x)im.at(x,y)=color;
    savePng(d/"001.png",im);
}
template<class F>void measure(const char* name,int repetitions,F fn){
    auto start=std::chrono::steady_clock::now();
    for(int i=0;i<repetitions;++i)fn(i);
    auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/repetitions;
    std::cout<<name<<": "<<ms<<" ms/frame\n";
}
}
int main(int argc,char** argv){
    const unsigned workers=argc>1?static_cast<unsigned>(std::stoul(argv[1])):0;
    Temp t;
    asset(t.path,Category::Body,450,150,1550,1850,{255,255,255,255});
    asset(t.path,Category::BackHair,300,100,1700,1150,{255,0,0,255});
    asset(t.path,Category::FrontHair,400,100,1550,700,{255,0,0,255});
    asset(t.path,Category::Outfit,450,1050,1550,1850,{255,255,0,255});
    asset(t.path,Category::Eyes,820,785,1260,920,{0,255,255,255});
    asset(t.path,Category::Brows,800,710,1260,770,{0,0,255,255});
    asset(t.path,Category::Mouth,920,1050,1100,1100,{128,128,128,255});
    CharacterEngine engine(t.path);
    engine.setRenderWorkers(workers);
    std::cout<<"render workers requested: "<<workers<<" (0 = auto)\n";
    engine.select(Category::BackHair,1);engine.select(Category::FrontHair,1);
    auto& layer=engine.edit(Category::Outfit).layer(Channel::Drawing);
    engine.effects().castStrength=.5f;
    engine.effects().strength=.4f;
    engine.finish(Category::Outfit).textureStyle=1;
    auto render=[&](){auto im=engine.render();if(im.width()!=side)throw std::runtime_error("invalid frame");};
    measure("cold",1,[&](int){render();});
    measure("unchanged",4,[&](int){render();});
    measure("single palette change",4,[&](int i){engine.palette().outfit.primary.r=static_cast<std::uint8_t>(100+i*20);render();});
    layer.beginStroke(Brush{{120,40,80,255},40,.3f,.8f,false,true},{700,1300,1});
    measure("live brush",4,[&](int i){layer.appendPoint({720.f+20*i,1300.f+20*i,1});render();});
    layer.endStroke();
    measure("500px preview palette change",4,[&](int i){
        engine.palette().outfit.primary.r=static_cast<std::uint8_t>(120+i*20);
        auto im=engine.renderPreview(500);if(im.width()!=500)throw std::runtime_error("invalid preview");
    });
    auto memory=engine.memoryStats();
    std::cout<<"estimated retained MiB: "<<memory.estimatedBytes()/1048576.0
             <<", original MiB: "<<memory.sourceBytes/1048576.0<<'\n';
    std::cout<<"paint tiles: "<<layer.allocatedTileCount()<<", raster KiB: "<<layer.allocatedRasterBytes()/1024.0<<'\n';
    // Isolate history operations from frame rendering, with the same input on both layers.
    Layer cached(side,side,Blend::Normal),replayed(side,side,Blend::Normal);
    replayed.setHistoryCacheBudget(0);
    Brush ink{{150,20,80,255},24,.2f,.9f,false,false};
    for(int i=0;i<100;++i){
        float x=600.f+(i%20)*12,y=1200.f+(i/20)*15;
        Stroke stroke{ink,{{x,y,1},{x+30,y+15,1}}};
        cached.paint(stroke);replayed.paint(stroke);
    }
    measure("cached undo only",10,[&](int){cached.undo();});
    measure("replayed undo only",10,[&](int){replayed.undo();});
    measure("cached redo only",10,[&](int){cached.redo();});
    measure("replayed redo only",10,[&](int){replayed.redo();});
    std::cout<<"undo cache charged KiB: "<<cached.historyCacheBytes()/1024.0<<'\n';
    auto stats=engine.renderStats();
    std::cout<<"cached piece MiB: "<<stats.cachedPieceBytes/1048576.0
             <<", final frame MiB: "<<stats.cachedFrameBytes/1048576.0
             <<", material hits: "<<stats.materialHits<<", misses: "<<stats.materialMisses<<'\n';
}
