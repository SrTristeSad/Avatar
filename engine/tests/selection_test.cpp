#include "avatar/paint.hpp"
#include <iostream>
#include <random>
#include <stdexcept>
using namespace avatar;
#define CHECK(x) do{if(!(x))throw std::runtime_error("check failed: " #x);}while(0)
int main(){
    constexpr int w=32,h=24;
    auto a=rectangleSelection(w,h,{3,3,20,16}),b=rectangleSelection(w,h,{10,8,27,21});
    CHECK(a->pixelCount()==17*13&&a->contains(3,3)&&!a->contains(20,3));
    for(auto mode:{SelectionMode::Replace,SelectionMode::Add,SelectionMode::Subtract,SelectionMode::Intersect}){
        auto combined=combineSelection(a,b,mode);
        for(int y=0;y<h;++y)for(int x=0;x<w;++x){
            bool u=a->contains(x,y),v=b->contains(x,y);
            bool expected=mode==SelectionMode::Replace?v:mode==SelectionMode::Add?u||v:mode==SelectionMode::Subtract?u&&!v:u&&v;
            CHECK(combined->contains(x,y)==expected);
        }
    }
    auto inv=invertSelection(*a);CHECK(inv->pixelCount()+a->pixelCount()==w*h);
    // Many fragmented, adjacent and disconnected runs compared pixel by pixel.
    std::mt19937 rng(773);
    for(int repeat=0;repeat<60;++repeat){
        auto randomMask=[&]{
            std::vector<FillSpan> spans;
            for(int y=0;y<h;++y)for(int x=0;x<w;++x)if(rng()%3==0)spans.push_back({y,x,x+1});
            return std::make_shared<SelectionMask>(w,h,std::move(spans));
        };
        auto left=randomMask(),right=randomMask();
        for(auto mode:{SelectionMode::Add,SelectionMode::Subtract,SelectionMode::Intersect}){
            auto result=combineSelection(left,right,mode);
            for(int y=0;y<h;++y)for(int x=0;x<w;++x){
                bool u=left->contains(x,y),v=right->contains(x,y);
                CHECK(result->contains(x,y)==(mode==SelectionMode::Add?u||v:mode==SelectionMode::Subtract?u&&!v:u&&v));
            }
        }
    }
    Layer layer(w,h,Blend::Normal);Brush brush;brush.color={210,20,30,255};brush.size=15;brush.usePressure=false;
    Layer control(w,h,Blend::Normal);
    layer.beginStroke(brush,{5,10,1},a);layer.appendPoint({28,10,1});layer.endStroke();
    control.paint({brush,{{5,10,1},{28,10,1}}});
    for(int y=0;y<h;++y)for(int x=0;x<w;++x)
        CHECK(layer.pixelAt(x,y)==(a->contains(x,y)?control.pixelAt(x,y):Pixel{}));
    auto painted=layer.raster().pixels();
    layer.setHistoryCacheBudget(0);CHECK(layer.undo()&&layer.allocatedTileCount()==0&&layer.redo()&&layer.raster().pixels()==painted);
    // A selected eraser cannot remove paint elsewhere.
    auto all=rectangleSelection(w,h,{0,0,w,h});
    Brush solid=brush;solid.size=70;solid.softness=0;
    layer.paint({solid,{{16,12,1}},{},all});
    auto before=layer.raster().pixels();solid.erase=true;
    layer.paint({solid,{{16,12,1}},{},b});
    for(int y=0;y<h;++y)for(int x=0;x<w;++x)
        CHECK(layer.pixelAt(x,y)==(b->contains(x,y)?Pixel{}:before[y*w+x]));
    // Wand honors protected materials and fill is restricted before traversal.
    Image source(w,h,{240,220,50,255});std::vector<std::uint8_t> mask(w*h,255);
    for(int y=0;y<h;++y)mask[y*w+16]=0;
    Piece piece(source,mask);
    auto wand=piece.selectRegion(Channel::Drawing,5,5,0,true);
    CHECK(wand->pixelCount()==16*h&&!wand->contains(17,5));
    CHECK(piece.floodFill(Channel::Drawing,5,5,brush.color,{0,true,1,false},a));
    for(int y=0;y<h;++y)for(int x=0;x<w;++x)
        CHECK(piece.layer(Channel::Drawing).pixelAt(x,y).a==(a->contains(x,y)&&x<16?255:0));
    CHECK(!piece.floodFill(Channel::Drawing,30,20,brush.color,{0,true,1,false},a));
    std::cout<<"Selection masks, boolean operations, clipped strokes, eraser, wand, fill and replay passed\n";
}
