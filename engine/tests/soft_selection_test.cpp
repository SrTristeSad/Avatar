#include "avatar/paint.hpp"
#include <iostream>
#include <stdexcept>
using namespace avatar;
#define CHECK(x) do{if(!(x))throw std::runtime_error("check failed: " #x);}while(0)
int main(){
    constexpr int w=32,h=24;
    auto mask=std::make_shared<SelectionMask>(w,h,std::vector<FillSpan>{{4,4,7},{6,2,4}},std::vector<std::uint8_t>{255,128,64,32,200});
    CHECK(mask->hasCoverage()&&mask->coverage(4,4)==255&&mask->coverage(5,4)==128&&mask->coverage(3,6)==200&&!mask->coverage(0,0));
    auto other=rectangleSelection(w,h,{5,4,9,5});
    auto united=combineSelection(mask,other,SelectionMode::Add);
    auto intersected=combineSelection(mask,other,SelectionMode::Intersect);
    auto subtracted=combineSelection(mask,other,SelectionMode::Subtract);
    CHECK(united->coverage(5,4)==255&&united->coverage(3,6)==200);
    CHECK(intersected->coverage(5,4)==128&&intersected->coverage(6,4)==64&&!intersected->coverage(4,4));
    CHECK(!subtracted->coverage(5,4)&&subtracted->coverage(3,6)==200);
    auto invert=invertSelection(*mask);
    CHECK(invert->coverage(5,4)==127&&invert->coverage(4,4)==0&&invert->coverage(0,0)==255);
    auto box=rectangleSelection(w,h,{0,3,19,17});
    for(int radius:{1,3,6}){
        auto feather=featherSelection(*box,radius);
        CHECK(feather->hasCoverage());
        const int divisor=(radius*2+1)*(radius*2+1);
        for(int y=0;y<h;++y)for(int x=0;x<w;++x){
            int sum=0;
            for(int dy=-radius;dy<=radius;++dy)for(int dx=-radius;dx<=radius;++dx)sum+=box->coverage(x+dx,y+dy);
            CHECK(feather->coverage(x,y)==(sum+divisor/2)/divisor);
        }
    }
    // Select by actual channel opacity, then paint under a partially selected mask.
    Layer layer(w,h,Blend::Normal);
    Brush brush;brush.color={230,30,70,255};brush.usePressure=false;brush.size=100;brush.softness=0;
    layer.paint({brush,{{16,12,1}},{},mask});
    CHECK(layer.pixelAt(4,4).a==255&&layer.pixelAt(5,4).a==128&&layer.pixelAt(6,4).a==64&&layer.pixelAt(3,6).a==200);
    CHECK(layer.selectAlpha()->coverages()==mask->coverages());
    auto before=layer.raster().pixels();
    auto copy=layer.copySelection(mask);CHECK(copy&&copy->image->at(5-copy->x,4-copy->y).a==64);
    CHECK(layer.eraseSelected(mask));
    CHECK(layer.pixelAt(4,4)==Pixel{}&&layer.pixelAt(5,4).a==64&&layer.pixelAt(6,4).a==48);
    auto erased=layer.raster().pixels();
    CHECK(layer.selectionCoverageBytes()==mask->coverageBytes());
    CHECK(layer.undo()&&layer.raster().pixels()==before);
    layer.setHistoryCacheBudget(0);CHECK(layer.redo()&&layer.raster().pixels()==erased);
    CHECK(layer.undo()&&layer.transformSelection(mask,{10,0}));
    CHECK(layer.pixelAt(5,4).a==64&&layer.pixelAt(15,4).a==64&&layer.pixelAt(14,4).a==255);
    auto moved=transformedSelection(*mask,{10,0});
    CHECK(moved->coverage(15,4)==128&&moved->coverage(16,4)==64);
    auto bilinear=transformedSelection(*mask,{.5f,0,0,1,1,TransformSampling::Bilinear});
    CHECK(bilinear->coverage(4,4)==128&&bilinear->coverage(5,4)==192);
    CHECK(layer.undo()&&layer.raster().pixels()==before);
    // Fill and erase use the same immutable coverage rather than binary support.
    Piece piece(Image(w,h,{220,200,100,255}));
    CHECK(piece.floodFill(Channel::Drawing,4,4,brush.color,{255,false,1,false},mask));
    auto& fill=piece.layer(Channel::Drawing);
    CHECK(fill.pixelAt(5,4).a==128&&fill.pixelAt(6,4).a==64&&!fill.pixelAt(7,4).a);
    CHECK(piece.floodFill(Channel::Drawing,4,4,brush.color,{255,false,1,true},mask));
    CHECK(fill.pixelAt(5,4).a==64&&fill.pixelAt(4,4).a==0);
    // Reject inconsistent coverage vectors and invalid radii.
    bool rejected=false;try{SelectionMask invalid(w,h,{{1,1,3}},{255});}catch(const std::invalid_argument&){rejected=true;}CHECK(rejected);
    rejected=false;try{featherSelection(*box,0);}catch(const std::invalid_argument&){rejected=true;}CHECK(rejected);
    std::cout<<"Weighted selections, feather, boolean operations, painting, fill, cut, transforms and history passed\n";
}
