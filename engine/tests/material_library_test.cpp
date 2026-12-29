#include "avatar/editor.hpp"
#include "avatar/png.hpp"
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
using namespace avatar;
namespace fs=std::filesystem;
#define CHECK(x) do{if(!(x))throw std::runtime_error("check failed: " #x);}while(0)
struct Temp{
    fs::path path=fs::temp_directory_path()/("avatar-material-library-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Temp(){fs::create_directory(path);}
    ~Temp(){std::error_code ec;fs::remove_all(path,ec);}
};
int main(){
    Temp t;constexpr int n=128;
    auto root=t.path/"assets"/modeDirectory(Mode::Portrait)/categoryDirectory(Category::Outfit);
    fs::create_directories(root);savePng(root/"01.png",Image(n,n,{255,255,0,255}));
    EditorSession editor(t.path,n);editor.select(1);editor.setPaintTool(PaintTool::Surface);editor.save(t.path/"clean.avatar");
    auto presets=builtInSurfacePresets();CHECK(presets.size()==8);
    for(auto& p:presets){
        auto image=surfacePreview(p.style,64,64);CHECK(!image.alphaBounds().empty());
    }
    editor.useMaterialPreset(5);CHECK(editor.surfaceStyle().mode==SurfaceMode::Woven);
    CHECK(editor.surfaceGeometry().precise&&!editor.dirty());
    editor.setSurfaceGeometry({31.25f,-90,true});
    CHECK(editor.surfaceGeometry().angle==270);
    CHECK(editor.saveCustomMaterial("Algod\xC3\xA3o \xC3\xA7")==0);
    CHECK(editor.customMaterials().front().geometry.length==31.25f);
    // PNG image data is shared in the library and survives deletion of the imported source.
    auto png=t.path/"tile.png";Image tile(3,2,{20,80,110,230});tile.at(1,1)={200,100,40,0};savePng(png,tile);
    editor.importSurfaceImage(png);editor.setSurfaceGeometry({17,33,true});
    CHECK(editor.saveCustomMaterial("Meu PNG")==1);CHECK(editor.saveCustomMaterial("Outro PNG")==2);
    CHECK(editor.customMaterials()[1].style.image.get()==editor.customMaterials()[2].style.image.get());
    auto library=t.path/"test.avmaterial";editor.saveMaterialLibrary(library);editor.saveMaterialLibrary(library);fs::remove(png);
    {std::ifstream in(library);std::string line;int images=0;while(std::getline(in,line))if(line.starts_with("image."))++images;CHECK(images==1);}
    EditorSession restored(t.path,n);restored.select(1);restored.save(t.path/"restored-clean.avatar");restored.loadMaterialLibrary(library);
    CHECK(!restored.dirty()&&restored.customMaterials().size()==3&&restored.customMaterials()[0].name=="Algod\xC3\xA3o \xC3\xA7");
    CHECK(restored.customMaterials()[1].style.image.get()==restored.customMaterials()[2].style.image.get());
    restored.useMaterialPreset(presets.size()+1);
    CHECK(restored.surfaceStyle().image.get()->pixels()==tile.pixels()&&restored.surfaceGeometry().angle==33);
    restored.setSurfaceGeometry({25,180,true});CHECK(restored.saveCustomMaterial("Meu PNG")==1&&restored.customMaterials().size()==3);
    CHECK(restored.customMaterials()[1].geometry.length==25);
    CHECK(restored.removeCustomMaterial(2)&&!restored.removeCustomMaterial(9));
    auto broken=t.path/"bad.avmaterial";{std::ofstream out(broken);out<<"format=avatar-materials-1\ncount=1\nimages=0\nmaterial.1=FF,0,000000FF,00000000,1,15,0,1,0\n";}
    bool rejected=false;try{restored.loadMaterialLibrary(broken);}catch(const std::exception&){rejected=true;}
    CHECK(rejected&&restored.customMaterials().size()==2&&restored.customMaterials()[1].geometry.length==25);
    rejected=false;try{restored.saveCustomMaterial(" ");}catch(const std::invalid_argument&){rejected=true;}
    CHECK(rejected&&restored.customMaterials().size()==2);
    // Fixed precision keeps a real native-pixel vector, even if it crosses the canvas border.
    restored.useMaterialPreset(6);restored.setSurfaceGeometry({50,90,true});
    Rect view{0,0,n,n};CHECK(restored.beginStroke(view,120,120));
    auto axis=restored.shapePreview();CHECK(axis.size()==2&&axis[1].x==120&&axis[1].y==170);
    restored.appendStroke(view,110,115);axis=restored.shapePreview();
    CHECK(axis[0].x==110&&axis[0].y==115&&axis[1].x==110&&axis[1].y==165);
    CHECK(restored.pendingSurface());auto preview=restored.renderSurfacePreview(64);
    restored.endStroke();CHECK(restored.engine().renderPreview(64).pixels()==preview.pixels());
    CHECK(restored.beginSurfaceEdit());restored.setSurfaceGeometry({32,180,true});
    auto draft=restored.pendingSurface();CHECK(draft&&draft->paint.end.x==78&&draft->paint.end.y==115);
    auto edited=restored.renderSurfacePreview(64);CHECK(restored.applySurfaceEdit());
    CHECK(restored.engine().renderPreview(64).pixels()==edited.pixels()&&restored.surfaceGeometry().length==32);
    auto project=t.path/"cloth.avatar";restored.save(project);
    {std::ifstream in(project);std::string line;bool v12=false;while(std::getline(in,line))if(line=="format=avatar-native-12")v12=true;CHECK(v12);}
    EditorSession reloaded(t.path,n);reloaded.open(project);
    CHECK(reloaded.engine().renderPreview(64).pixels()==edited.pixels()&&reloaded.customMaterials().empty());
    CHECK(reloaded.beginSurfaceEdit()&&std::abs(reloaded.surfaceGeometry().angle-180)<.001f);
    reloaded.cancelSurfaceEdit();CHECK(!reloaded.dirty());
    // Older material modes can also use an off-canvas precise axis; this alone requires v12.
    EditorSession extended(t.path,n);extended.select(1);extended.setPaintTool(PaintTool::Surface);
    extended.setSurfaceGeometry({75,0,true});
    CHECK(extended.beginStroke(view,110,64));extended.endStroke();
    auto extPath=t.path/"extended.avatar";extended.save(extPath);
    std::string contents;{std::ifstream in(extPath,std::ios::binary);contents.assign(std::istreambuf_iterator<char>(in),{});}
    auto version=contents.find("format=avatar-native-12");CHECK(version!=std::string::npos);
    CHECK(extended.engine().editedPiece(Category::Outfit)->layer(Channel::Drawing).strokes().back().surface->end.x==185);
    EditorSession extReload(t.path,n);extReload.open(extPath);
    CHECK(extReload.engine().render().pixels()==extended.engine().render().pixels());
    contents.replace(version,std::string("format=avatar-native-12").size(),"format=avatar-native-11");auto legacyBad=t.path/"legacy-bad.avatar";
    {std::ofstream out(legacyBad,std::ios::binary);out<<contents;}
    auto prior=extReload.engine().render();rejected=false;try{extReload.open(legacyBad);}catch(const std::exception&){rejected=true;}
    CHECK(rejected&&extReload.engine().render().pixels()==prior.pixels());
    // Bound the number of custom entries and reject excess without mutating the list.
    for(std::size_t i=0;i<maxCustomMaterials;++i)extended.saveCustomMaterial("Item "+std::to_string(i));
    rejected=false;try{extended.saveCustomMaterial("Extra");}catch(const std::length_error&){rejected=true;}
    CHECK(rejected&&extended.customMaterials().size()==maxCustomMaterials);
    // Textile generation must be repeatable and visually distinct.
    SurfaceStyle style{SurfaceMode::Woven,{20,30,50,255},{220,200,170,255},1};
    auto pattern=[&](SurfaceMode mode){
        Layer layer(64,64,Blend::Normal);style.mode=mode;Stroke s;
        s.surface=SurfacePaint{style,{0,0,1},{8,0,1},{0,0,64,64}};layer.paint(s);return layer.raster();
    };
    auto woven=pattern(SurfaceMode::Woven),twill=pattern(SurfaceMode::Twill),knit=pattern(SurfaceMode::Knit);
    CHECK(woven.pixels()!=twill.pixels()&&woven.pixels()!=knit.pixels()&&twill.pixels()!=knit.pixels());
    for(auto* image:{&woven,&twill,&knit})for(int y=0;y<16;++y)for(int x=0;x<16;++x)
        CHECK(image->at(x,y)==image->at(x+16,y+16));
    bool invalid=false;try{(void)normalizeSurfaceGeometry({maxSurfaceLength+1,0,true});}catch(const std::invalid_argument&){invalid=true;}CHECK(invalid);
    std::cout<<"Material library, portable PNG, precise axes and textile modes passed\n";
}
