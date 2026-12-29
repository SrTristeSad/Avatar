#include "avatar/editor.hpp"
#include "avatar/png.hpp"
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace avatar;
#define CHECK(x) do{if(!(x))throw std::runtime_error("migration check: " #x);}while(false)
struct Temp{
    std::filesystem::path path=std::filesystem::temp_directory_path()/("avatar-migration-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    ~Temp(){std::error_code ec;std::filesystem::remove_all(path,ec);}
};
int main(){
    Temp temp;constexpr int n=128;
    for(auto mode:{Mode::Portrait,Mode::WholeBody})for(auto cat:{Category::Body,Category::Outfit}){
        auto dir=temp.path/"assets"/modeDirectory(mode)/categoryDirectory(cat);
        std::filesystem::create_directories(dir);
        Image image(n,n);for(int y=8;y<120;++y)for(int x=8;x<120;++x)image.at(x,y)={255,0,255,255};
        savePng(dir/"001.png",image);
    }
    EditorSession s(temp.path,n);auto& e=s.engine();s.setCategory(Category::Outfit);
    CHECK(skinTones().size()==18&&skinTones().front()==Pixel(251,229,213,255));
    for(int i=0;i<paletteFieldCount;++i){auto f=static_cast<PaletteField>(i);Pixel expected{static_cast<std::uint8_t>(i),42,90,255};s.setPaletteColor(f,expected);CHECK(paletteColor(e.state().palette,f)==expected);}
    CHECK(!e.state().palette.linkBrows&&e.state().eyes.heterochromia&&e.state().backgroundOn);
    CHECK(parseHexColor("#aBc123")==Pixel(171,193,35,255));
    bool invalid=false;try{(void)parseHexColor("#12345G");}catch(const std::invalid_argument&){invalid=true;}CHECK(invalid);
    e.applyLightPreset(LightPreset::Dramatic);CHECK(e.state().effects.strength==1&&e.state().effects.angle==220);
    e.applyLightPreset(LightPreset::Flat);CHECK(e.state().effects.strength==0&&e.state().effects.castStrength==0);
    e.finish(Category::Outfit).textureStyle=3;e.removeTextures();CHECK(e.finish(Category::Outfit).textureStyle==0);
    s.setChannel(Channel::Shadow);auto& layer=e.edit(Category::Outfit).layer(Channel::Shadow);
    Brush b;b.color={20,35,50,255};b.size=18;b.flow=1;b.usePressure=false;
    layer.paint({b,{{64,64,1}}});layer.setBlend(Blend::Normal);
    auto original=layer.pixelAt(64,64);auto before=e.render();
    s.setLayerTint(Pixel{200,20,40,255});
    CHECK(layer.pixelAt(64,64)==original);
    auto after=e.render();CHECK(after.pixels()!=before.pixels());
    CHECK(e.renderPreview(64).at(32,32)==after.at(65,65)||e.renderPreview(64).at(32,32)==after.at(64,64));
    auto first=s.exportPair(temp.path,"avatar");auto second=s.exportPair(temp.path,"avatar");
    CHECK(first.png!=second.png&&first.project!=second.project);
    CHECK(loadPng(first.png).pixels()==after.pixels());
    EditorSession restored(temp.path,n);restored.setCategory(Category::Outfit);restored.setChannel(Channel::Shadow);restored.open(first.project);
    CHECK(restored.layerTint()==Pixel(200,20,40,255)&&restored.engine().render().pixels()==after.pixels());
    restored.setLayerTint(std::nullopt);CHECK(restored.engine().render().pixels()==before.pixels());
    CHECK(restored.clearLayerPainting()&&!restored.canUndo()&&!restored.canRedo());
    s.setMode(Mode::WholeBody);s.setPaletteColor(PaletteField::Skin,{1,2,3,255});e.finish(Category::Outfit).textureStyle=4;
    s.setMode(Mode::Portrait);auto selected=e.state().selected;auto palette=e.state().palette;s.resetEffects();
    CHECK(e.state().selected==selected&&e.state().palette.skin==palette.skin&&e.state().effects==Effects{});
    CHECK(!e.editedPiece(Category::Outfit));
    s.setMode(Mode::WholeBody);CHECK(e.state().palette.skin==Pixel(1,2,3,255)&&e.finish(Category::Outfit).textureStyle==4);
    s.setMode(Mode::Portrait);s.resetAvatar();CHECK(e.state().palette==Palette{}&&e.selected(Category::Body)==1);
    // Import must not silently erase ordinal selections when the user
    // forgot to install the original Lua artwork.
    auto legacy=temp.path/"legacy-empty.txt";
    {std::ofstream f(legacy);f<<"mode=Retrato\npart1=1\npart9=1\n";}
    EditorSession empty(temp.path/"empty",n);bool needsArt=false;
    try{empty.open(legacy);}catch(const std::runtime_error&){needsArt=true;}
    CHECK(needsArt&&!empty.dirty()&&!empty.engine().selected(Category::Body));
    // A legitimate project created with only one catalogue remains readable
    // if the user installs the second catalogue later.
    auto single=temp.path/"single";
    auto bodyDir=single/"assets"/modeDirectory(Mode::Portrait)/categoryDirectory(Category::Body);
    std::filesystem::create_directories(bodyDir);savePng(bodyDir/"001.png",Image(n,n,Pixel{255,255,255,255}));
    CharacterEngine one(single,n);auto onePath=temp.path/"single.avatar";one.saveProject(onePath);
    auto otherDir=single/"assets"/modeDirectory(Mode::WholeBody)/categoryDirectory(Category::Body);
    std::filesystem::create_directories(otherDir);savePng(otherDir/"001.png",Image(n,n,Pixel{255,255,255,255}));
    CharacterEngine both(single,n);auto report=both.loadProject(onePath);
    CHECK(!report.legacy&&!report.warnings.empty());both.switchMode(Mode::WholeBody);CHECK(both.selected(Category::Body)==1);
    std::cout<<"Legacy parity: palette, presets, tint, clearing, independent resets, PNG/project export passed\n";
}
