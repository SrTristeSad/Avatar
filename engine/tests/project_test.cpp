#include "avatar/character.hpp"
#include "avatar/png.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <stdexcept>
using namespace avatar;
namespace fs=std::filesystem;
#define CHECK(x) do{if(!(x))throw std::runtime_error("check failed: " #x);}while(0)
namespace {
struct Temp {
    fs::path path;
    Temp(){path=fs::temp_directory_path()/("avatar-project-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));fs::create_directory(path);}
    ~Temp(){std::error_code e;fs::remove_all(path,e);}
};
constexpr int size=128;
constexpr Pixel white{255,255,255,255}, yellow{255,255,0,255}, red{255,0,0,255},green{0,255,0,255};
void asset(const fs::path& root,Mode m,Category c,const char* file,const Image& img){
    auto p=root/"assets"/modeDirectory(m)/categoryDirectory(c);
    fs::create_directories(p);savePng(p/file,img);
}
}
int main(){
    Temp temp;
    Image body(size,size,white),outfit(size,size);
    for(int y=32;y<96;++y)for(int x=32;x<96;++x)outfit.at(x,y)=yellow;
    outfit.at(50,50)=red;
    for(auto mode:{Mode::Portrait,Mode::WholeBody}){
        asset(temp.path,mode,Category::Body,"001.png",body);
        asset(temp.path,mode,Category::Outfit,"002.png",outfit);
        asset(temp.path,mode,Category::Outfit,"003.png",outfit);
        asset(temp.path,mode,Category::Upper,"001.png",outfit);
        asset(temp.path,mode,Category::Lower,"001.png",outfit);
        asset(temp.path,mode,Category::BackHair,"001.png",Image(size,size));
        asset(temp.path,mode,Category::FrontHair,"001.png",Image(size,size));
        asset(temp.path,mode,Category::CompleteHair,"001.png",Image(size,size));
    }
    CharacterEngine engine(temp.path,size);
    engine.seedRandom(42);
    int last=0;std::string lastTheme;
    for(int cycle=0;cycle<3;++cycle){
        std::set<int> groups;
        for(int j=0;j<6;++j){
            auto pick=engine.randomize();
            CHECK(pick.skinGroup!=last);last=pick.skinGroup;groups.insert(last);
            CHECK(pick.theme!=lastTheme);lastTheme=pick.theme;
            CHECK(!engine.selected(Category::CompleteHair)||(!engine.selected(Category::FrontHair)&&!engine.selected(Category::BackHair)));
            CHECK(!engine.selected(Category::Outfit)||(!engine.selected(Category::Upper)&&!engine.selected(Category::Lower)));
        }
        CHECK(groups.size()==6);
    }
    auto skin=engine.palette().skin;auto chosen=engine.state().selected;
    engine.randomColors();CHECK(engine.palette().skin==skin);CHECK(engine.state().selected==chosen);
    engine.select(Category::Outfit,1);
    engine.palette().outfit.primary={120,50,190,255};
    engine.effects().angle=44.5f;
    engine.eyes().rightStyle=15;
    engine.finish(Category::Outfit).textureStyle=2;
    auto& piece=engine.edit(Category::Outfit);
    auto& layer=piece.layer(Channel::Drawing);
    layer.setBlend(Blend::Overlay);layer.setOpacity(.91f);layer.setBlur(.9f);
    Brush brush{green,12,.3f,.8f,false,true};
    auto before=engine.render();
    layer.beginStroke(brush,{55,55,.4f});
    layer.appendPoint({75,75,1});
    CHECK(engine.render().pixels()!=before.pixels()); // live preview
    layer.cancelStroke();CHECK(engine.render().pixels()==before.pixels());
    layer.beginStroke(brush,{55,55,.4f});layer.appendPoint({75,75,1});layer.endStroke();
    for(int i=0;i<11;++i)layer.paint({Brush{{static_cast<std::uint8_t>(i*20),80,20,255},4,0,1,false,false},{{64,64,1}}});
    piece.setWeave({{40,40,40,255},4,.4f,.5f,Blend::Multiply});
    auto& shadow=piece.layer(Channel::Shadow);shadow.setVisible(false);shadow.paint({brush,{{64,64,1}}});
    auto portrait=engine.render();
    // Store an unselected painted piece and finish.
    engine.select(Category::Outfit,2);
    engine.finish(Category::Outfit).textureStyle=5;
    auto textured=makeBrushPreset("chalk",green);
    textured.tip=BrushTip::Square;textured.rotation=30;textured.aspect=.75f;
    textured.spacing=.23f;textured.sizePressure=.3f;textured.flowPressure=.7f;
    textured.pressureCurve=PressureCurve::Soft;textured.textureSeed=3456789;
    engine.edit(Category::Outfit).layer(Channel::Drawing).paint({textured,{{70,70,.7f}}});
    Image stamp(8,4,Pixel{240,20,10,255});
    stamp.at(0,0)={};
    auto pngPath=temp.path/"stamp.png";savePng(pngPath,stamp);
    auto imported=loadImageBrush(pngPath,ImageBrushMode::ColorStamp);
    imported.size=24;imported.rotation=25;
    auto& secondLayer=engine.edit(Category::Outfit).layer(Channel::Drawing);
    secondLayer.paint({imported,{{72,70,1}}});
    secondLayer.paint({imported,{{82,80,1}}});
    fs::remove(pngPath); // Project must not depend on PNG path.
    auto second=engine.render();
    engine.select(Category::Outfit,1);
    engine.switchMode(Mode::WholeBody);
    engine.palette().skin={80,60,50,255};
    engine.setBackground(true);
    engine.effects().gloss=.35f;
    auto whole=engine.render();
    auto project=temp.path/"saved.avatar";
    engine.saveProject(project);
    engine.saveProject(project); // replace previously saved project
    // Ordinal 1 is no longer the same file once the catalog changes.
    asset(temp.path,Mode::Portrait,Category::Outfit,"001.png",outfit);
    CharacterEngine restored(temp.path,size);
    restored.setRenderWorkers(1);
    restored.setMemoryTarget(12345678);
    auto report=restored.loadProject(project);
    CHECK(!report.legacy&&report.warnings.empty());
    CHECK(restored.renderWorkers()==1&&restored.memoryTarget()==12345678);
    CHECK(restored.mode()==Mode::WholeBody&&restored.render().pixels()==whole.pixels());
    restored.switchMode(Mode::Portrait);
    CHECK(restored.selected(Category::Outfit)==2);
    CHECK(restored.render().pixels()==portrait.pixels());
    CHECK(restored.finish(Category::Outfit).textureStyle==2);
    auto& restoredPiece=restored.edit(Category::Outfit);
    CHECK(restoredPiece.layer(Channel::Drawing).strokes().size()==12);
    CHECK(restoredPiece.layer(Channel::Drawing).blur()==.9f);
    CHECK(!restoredPiece.layer(Channel::Shadow).visible());
    CHECK(restoredPiece.weave().has_value());
    CHECK(restoredPiece.layer(Channel::Drawing).undo());
    CHECK(restoredPiece.layer(Channel::Drawing).redo());
    CHECK(restored.render().pixels()==portrait.pixels());
    restored.select(Category::Outfit,3);
    CHECK(restored.finish(Category::Outfit).textureStyle==5);
    CHECK(restored.render().pixels()==second.pixels());
    CHECK(restored.edit(Category::Outfit).layer(Channel::Drawing).strokes().front().brush==textured);
    const auto& strokes=restored.edit(Category::Outfit).layer(Channel::Drawing).strokes();
    CHECK(strokes.size()==3&&strokes[1].brush==imported&&strokes[2].brush==imported);
    CHECK(strokes[1].brush.image.get()==strokes[2].brush.image.get());
    // A missing image reference must fail without replacing current project.
    auto broken=temp.path/"missing-image.avatar";
    {
        std::ifstream input(project);std::ofstream output(broken);std::string line;
        int embedded=0;
        while(std::getline(input,line)){
            if(line.starts_with("brushImage.")){++embedded;continue;}
            output<<line<<'\n';
        }
        CHECK(embedded==1);
    }
    bool missing=false;try{restored.loadProject(broken);}catch(const std::runtime_error&){missing=true;}
    CHECK(missing&&restored.render().pixels()==second.pixels());
    // Reject excessive fields using the existing format limits and retain the open project.
    auto excessive=temp.path/"excessive-fields.avatar";
    {
        std::ifstream input(project);std::ofstream output(excessive);std::string line;bool replaced=false;
        while(std::getline(input,line)){
            if(!replaced&&line.starts_with("brushImage.")){
                line=line.substr(0,line.find('=')+1)+std::string(100,',');
                replaced=true;
            }
            output<<line<<'\n';
        }
        CHECK(replaced);
    }
    bool excessiveRejected=false;try{restored.loadProject(excessive);}catch(const std::runtime_error& e){excessiveRejected=std::string_view(e.what())=="too many project fields";}
    CHECK(excessiveRejected&&restored.render().pixels()==second.pixels());
    // A native save references originals that may have been damaged since
    // saving. Validate unpainted selected images before replacing the session.
    auto damaged=temp.path/"assets"/modeDirectory(Mode::WholeBody)/categoryDirectory(Category::Body)/"001.png";
    savePng(damaged,Image(4,4));
    auto previous=restored.state();auto previousFrame=restored.render();
    bool damagedRejected=false;try{restored.loadProject(project);}catch(const std::runtime_error&){damagedRejected=true;}
    CHECK(damagedRejected&&restored.state()==previous&&restored.render().pixels()==previousFrame.pixels());
    savePng(damaged,body);
    // Recreate v1 and v2 record layouts without the new image strokes.
    for(int version:{1,2}){
        auto old=temp.path/("saved-v"+std::to_string(version)+".avatar");
        {
            std::ifstream input(project);std::ofstream output(old);std::string line;
            while(std::getline(input,line)){
                if(line.starts_with("brushImage."))continue;
                if(line=="format=avatar-native-3")line="format=avatar-native-"+std::to_string(version);
                if(line.find(".stroke.")!=std::string::npos){
                    auto semicolon=line.find(';');
                    auto comma=line.rfind(',',semicolon);
                    if(line.substr(comma+1,semicolon-comma-1)!="0")continue;
                    if(version==1){
                        comma=line.find('=');for(int i=0;i<6;++i)comma=line.find(',',comma+1);
                    }
                    line.erase(comma,semicolon-comma);
                }
                output<<line<<'\n';
            }
        }
        report=restored.loadProject(old);
        CHECK(!report.legacy);restored.switchMode(Mode::Portrait);
        CHECK(restored.render().pixels()==portrait.pixels());
    }
    // Legacy manual strokes are keyed by ordinal and sorted numerically.
    auto legacy=temp.path/"legacy.txt";
    {
        std::ofstream f(legacy);
        f<<"mode=corpo_inteiro\nformat=15\npart1=1\npart9=1\nskin=E8BC99\nprimary=80A0C0\n"
         <<"eyeStyle=7\npower=0.3\ntex9p1Texture=3\npaint9p1c1=202030,2,0.72,0.15\n"
         <<"paint9p1c1s2=100,0.2,0.8,1;1000,1000\npaint9p1c1s1=300,0.5,1,0;900,900;1100,1100\n";
    }
    report=restored.loadProject(legacy);
    CHECK(report.legacy&&!report.warnings.empty());
    CHECK(restored.mode()==Mode::WholeBody&&restored.eyes().style==7&&restored.eyes().rightStyle==7);
    CHECK(restored.finish(Category::Outfit).textureStyle==3);
    auto& legacyLayer=restored.edit(Category::Outfit).layer(Channel::Shadow);
    CHECK(legacyLayer.strokes().size()==2&&legacyLayer.strokes()[1].brush.erase);
    CHECK(legacyLayer.opacity()==.72f&&legacyLayer.blur()==.15f);
    CHECK(legacyLayer.strokes()[0].brush.color==Pixel(32,32,48,255));
    const auto legacyImage=restored.render();
    CHECK(legacyImage.at(50,50)==red);
    auto invalid=temp.path/"invalid.avatar";
    std::ofstream(invalid)<<"format=avatar-native-1\ncanvas=128\n";
    bool failed=false;
    try{restored.loadProject(invalid);}catch(const std::runtime_error&){failed=true;}
    CHECK(failed&&restored.render().pixels()==legacyImage.pixels());
    std::cout<<"Avatar palette, live strokes, native persistence and legacy TXT tests passed\n";
}
