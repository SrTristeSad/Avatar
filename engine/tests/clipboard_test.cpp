#include "avatar/paint.hpp"
#include <iostream>
#include <random>
#include <stdexcept>
using namespace avatar;
#define CHECK(x) do{if(!(x))throw std::runtime_error("check failed: " #x);}while(0)
int main(){
    constexpr int w=32,h=24;
    std::mt19937 rng(237);
    // Compare run-based circular morphology against a brute-force disk, including canvas edges.
    for(int trial=0;trial<28;++trial){
        std::vector<FillSpan> runs;
        for(int y=0;y<h;++y)for(int x=0;x<w;++x)if(rng()%3!=0)runs.push_back({y,x,x+1});
        SelectionMask mask(w,h,std::move(runs));
        int radius=1+trial%4;
        auto grow=refineSelection(mask,SelectionRefinement::Grow,radius);
        auto shrink=refineSelection(mask,SelectionRefinement::Shrink,radius);
        for(int y=0;y<h;++y)for(int x=0;x<w;++x){
            bool any=false,all=true;
            for(int dy=-radius;dy<=radius;++dy)for(int dx=-radius;dx<=radius;++dx)if(dx*dx+dy*dy<=radius*radius){
                bool in=mask.contains(x+dx,y+dy);any|=in;all&=in;
            }
            CHECK(grow->contains(x,y)==any&&shrink->contains(x,y)==all);
        }
    }
    auto box=rectangleSelection(w,h,{6,6,24,18});
    auto hole=rectangleSelection(w,h,{12,11,13,12});
    auto spike=rectangleSelection(w,h,{24,12,26,13});
    auto notched=combineSelection(combineSelection(box,hole,SelectionMode::Subtract),spike,SelectionMode::Add);
    auto smooth=refineSelection(*notched,SelectionRefinement::Smooth,1);
    CHECK(smooth->contains(12,11)&&!smooth->contains(25,12)&&smooth->contains(10,10)&&!smooth->contains(6,6));
    bool rejected=false;try{refineSelection(*box,SelectionRefinement::Grow,33);}catch(const std::invalid_argument&){rejected=true;}CHECK(rejected);
    // Only selected pixels from the active channel are copied, with exact alpha and holes.
    Layer source(w,h,Blend::Normal),target(w,h,Blend::Normal);
    const Pixel red{220,30,50,128},blue{20,40,230,255};
    Stroke line;line.brush.color=red;line.fill={{4,4,9},{5,4,9},{6,4,9}};source.paint(line);
    auto selection=combineSelection(rectangleSelection(w,h,{4,4,8,7}),rectangleSelection(w,h,{5,5,7,6}),SelectionMode::Subtract);
    auto crop=source.copySelection(selection);
    CHECK(crop&&crop->x==4&&crop->y==4&&crop->image->width()==4&&crop->image->height()==3);
    CHECK(crop->image->at(0,0)==red&&crop->image->at(1,1)==Pixel{}&&crop->image->at(3,1)==red);
    CHECK(!source.copySelection(rectangleSelection(w,h,{20,20,21,21})));
    CHECK(source.copySelection()->image->width()==5);
    auto immutable=crop->image->pixels();CHECK(source.undo()&&crop->image->pixels()==immutable);
    Stroke base;base.brush.color=blue;base.fill={{4,4,8},{5,4,8},{6,4,8}};target.paint(base);
    auto before=target.raster().pixels();CHECK(target.pastePatch(*crop));
    CHECK(target.pixelAt(5,5)==blue&&target.pixelAt(8,4)==Pixel{}&&target.pixelAt(4,4).a==255&&target.pixelAt(4,4)!=blue);
    auto pasted=target.raster().pixels();CHECK(target.rasterPatchBytes()==4*3*sizeof(Pixel));
    CHECK(target.undo()&&target.canRedo()&&target.raster().pixels()==before);
    target.setHistoryCacheBudget(0);CHECK(target.redo()&&target.raster().pixels()==pasted);
    auto clipped=*crop;clipped.x=-2;clipped.y=h-1;CHECK(target.pastePatch(clipped));
    CHECK(target.pixelAt(0,h-1)==red&&target.pixelAt(1,h-1)==red&&target.pixelAt(2,h-1)==Pixel{});
    CHECK(target.rasterPatchBytes()==4*3*sizeof(Pixel));
    CHECK(target.undo()&&target.raster().pixels()==pasted);
    rejected=false;try{target.pastePatch({crop->image,100000,0});}catch(const std::invalid_argument&){rejected=true;}CHECK(rejected&&target.raster().pixels()==pasted);
    CHECK(!target.pastePatch({crop->image,w,0}));
    // Material protection is still applied at composition, not destructive painting.
    Image art(w,h,{255,255,0,255});std::vector<std::uint8_t> mask(w*h,255);
    mask[4*w+4]=0;
    Piece piece(art,mask);CHECK(piece.layer(Channel::Drawing).pastePatch(*crop));
    auto result=piece.render();
    CHECK(result.at(4,4)==art.at(4,4)&&result.at(5,4)!=art.at(5,4)&&piece.source().pixels()==art.pixels());
    std::cout<<"Circular selection refinement, immutable clipboard, alpha composition, clipping and history passed\n";
}
