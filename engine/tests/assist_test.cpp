#include "avatar/paint.hpp"
#include <array>
#include <iostream>
#include <stdexcept>
using namespace avatar;
#define CHECK(x) do{if(!(x))throw std::runtime_error("check failed: " #x);}while(0)
int main(){
    constexpr int n=64;
    Image tip(4,3);
    tip.at(0,0)={255,0,0,255};tip.at(1,2)={0,200,0,255};tip.at(3,1)={0,0,255,255};
    auto brush=makeImageBrush(tip,ImageBrushMode::ColorStamp);brush.size=12;
    brush.rotation=31;brush.flow=.8f;
    Stroke s{brush,{{10,9,.5f},{19,16,1}}};
    s.symmetry=StrokeSymmetry{true,true,32,32};
    Layer committed(n,n,Blend::Normal),live(n,n,Blend::Normal);
    committed.paint(s);live.beginStroke(brush,s.points.front(),{},s.symmetry);live.appendPoint(s.points.back());
    auto pixels=committed.raster().pixels();CHECK(live.raster().pixels()==pixels);
    CHECK(committed.pixelAt(10,9).a||committed.pixelAt(19,16).a);
    for(int y=0;y<n;++y)for(int x=0;x<n;++x){
        CHECK(committed.pixelAt(x,y)==committed.pixelAt(n-1-x,y));
        CHECK(committed.pixelAt(x,y)==committed.pixelAt(x,n-1-y));
    }
    CHECK(committed.affectedBounds().x1>50&&committed.affectedBounds().y1>50);
    live.endStroke();CHECK(live.strokes().size()==1);
    CHECK(live.undo()&&live.raster().alphaBounds().empty());
    CHECK(live.redo()&&live.raster().pixels()==pixels);
    committed.setHistoryCacheBudget(0);
    CHECK(committed.undo()&&committed.redo()&&committed.raster().pixels()==pixels);
    live.beginStroke(brush,{3,3,1},{},s.symmetry);live.cancelStroke();CHECK(live.raster().pixels()==pixels);
    // Selection clips the copies independently, not just the original.
    Layer selected(n,n,Blend::Normal);
    s.selection=rectangleSelection(n,n,{32,0,64,32});selected.paint(s);
    CHECK(!selected.raster().alphaBounds().empty()&&selected.raster().alphaBounds().x0>=32&&selected.raster().alphaBounds().y1<=32);
    // An axis-aligned dab does not compound its own opacity.
    Brush round=makeBrushPreset("ink",{20,50,100,128});round.size=6;
    Layer ordinary(n,n,Blend::Normal),axis(n,n,Blend::Normal);
    Stroke centered{round,{{32,32,1}}};ordinary.paint(centered);
    centered.symmetry=StrokeSymmetry{true,true,32,32};axis.paint(centered);
    CHECK(axis.raster().pixels()==ordinary.raster().pixels());
    centered.symmetry=StrokeSymmetry{true,false,-1,32};
    bool rejected=false;try{axis.paint(centered);}catch(const std::invalid_argument&){rejected=true;}
    CHECK(rejected&&axis.strokes().size()==1);
    std::cout<<"Symmetry: mirrored asymmetric brush, selection, history, bounds and validation passed\n";
}
