#include "avatar/paint.hpp"
#include <algorithm>
#include <iostream>
#include <random>
#include <stdexcept>
using namespace avatar;
#define CHECK(x) do{if(!(x))throw std::runtime_error("check failed: " #x);}while(0)

int main(){
    // Compare scanline traversal against a reference four-neighbour BFS.
    std::mt19937 random(125);
    constexpr int w=23,h=19;
    for(int iteration=0;iteration<80;++iteration){
        Image input(w,h);std::vector<std::uint8_t> mask(w*h);
        for(int y=0;y<h;++y)for(int x=0;x<w;++x){
            int kind=random()%4;input.at(x,y)={static_cast<std::uint8_t>(20+kind*9),10,30,static_cast<std::uint8_t>(kind==3?0:255)};
            mask[y*w+x]=(random()%7)?255:0;
        }
        int sx=random()%w,sy=random()%h,tolerance=random()%20;
        auto base=input.at(sx,sy);
        auto matches=[&](int x,int y){
            auto p=input.at(x,y);return mask[y*w+x]&&p.a&&std::abs(int(p.r)-int(base.r))<=tolerance&&p.a==base.a;
        };
        for(bool connected:{true,false}){
            std::vector<std::uint8_t> wanted(w*h),actual(w*h);
            if(matches(sx,sy)){
                if(connected){
                    std::vector<std::pair<int,int>> queue{{sx,sy}};wanted[sy*w+sx]=1;
                    for(std::size_t i=0;i<queue.size();++i){
                        auto [x,y]=queue[i];
                        for(auto [nx,ny]:{std::pair{x-1,y},std::pair{x+1,y},std::pair{x,y-1},std::pair{x,y+1}}){
                            if(nx<0||ny<0||nx>=w||ny>=h||wanted[ny*w+nx]||!matches(nx,ny))continue;
                            wanted[ny*w+nx]=1;queue.emplace_back(nx,ny);
                        }
                    }
                }else for(int y=0;y<h;++y)for(int x=0;x<w;++x)wanted[y*w+x]=matches(x,y);
            }
            for(auto run:findFillSpans(input,mask,sx,sy,tolerance,connected))
                for(int x=run.x0;x<run.x1;++x){CHECK(!actual[run.y*w+x]);actual[run.y*w+x]=1;}
            CHECK(actual==wanted);
        }
    }
    Image source(40,20,{240,230,60,255});std::vector<std::uint8_t> mask(800,255);
    for(int y=0;y<20;++y){source.at(20,y)={0,0,0,255};mask[y*40+20]=0;source.at(0,y)={};}
    Piece piece(source,mask);Pixel red{220,30,40,255};
    FillOptions opts{0,true,1,false};
    CHECK(!piece.floodFill(Channel::Drawing,20,6,red,opts)&&!piece.floodFill(Channel::Drawing,0,6,red,opts));
    CHECK(piece.floodFill(Channel::Drawing,2,6,red,opts));
    auto& layer=piece.layer(Channel::Drawing);
    CHECK(layer.strokes().size()==1&&layer.strokes().front().points.empty()&&layer.strokes().front().fill.size()==20);
    CHECK(layer.affectedBounds()==(Rect{1,0,20,20}));
    CHECK(layer.pixelAt(3,6)==red&&layer.pixelAt(21,6).a==0);
    CHECK(piece.render().at(20,6)==source.at(20,6));
    const auto first=piece.render().pixels();
    CHECK(layer.undo()&&piece.render().pixels()==source.pixels()&&layer.redo()&&piece.render().pixels()==first);
    // Uncached history replay must include exact fills.
    layer.setHistoryCacheBudget(0);CHECK(layer.undo()&&piece.render().pixels()==source.pixels()&&layer.redo()&&piece.render().pixels()==first);
    opts.contiguous=false;
    CHECK(piece.floodFill(Channel::Drawing,22,6,red,opts));
    CHECK(layer.pixelAt(22,6)==red);
    opts.erase=true;opts.opacity=.5f;
    CHECK(piece.floodFill(Channel::Drawing,5,6,red,opts));
    CHECK(layer.pixelAt(5,6).a>=127&&layer.pixelAt(5,6).a<=128&&layer.pixelAt(22,6).a==layer.pixelAt(5,6).a);
    auto before=layer.raster().pixels();auto revision=layer.revision();
    Stroke invalid;invalid.fill={{0,1,20},{0,10,30}};
    bool rejected=false;try{layer.paint(invalid);}catch(const std::invalid_argument&){rejected=true;}
    CHECK(rejected&&layer.revision()==revision&&layer.raster().pixels()==before);
    CHECK(layer.undo()&&layer.pixelAt(5,6)==red&&layer.redo()&&layer.raster().pixels()==before);
    // A painted barrier in the active channel separates an otherwise uniform material.
    Piece divided(Image(40,20,{240,230,60,255}));
    Brush ink;ink.size=1;ink.softness=0;ink.usePressure=false;ink.color={0,0,0,255};ink.spacing=.1f;
    divided.layer(Channel::Drawing).paint({ink,{{20.5f,.5f,1},{20.5f,19.5f,1}}});
    CHECK(divided.floodFill(Channel::Drawing,5,5,red,{0,true,1,false}));
    CHECK(divided.layer(Channel::Drawing).pixelAt(30,5).a==0);
    std::cout<<"Scanline fill, masks, tolerance, disconnected regions, history and erase passed\n";
}
