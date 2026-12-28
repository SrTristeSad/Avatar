#include "avatar/paint.hpp"
#include <iostream>
#include <limits>
#include <stdexcept>
using namespace avatar;

#define CHECK(x) do { if(!(x)) throw std::runtime_error("check failed: " #x); } while(0)

int main(){
    const Pixel base{180,160,140,255}, ink{100,50,10,255};
    Image src(32,32,base);
    src.at(0,0)={0,0,0,0};
    src.at(1,1)={180,160,140,100};
    std::vector<std::uint8_t> mask(32*32,255);
    mask[5*32+5]=0;
    PaintEngine engine;
    auto& piece=engine.addPiece({"corpo_inteiro",9,1},src,mask);
    auto& other=engine.addPiece({"Retrato",9,1},src);
    auto& layer=piece.layer(Channel::Drawing);
    Brush b{ink,12,0,1,false,false};
    layer.paint({b,{{5.5f,5.5f,1},{20.5f,20.5f,1}}});
    auto painted=piece.render();
    CHECK(painted.at(10,10)==ink);
    CHECK(painted.at(5,5)==base);
    CHECK(painted.at(0,0).a==0);
    CHECK(painted.at(1,1).a==100);
    CHECK(piece.source().pixels()==src.pixels());
    CHECK(other.render().pixels()==src.pixels());
    other.setWeave({{40,40,40,255},4,0.5f,1,Blend::Multiply});
    CHECK(other.render().at(4,0).r < base.r);
    CHECK(other.source().pixels()==src.pixels());
    other.clearWeave();
    CHECK(other.render().pixels()==src.pixels());
    CHECK(layer.undo());
    CHECK(piece.render().pixels()==src.pixels());
    CHECK(layer.redo());
    CHECK(piece.render().pixels()==painted.pixels());
    b.erase=true;
    layer.paint({b,{{10.5f,10.5f,1}}});
    CHECK(piece.render().at(10,10)==base);
    CHECK(layer.undo());
    layer.setOpacity(0);
    CHECK(piece.render().pixels()==src.pixels());
    layer.setOpacity(1); layer.setVisible(false);
    CHECK(piece.render().pixels()==src.pixels());
    auto& shadow=piece.layer(Channel::Shadow);
    shadow.paint({Brush{{128,128,128,255},8,0,1,false,false},{{16.5f,16.5f,1}}});
    CHECK(piece.render().at(16,16).r==90);
    auto& light=piece.layer(Channel::Light);
    light.paint({Brush{{128,128,128,255},8,0,1,false,false},{{16.5f,16.5f,1}}});
    CHECK(piece.render().at(16,16).r>90);
    Image fill(1,1,{128,128,128,255});
    Image input(1,1,{128,128,128,90});
    for(Blend mode:{Blend::Normal,Blend::Multiply,Blend::Overlay,Blend::SoftLight,Blend::Screen,Blend::Add}){
        auto out=applyTexture(input,fill,mode,1);
        CHECK(out.at(0,0).a==90);
    }
    CHECK(applyTexture(input,fill,Blend::Multiply,1).at(0,0).r==64);
    CHECK(applyTexture(input,fill,Blend::Add,1).at(0,0).r==255);
    CHECK(applyTexture(input,fill,Blend::Screen,1).at(0,0).r==192);
    CHECK(applyTexture(input,fill,Blend::Overlay,1).at(0,0).r==128);
    CHECK(applyTexture(input,fill,Blend::SoftLight,1).at(0,0).r==128);
    auto tex=weaveTexture(32,32,{40,40,40,255},4,0.5f);
    CHECK(tex.at(0,0).a!=tex.at(4,0).a);
    CHECK(applyTexture(src,tex,Blend::Multiply,1,mask).at(5,5)==base);
    Layer pressure(32,32,Blend::Normal);
    pressure.paint({Brush{ink,16,0,1,false,true},{{16.5f,16.5f,0.25f}}});
    CHECK(pressure.raster().at(16,16).a>0);
    CHECK(pressure.raster().at(21,16).a==0);
    Image canvas(32,32);
    compositeOver(canvas,painted);
    CHECK(canvas.at(10,10)==ink);
    CHECK(canvas.at(0,0).a==0);
    bool rejected=false;
    try{pressure.paint({Brush{},{{std::numeric_limits<float>::quiet_NaN(),1,1}}});}
    catch(const std::invalid_argument&){rejected=true;}
    CHECK(rejected);
    rejected=false;
    try{Image invalid(0,2);}catch(const std::invalid_argument&){rejected=true;}
    CHECK(rejected);
    std::cout<<"Avatar paint tests passed\n";
}
