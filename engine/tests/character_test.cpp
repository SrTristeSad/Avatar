#include "avatar/character.hpp"
#include "avatar/png.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace avatar;
namespace fs=std::filesystem;
#define CHECK(x) do{if(!(x))throw std::runtime_error("check failed: " #x);}while(0)
namespace {
struct Temp {
    fs::path path;
    Temp(){
        auto t=std::chrono::steady_clock::now().time_since_epoch().count();
        path=fs::temp_directory_path()/("avatar-native-"+std::to_string(t));
        if(!fs::create_directory(path))throw std::runtime_error("cannot create temp directory");
    }
    ~Temp(){std::error_code ec;fs::remove_all(path,ec);}
};
constexpr Pixel yellow{255,255,0,255},magenta{255,0,255,255},white{255,255,255,255},
                red{255,0,0,255},black{0,0,0,255},green{0,255,0,255},blue{0,0,255,255};
void asset(const fs::path& root,Mode m,Category c,const char* file,const Image& image){
    auto dir=root/"assets"/modeDirectory(m)/categoryDirectory(c);
    fs::create_directories(dir);
    savePng(dir/file,image);
}
}
int main(){
    Temp temp;
    auto root=temp.path;
    constexpr int size=32;
    constexpr auto portrait=Mode::Portrait,full=Mode::WholeBody;
    Image base(size,size);
    base.at(2,2)=white;
    base.at(3,3)={255,255,255,95};
    asset(root,portrait,Category::Body,"001.png",base);
    asset(root,full,Category::Body,"001.png",base);
    Image outfit(size,size);
    outfit.at(2,2)=yellow;outfit.at(3,3)=magenta;outfit.at(4,4)=red;
    outfit.at(5,5)={149,149,149,255};outfit.at(6,6)=black;
    outfit.at(7,7)={255,255,0,128};
    asset(root,full,Category::Outfit,"020.PNG",outfit);
    asset(root,full,Category::Outfit,"002.png",outfit);
    asset(root,full,Category::Upper,"001.png",outfit);
    asset(root,full,Category::Lower,"001.png",outfit);
    // Fully opaque fixture pixels make the authored compositing order testable.
    Image back(size,size),front(size,size),complete(size,size),brow(size,size),accessory(size,size);
    back.at(2,2)=green;front.at(2,2)=blue;complete.at(2,2)=red;brow.at(2,2)=white;
    accessory.at(2,2)={30,40,50,255};
    asset(root,portrait,Category::BackHair,"001.png",back);
    asset(root,portrait,Category::FrontHair,"001.png",front);
    asset(root,portrait,Category::CompleteHair,"001.png",complete);
    asset(root,portrait,Category::Brows,"001.png",brow);
    asset(root,portrait,Category::Accessory,"001.png",accessory);
    auto dir=root/"assets"/"corpo_inteiro"/"roupas"/"completas";
    std::ofstream(dir/"ignored.txt")<<"not an image";
    CHECK(loadPng(dir/"002.png").pixels()==outfit.pixels());
    CharacterEngine engine(root,size);
    CHECK(engine.catalog().list(full,Category::Outfit).size()==2);
    CHECK(engine.catalog().at(full,Category::Outfit,1).filename=="002.png");
    CHECK(engine.selected(Category::Body)==1);
    CHECK(engine.selected(Category::CompleteHair)==1);
    engine.setRawPreview(true);
    CHECK(engine.render().at(2,2)==white);
    engine.setBrowsInFront(false);
    CHECK(engine.render().at(2,2)==red);
    engine.select(Category::BackHair,1);
    CHECK(engine.selected(Category::CompleteHair)==0);
    CHECK(engine.render().at(2,2)==white); // eyebrow overlays back hair
    engine.select(Category::FrontHair,1);
    CHECK(engine.selected(Category::BackHair)==1);
    CHECK(engine.render().at(2,2)==blue);
    engine.select(Category::Accessory,1);
    CHECK(engine.render().at(2,2)==accessory.at(2,2));
    engine.switchMode(full);
    CHECK(!engine.state().rawPreview);
    CHECK(engine.selected(Category::Outfit)==1);
    auto r=engine.render();
    CHECK(r.at(2,2)==engine.palette().outfit.primary);
    CHECK(r.at(4,4)==red); // original red print
    CHECK(r.at(5,5)==outfit.at(5,5)); // protected metal
    CHECK(r.at(6,6)==black);
    CHECK(r.at(7,7).a==128);
    CHECK(r.at(0,0).a==0);
    auto& design=engine.edit(Category::Outfit).layer(Channel::Drawing);
    design.paint({Brush{green,60,0,1,false,false},{{6.5f,6.5f,1}}});
    r=engine.render();
    CHECK(r.at(2,2)==green);
    CHECK(r.at(4,4)==red);
    CHECK(r.at(5,5)==outfit.at(5,5));
    CHECK(r.at(6,6)==black);
    CHECK(r.at(7,7).a==128);
    engine.palette().outfit.primary=blue;
    CHECK(engine.render().at(2,2)==green);
    engine.setEffectsEnabled(false);
    CHECK(engine.render().at(2,2)==blue);
    engine.setEffectsEnabled(true);
    engine.select(Category::Outfit,2);
    CHECK(engine.render().at(2,2)==blue);
    engine.finish(Category::Outfit).textureStyle=3;
    engine.finish(Category::Outfit).textureAmount=1;
    CHECK(engine.render().at(2,2)!=blue);
    engine.setEffectsEnabled(false);
    CHECK(engine.render().at(2,2)==blue);
    engine.setEffectsEnabled(true);
    engine.select(Category::Outfit,1);
    CHECK(engine.finish(Category::Outfit).textureStyle==0);
    CHECK(engine.render().at(2,2)==green);
    engine.select(Category::Upper,1);
    CHECK(engine.selected(Category::Outfit)==0);
    engine.select(Category::Lower,1);
    CHECK(engine.selected(Category::Upper)==1);
    engine.select(Category::Outfit,1);
    CHECK(engine.selected(Category::Upper)==0 && engine.selected(Category::Lower)==0);
    engine.switchMode(portrait);
    CHECK(engine.state().rawPreview);
    CHECK(engine.selected(Category::Accessory)==1);
    engine.switchMode(full);
    CHECK(engine.render().at(2,2)==green);
    engine.select(Category::Outfit,2);
    CHECK(engine.finish(Category::Outfit).textureStyle==3);
    engine.select(Category::Outfit,1);
    CHECK(design.undo());
    CHECK(engine.render().at(2,2)==blue);
    CHECK(design.redo());
    auto exportPath=root/fs::path(u8"avátares.png");
    engine.exportPng(exportPath);
    CHECK(loadPng(exportPath).pixels()==engine.render().pixels());
    engine.setBackground(true);
    CHECK(engine.render().at(0,0)==white);
    const auto folded=recolor(outfit,full,Category::Lower,1,engine.palette());
    CHECK(folded.editableMask[5*size+5]>0);
    CHECK(!(folded.image.at(5,5)==outfit.at(5,5)));
    const auto nonFolded=recolor(outfit,full,Category::Lower,3,engine.palette());
    CHECK(nonFolded.editableMask[5*size+5]==0);
    CHECK(nonFolded.image.at(5,5)==outfit.at(5,5));
    bool rejected=false;
    try{engine.select(Category::Body,0);}catch(const std::invalid_argument&){rejected=true;}
    CHECK(rejected);
    rejected=false;
    auto bad=root/"bad.png";std::ofstream(bad)<<"not PNG";
    try{(void)loadPng(bad);}catch(const std::runtime_error&){rejected=true;}
    CHECK(rejected);
    CharacterEngine empty(root/"missing",size);
    CHECK(empty.render().at(0,0).a==0);
    asset(root,full,Category::Shoes,"001.png",Image(4,4));
    CharacterEngine invalid(root,size);
    auto portraitBefore=invalid.render();auto before=invalid.state();
    rejected=false;
    try{invalid.switchMode(full);}catch(const std::runtime_error&){rejected=true;}
    CHECK(rejected&&invalid.mode()==portrait&&invalid.state()==before&&invalid.render().pixels()==portraitBefore.pixels());
    // A damaged selected PNG cannot replace a usable piece, even when the
    // category is mutually exclusive or randomization touches many pieces.
    auto portraitShoe=root/"assets"/modeDirectory(portrait)/categoryDirectory(Category::Shoes);
    fs::create_directories(portraitShoe);std::ofstream(portraitShoe/"001.png")<<"invalid image";
    CharacterEngine broken(root,size);
    broken.select(Category::Shoes,0);auto clean=broken.render();before=broken.state();
    rejected=false;
    try{broken.select(Category::Shoes,1);}catch(const std::runtime_error&){rejected=true;}
    CHECK(rejected&&broken.state()==before&&broken.render().pixels()==clean.pixels());
    rejected=false;try{broken.randomize();}catch(const std::runtime_error&){rejected=true;}
    CHECK(rejected&&broken.state()==before&&broken.render().pixels()==clean.pixels());
    rejected=false;try{broken.resetCurrentMode();}catch(const std::runtime_error&){rejected=true;}
    CHECK(rejected&&broken.state()==before&&broken.render().pixels()==clean.pixels());
    std::cout<<"Avatar catalog, PNG, composition and painting tests passed\n";
}
