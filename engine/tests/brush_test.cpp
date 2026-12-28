#include "avatar/paint.hpp"
#include <algorithm>
#include <iostream>
#include <limits>
#include <set>
#include <stdexcept>
using namespace avatar;
#define CHECK(x) do{if(!(x))throw std::runtime_error("check failed: " #x);}while(0)
namespace {
Image dab(Brush b,float p=1){
    Layer layer(96,96,Blend::Normal);layer.paint({b,{{48,48,p}}});
    auto a=layer.affectedBounds(),r=layer.raster().alphaBounds();
    CHECK(a.x0<=r.x0&&a.y0<=r.y0&&a.x1>=r.x1&&a.y1>=r.y1);
    return layer.raster();
}
int alphaSum(const Image& image){
    int sum=0;for(auto p:image.pixels())sum+=p.a;return sum;
}
}
int main(){
    std::set<std::string_view> ids;
    for(auto p:brushPresets()){
        CHECK(ids.insert(p.id).second);
        CHECK(makeBrushPreset(p.id,p.brush.color)==p.brush);
        if(!p.brush.erase)CHECK(alphaSum(dab(p.brush))>0);
    }
    CHECK(ids.size()==9);
    Brush b{{60,50,200,255},24,.1f,1,false,true};
    auto round=dab(b);
    b.tip=BrushTip::Square;auto square=dab(b);
    CHECK(alphaSum(square)>alphaSum(round));
    b.rotation=45;CHECK(dab(b).pixels()!=square.pixels());
    b.tip=BrushTip::Diamond;b.rotation=0;CHECK(alphaSum(dab(b))<alphaSum(round));
    b.tip=BrushTip::Round;b.aspect=.25f;
    auto h=dab(b).alphaBounds();CHECK(h.width()>h.height());
    b.rotation=90;auto v=dab(b).alphaBounds();CHECK(v.height()>v.width());
    b.aspect=1;b.rotation=0;
    auto linear=dab(b,.5f);
    b.pressureCurve=PressureCurve::Soft;CHECK(alphaSum(dab(b,.5f))>alphaSum(linear));
    b.pressureCurve=PressureCurve::Firm;CHECK(alphaSum(dab(b,.5f))<alphaSum(linear));
    b.sizePressure=0;b.flowPressure=0;CHECK(dab(b,0).pixels()==round.pixels());
    b.usePressure=false;b.sizePressure=1;b.flowPressure=1;CHECK(dab(b,0).pixels()==round.pixels());
    b.textureAmount=1;b.texture=BrushTexture::Grain;
    auto grain=dab(b);CHECK(alphaSum(grain)<alphaSum(round));CHECK(grain.pixels()==dab(b).pixels());
    b.textureSeed=123;CHECK(dab(b).pixels()!=grain.pixels());
    b.texture=BrushTexture::Chalk;CHECK(dab(b).pixels()!=grain.pixels());
    b.texture=BrushTexture::Fabric;CHECK(dab(b).pixels()!=grain.pixels());
    b.textureAmount=0;CHECK(dab(b).pixels()==round.pixels());
    auto brush=makeBrushPreset("chalk",{90,80,200,255});
    brush.spacing=.4f;brush.textureSeed=77;brush.tip=BrushTip::Square;brush.rotation=45;
    Stroke stroke{brush,{{20,20,.3f},{40,53,.7f},{76,70,1}}};
    Layer batch(96,96,Blend::Normal),live(96,96,Blend::Normal);
    batch.paint(stroke);live.beginStroke(brush,stroke.points.front());
    for(std::size_t i=1;i<stroke.points.size();++i)live.appendPoint(stroke.points[i]);
    live.endStroke();CHECK(batch.raster().pixels()==live.raster().pixels());
    CHECK(live.undo());CHECK(live.raster().alphaBounds().empty());
    CHECK(live.redo());CHECK(batch.raster().pixels()==live.raster().pixels());
    CHECK(live.affectedBounds()==batch.affectedBounds());
    auto spaced=stroke;spaced.brush.spacing=1;Layer other(96,96,Blend::Normal);other.paint(spaced);
    CHECK(other.raster().pixels()!=batch.raster().pixels());
    auto erase=makeBrushPreset("eraser",{0,0,0,255});
    live.paint({erase,{{76,70,1}}});CHECK(alphaSum(live.raster())<alphaSum(batch.raster()));
    bool rejected=false;
    try{brush.rotation=std::numeric_limits<float>::infinity();live.beginStroke(brush,{2,2,1});}
    catch(const std::invalid_argument&){rejected=true;}
    CHECK(rejected&&!live.strokeActive());
    std::cout<<"Avatar brush presets, tips, pressure, grain and history tests passed\n";
}
