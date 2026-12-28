#include "avatar/editor.hpp"
#include "avatar/png.hpp"
#include <chrono>
#include <filesystem>
#include <iostream>
#include <stdexcept>
using namespace avatar;
namespace fs=std::filesystem;
#define CHECK(x) do{if(!(x))throw std::runtime_error("check failed: " #x);}while(0)
struct Temp{
    fs::path path=fs::temp_directory_path()/("avatar-editor-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Temp(){fs::create_directory(path);}
    ~Temp(){std::error_code ec;fs::remove_all(path,ec);}
};
int main(){
    Temp t;constexpr int size=128;
    for(auto m:{Mode::Portrait,Mode::WholeBody})for(auto c:{Category::Body,Category::Outfit,Category::Eyes}){
        auto dir=t.path/"assets"/modeDirectory(m)/categoryDirectory(c);fs::create_directories(dir);
        savePng(dir/"01.png",Image(size,size,c==Category::Outfit?Pixel{255,255,0,255}:c==Category::Eyes?Pixel{0,255,255,255}:Pixel{255,255,255,255}));
    }
    EditorSession e(t.path,size);CHECK(!e.dirty()&&e.canPaint()&&e.colorCount()==3);
    e.setColor(0,{21,80,160,255});CHECK(e.engine().state().palette.outfit.primary==e.color(0)&&e.dirty());
    e.setCategory(Category::Eyes);CHECK(!e.canPaint()&&e.colorCount()==2);
    e.setColor(1,{90,70,230,255});CHECK(e.engine().state().eyes.heterochromia);
    CHECK(!e.beginStroke({0,0,100,100},50,50));
    e.setCategory(Category::Outfit);e.usePreset("ink");e.brush().size=8;
    Rect view{20,30,276,286};CHECK(!e.beginStroke(view,19,50));
    CHECK(e.beginStroke(view,148,158,.7f));e.appendStroke(view,999,-10,1);e.endStroke();
    auto* piece=e.engine().editedPiece(Category::Outfit);CHECK(piece!=nullptr);
    const auto& stroke=piece->layer(Channel::Drawing).strokes().front();
    CHECK(stroke.points[0].x==64&&stroke.points[0].y==64&&stroke.points[0].pressure==.7f);
    CHECK(stroke.points[1].x==128&&stroke.points[1].y==0);
    auto frame=e.engine().render();CHECK(e.undo()&&e.redo());CHECK(e.engine().render().pixels()==frame.pixels());
    e.beginStroke(view,100,100);e.setChannel(Channel::Light);CHECK(!e.strokeActive());
    CHECK(e.layerOpacity()==1);e.setLayerOpacity(.3f);CHECK(e.layerOpacity()==.3f);
    auto png=t.path/"stamp.png";savePng(png,Image(8,8,{210,10,70,255}));e.stampImage(png);
    CHECK(e.brush().tip==BrushTip::ImageColor);CHECK(e.beginStroke(view,120,120));e.endStroke();
    auto path=t.path/"project.avatar";e.save(path);CHECK(!e.dirty());
    auto saved=e.engine().render();e.setMode(Mode::WholeBody);CHECK(e.dirty());
    e.open(path);CHECK(!e.dirty()&&e.engine().mode()==Mode::Portrait&&e.engine().render().pixels()==saved.pixels());
    CHECK(e.layerOpacity()==.3f);e.select(0);CHECK(!e.canPaint());
    EditorSession empty(t.path/"empty",size);CHECK(!empty.canPaint());
    std::cout<<"Native editor controller: palette, viewport mapping, strokes, files and modes passed\n";
}
