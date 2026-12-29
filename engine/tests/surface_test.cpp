#include "avatar/paint.hpp"
#include <iostream>
#include <stdexcept>
using namespace avatar;
#define CHECK(x) do{if(!(x))throw std::runtime_error("check failed: " #x);}while(0)
int main(){
    constexpr int n=64;
    SurfaceStyle style;style.first={240,60,10,255};style.second={0,0,255,0};
    Layer linear(n,n,Blend::Normal);
    Stroke op;op.surface=SurfacePaint{style,{8.5f,8.5f,1},{40.5f,8.5f,1},{0,0,n,n}};
    linear.paint(op);
    CHECK(linear.pixelAt(8,8)==style.first&&linear.pixelAt(24,8)==(Pixel{240,60,10,128}));
    CHECK(linear.pixelAt(40,8)==Pixel{}&&linear.pixelAt(55,55)==Pixel{});
    CHECK(linear.pixelAt(24,8)==linear.pixelAt(24,55));
    auto original=linear.raster().pixels();CHECK(linear.undo()&&linear.raster().alphaBounds().empty());
    CHECK(linear.redo()&&linear.raster().pixels()==original);
    linear.setHistoryCacheBudget(0);CHECK(linear.undo()&&linear.redo()&&linear.raster().pixels()==original);
    style.mode=SurfaceMode::Radial;style.second={20,40,200,255};
    auto radial=surfacePreview(style,64,64);CHECK(radial.at(31,31)==radial.at(32,32));CHECK(radial.at(0,0)==style.second);
    style.mode=SurfaceMode::Stripes;style.first={255,0,0,255};style.second={0,0,255,255};
    auto pattern=[&](SurfaceStyle s,Point end){
        Layer result(n,n,Blend::Normal);Stroke stroke;
        stroke.surface=SurfacePaint{s,{0,0,1},end,{0,0,n,n}};result.paint(stroke);return result.raster();
    };
    auto stripe=pattern(style,{16,0,1});CHECK(stripe.at(4,3)==style.first&&stripe.at(12,3)==style.second&&stripe.at(20,3)==style.first);
    auto rotated=pattern(style,{0,16,1});CHECK(rotated.at(3,4)==style.first&&rotated.at(3,12)==style.second);
    style.mode=SurfaceMode::Checker;auto checker=pattern(style,{16,0,1});
    CHECK(checker.at(4,4)==style.first&&checker.at(20,4)==style.second&&checker.at(20,20)==style.first);
    style.mode=SurfaceMode::Dots;auto dots=pattern(style,{16,0,1});
    CHECK(dots.at(8,8)==style.first&&dots.at(1,1)==style.second&&dots.at(24,8)==style.first);
    Image tile(2,2);tile.at(0,0)={255,10,0,255};tile.at(1,0)={0,255,0,255};tile.at(0,1)={0,0,255,255};tile.at(1,1)={255,0,0,0};
    style.mode=SurfaceMode::ImagePattern;style.image=BrushImage(tile);
    auto png=pattern(style,{16,0,1});
    for(int y=0;y<16;++y)for(int x=0;x<16;++x)CHECK(png.at(x,y)==png.at(x+16,y+16));
    CHECK(png.at(3,3).r>png.at(11,3).r);
    // Source silhouette and material protection are applied to the actual editable layer.
    Image source(n,n);std::vector<std::uint8_t> mask(n*n,255);
    for(int y=8;y<56;++y)for(int x=8;x<56;++x)source.at(x,y)={255,255,255,180};
    mask[20*n+20]=0;source.at(21,20)={};
    Piece piece(source,mask);
    style.mode=SurfaceMode::Linear;style.first=style.second={20,30,40,255};style.opacity=.5f;
    auto soft=std::make_shared<SelectionMask>(n,n,std::vector<FillSpan>{{20,18,25}},std::vector<std::uint8_t>{128,255,255,255,255,255,255});
    CHECK(piece.paintSurface(Channel::Shadow,style,{0,0,1},{64,0,1},soft));
    auto& layer=piece.layer(Channel::Shadow);
    CHECK(layer.pixelAt(18,20).a==64&&layer.pixelAt(19,20).a==128);
    CHECK(layer.pixelAt(20,20)==Pixel{}&&layer.pixelAt(21,20)==Pixel{}&&layer.pixelAt(25,20)==Pixel{});
    auto render=piece.render();CHECK(render.at(19,20).a==180&&render.at(20,20)==source.at(20,20)&&render.at(21,20)==Pixel{});
    CHECK(!piece.paintSurface(Channel::Shadow,style,{0,0,1},{0,0,1}));
    CHECK(piece.paintSurface(Channel::Texture,style,{0,0,1},{64,0,1}));
    CHECK(piece.paintSurface(Channel::Light,style,{0,0,1},{64,0,1}));
    CHECK(piece.layer(Channel::Texture).strokes().front().selection==piece.layer(Channel::Light).strokes().front().selection);
    // Reject malformed bounds before modifying pixels or history.
    auto invalid=op;invalid.surface->area.x1=n+1;bool rejected=false;
    try{linear.paint(invalid);}catch(const std::invalid_argument&){rejected=true;}
    CHECK(rejected&&linear.strokes().size()==1&&linear.raster().pixels()==original);
    std::cout<<"Surface painting: premultiplied gradients, all patterns, clipping, history and validation passed\n";
}
