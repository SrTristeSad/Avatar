#include "avatar/paint.hpp"
#include <iostream>
#include <stdexcept>
using namespace avatar;
#define CHECK(x) do{if(!(x))throw std::runtime_error("check failed: " #x);}while(0)
int main(){
    const Pixel red{255,0,0,255}, blue{0,0,255,255}, white{255,255,255,255};
    Image source(4,2,red);
    source.at(0,0)={0,255,0,0};
    source.at(3,0)=blue;
    auto stamp=makeImageBrush(source,ImageBrushMode::ColorStamp);
    Layer layer(64,64,Blend::Normal);
    CHECK(layer.allocatedRasterBytes()==0);
    layer.setOpacity(.8f);layer.setBlur(.4f);CHECK(layer.allocatedRasterBytes()==0);
    layer.paint({stamp,{{32,32,1}}});
    CHECK(layer.allocatedRasterBytes()==64u*64u*sizeof(Pixel));
    CHECK(layer.raster().at(30,31)==Pixel{});
    CHECK(layer.raster().at(33,31)==blue);
    CHECK(layer.raster().at(31,31)==red);
    auto baseline=layer.raster().pixels();
    CHECK(layer.undo()&&layer.raster().alphaBounds().empty());
    CHECK(layer.redo()&&layer.raster().pixels()==baseline);
    stamp.rotation=90;Layer rotate(64,64,Blend::Normal);rotate.paint({stamp,{{32,32,1}}});
    auto rect=rotate.raster().alphaBounds();CHECK(rect.height()>rect.width());
    stamp.rotation=0;stamp.size=16;
    Layer scaled(64,64,Blend::Normal);scaled.paint({stamp,{{32,32,1}}});
    CHECK(scaled.raster().at(32,32).a==255);
    for(auto p:scaled.raster().pixels())CHECK(p.g==0); // transparent green cannot bleed
    auto bound=scaled.affectedBounds(),actual=scaled.raster().alphaBounds();
    CHECK(bound.x0<=actual.x0&&bound.y0<=actual.y0&&bound.x1>=actual.x1&&bound.y1>=actual.y1);
    auto mask=makeImageBrush(source,ImageBrushMode::AlphaMask,blue);
    Layer mono(64,64,Blend::Normal);mono.paint({mask,{{32,32,1}}});
    CHECK(mono.raster().at(31,31)==blue&&mono.raster().at(30,31)==Pixel{});
    Image bw(2,1,white);bw.at(0,0)={0,0,0,255};
    auto luminance=makeImageBrush(bw,ImageBrushMode::LuminanceMask,red);
    Layer gray(64,64,Blend::Normal);gray.paint({luminance,{{32,32.5f,1}}});
    CHECK(gray.raster().at(31,32)==red&&gray.raster().at(32,32)==Pixel{});
    // Protected material and transparent silhouette remain unchanged.
    Image fabric(64,64,white);fabric.at(31,31)={};
    std::vector<std::uint8_t> coverage(64u*64u,255);coverage[31*64+33]=0;
    Piece piece(std::move(fabric),coverage);
    piece.layer(Channel::Drawing).paint({makeImageBrush(source,ImageBrushMode::ColorStamp),{{32,32,1}}});
    auto result=piece.render();
    CHECK(result.at(31,31)==Pixel{}&&result.at(33,31)==white&&result.at(32,31)==red);
    CHECK(piece.layer(Channel::Light).allocatedRasterBytes()==0);
    CHECK(piece.render().pixels()==result.pixels());
    CHECK(piece.layer(Channel::Light).allocatedRasterBytes()==0);
    bool rejected=false;try{makeImageBrush(Image(513,1),ImageBrushMode::ColorStamp);}catch(const std::invalid_argument&){rejected=true;}
    CHECK(rejected);
    Brush bad;bad.tip=BrushTip::ImageMask;Layer unused(64,64,Blend::Normal);rejected=false;
    try{unused.paint({bad,{{32,32,1}}});}catch(const std::invalid_argument&){rejected=true;}
    CHECK(rejected&&unused.allocatedRasterBytes()==0);
    std::cout<<"Image brushes, color stamps, masks, lazy rasters and history tests passed\n";
}
