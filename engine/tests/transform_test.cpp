#include "avatar/paint.hpp"
#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
using namespace avatar;
#define CHECK(x) do{if(!(x))throw std::runtime_error("check failed: " #x);}while(0)
int main(){
    constexpr int w=32,h=24;
    std::array<Point,4> quad{{{4,4,1},{8,4,1},{8,8,1},{4,8,1}}};
    auto selection=polygonSelection(w,h,quad);
    CHECK(selection->pixelCount()==16&&selection->contains(4,4)&&!selection->contains(8,4));
    std::array<Point,6> concave{{{4,4,1},{12,4,1},{12,8,1},{8,8,1},{8,12,1},{4,12,1}}};
    auto notch=polygonSelection(w,h,concave);
    CHECK(notch->pixelCount()==48&&notch->contains(5,9)&&!notch->contains(9,9));
    auto rotated=transformedSelection(*selection,{0,0,90});
    CHECK(rotated->pixelCount()==16&&rotated->contains(4,4)&&rotated->contains(7,7));
    auto scaled=transformedSelection(*selection,{0,0,0,2,2});
    CHECK(scaled->pixelCount()==64&&scaled->contains(2,2)&&!scaled->contains(10,10));
    auto clipped=transformedSelection(*selection,{-6,0});
    CHECK(clipped->pixelCount()==8&&clipped->contains(0,4)&&!clipped->contains(2,4));
    Layer layer(w,h,Blend::Normal);
    auto dot=[&](int x,int y,Pixel color){
        Stroke s;s.brush.color=color;s.fill={{y,x,x+1}};layer.paint(std::move(s));
    };
    const Pixel red{230,20,40,255},blue{20,40,230,255},green{20,230,40,255};
    dot(4,4,red);dot(6,5,green);dot(8,4,blue);
    auto initial=layer.raster().pixels();
    CHECK(!layer.transformSelection(selection,{}));
    CHECK(layer.transformSelection(selection,{2,0}));
    CHECK(layer.pixelAt(4,4)==Pixel{}&&layer.pixelAt(6,4)==red&&layer.pixelAt(8,5)==green&&layer.pixelAt(8,4)==blue);
    auto moved=layer.raster().pixels();
    CHECK(layer.undo()&&layer.raster().pixels()==initial);
    CHECK(layer.redo()&&layer.raster().pixels()==moved);
    CHECK(layer.undo()&&layer.transformSelection(selection,{0,0,90}));
    CHECK(layer.pixelAt(7,4)==red&&layer.pixelAt(4,4)==Pixel{}&&layer.pixelAt(6,6)==green);
    CHECK(layer.undo()&&layer.transformSelection(selection,{0,0,0,2,2}));
    CHECK(layer.pixelAt(2,2)==red&&layer.pixelAt(3,3)==red&&layer.pixelAt(4,4)==Pixel{}&&layer.pixelAt(6,4)==green);
    auto resized=layer.raster().pixels();
    layer.setHistoryCacheBudget(0);
    CHECK(layer.undo()&&layer.raster().pixels()==initial);
    CHECK(layer.redo()&&layer.raster().pixels()==resized);
    auto count=layer.strokes().size();
    bool rejected=false;try{layer.transformSelection(scaled,{0,0,0,0,1});}catch(const std::invalid_argument&){rejected=true;}
    CHECK(rejected&&layer.strokes().size()==count&&layer.raster().pixels()==resized);
    CHECK(!layer.transformSelection(rectangleSelection(w,h,{24,20,30,24}),{1,0}));
    CHECK(layer.undo()&&layer.transformSelection(selection,{-6,0}));
    CHECK(layer.pixelAt(4,4)==Pixel{}&&layer.pixelAt(0,5)==green&&layer.pixelAt(8,4)==blue);
    // Premultiplied interpolation: selected red over transparency retains its color.
    Layer smooth(w,h,Blend::Normal);
    Stroke spot;spot.brush.color=red;spot.fill={{4,4,5}};smooth.paint(spot);
    auto single=rectangleSelection(w,h,{4,4,5,5});
    SelectionTransform half{.5f,0,0,1,1,TransformSampling::Bilinear};
    auto halfMask=transformedSelection(*single,half);
    CHECK(halfMask->pixelCount()==2&&halfMask->contains(4,4)&&halfMask->contains(5,4));
    // Redo must remain available even after successful or throwing preview callbacks.
    smooth.paint(spot);CHECK(smooth.undo()&&smooth.canRedo());
    auto unchanged=smooth.raster().pixels();auto beforeBounds=smooth.affectedBounds();
    auto preview=smooth.previewTransform(single,half,[&]{return smooth.raster();});
    CHECK(preview.at(4,4)==(Pixel{230,20,40,128})&&preview.at(5,4)==(Pixel{230,20,40,128}));
    CHECK(smooth.raster().pixels()==unchanged&&smooth.affectedBounds()==beforeBounds&&smooth.strokes().size()==1&&smooth.canRedo());
    bool previewRejected=false;
    try{smooth.previewTransform(single,half,[]()->Image{throw std::runtime_error("preview failed");});}catch(const std::runtime_error&){previewRejected=true;}
    CHECK(previewRejected&&smooth.raster().pixels()==unchanged&&smooth.canRedo());
    CHECK(smooth.transformSelection(single,half)&&smooth.raster().pixels()==preview.pixels()&&!smooth.canRedo());
    smooth.setHistoryCacheBudget(0);CHECK(smooth.undo()&&smooth.raster().pixels()==unchanged);
    CHECK(smooth.redo()&&smooth.raster().pixels()==preview.pixels());
    // Handle math is independent of the GUI and preserves the rotation center.
    auto stretch=dragTransformHandle(*selection,{},TransformHandle::BottomRight,{8,8,1},{10,12,1});
    CHECK(stretch.scaleX==2&&stretch.scaleY==3);
    auto rotation=dragTransformHandle(*selection,{},TransformHandle::Rotate,{6,0,1},{12,6,1});
    CHECK(std::abs(rotation.angle-90)<.001f);
    auto rotatedStretch=dragTransformHandle(*selection,{0,0,90},TransformHandle::BottomRight,{4,8,1},{2,10,1});
    CHECK(rotatedStretch.scaleX==2&&rotatedStretch.scaleY==2);
    std::cout<<"Lasso, affine selection, alpha-correct interpolation, temporary previews, handles and history passed\n";
}
