#include "avatar/paint.hpp"
#include <iostream>
#include <stdexcept>
using namespace avatar;
#define CHECK(x) do{if(!(x))throw std::runtime_error("check failed: " #x);}while(0)
int main(){
    constexpr std::size_t blockBytes=64*64*sizeof(Pixel);
    constexpr Pixel red{255,0,0,255},white{255,255,255,255};
    Brush dot{red,8,0,1,false,false};
    Layer large(2000,2000,Blend::Normal);
    CHECK(large.allocatedRasterBytes()==0);
    large.paint({dot,{{30,30,1}}});
    CHECK(large.allocatedTileCount()==1&&large.allocatedRasterBytes()==blockBytes);
    CHECK(large.pixelAt(30,30)==red&&large.pixelAt(1900,1900)==Pixel{});
    large.paint({dot,{{1900,1900,1}}});
    CHECK(large.allocatedTileCount()==2&&large.allocatedRasterBytes()==2*blockBytes);
    CHECK(large.undo()&&large.allocatedTileCount()==1);
    CHECK(large.undo()&&large.allocatedRasterBytes()==0);
    CHECK(large.redo()&&large.allocatedTileCount()==1);
    CHECK(large.redo()&&large.allocatedTileCount()==2);
    large.beginStroke(dot,{64,64,1});
    CHECK(large.allocatedTileCount()==5); // existing tile plus three neighbours
    large.cancelStroke();CHECK(large.allocatedTileCount()==2);
    Brush erase=dot;erase.erase=true;erase.size=20;
    large.paint({erase,{{30,30,1}}});
    CHECK(large.allocatedTileCount()==1&&large.pixelAt(30,30)==Pixel{});
    CHECK(large.undo()&&large.allocatedTileCount()==2);
    Layer copied=large;
    copied.paint({erase,{{30,30,1}}});
    CHECK(copied.allocatedTileCount()==1&&large.pixelAt(30,30)==red);
    // An explicit compatibility view is stable and updated across history operations.
    const auto& flat=large.raster();
    CHECK(large.allocatedRasterBytes()==2000u*2000u*sizeof(Pixel)+2*blockBytes);
    CHECK(flat.at(30,30)==red&&flat.at(1900,1900)==red);
    CHECK(large.undo()&&flat.at(1900,1900)==Pixel{});
    CHECK(large.redo()&&flat.at(1900,1900)==red);
    CHECK(large.undo()&&large.undo()&&flat.alphaBounds().empty());
    CHECK(large.allocatedTileCount()==0);
    // Partial edge blocks and blur across tile boundaries preserve the full image.
    constexpr int w=131,h=129;
    Image base(w,h,white);
    Piece piece(base);
    auto& drawing=piece.layer(Channel::Drawing);
    drawing.paint({dot,{{64,64,1}}});
    drawing.paint({dot,{{130,128,1}}});
    auto sparse=piece.render();
    CHECK(drawing.allocatedTileCount()==7);
    CHECK(drawing.allocatedRasterBytes()==7*blockBytes);
    CHECK(sparse.pixels()==applyTexture(base,drawing.raster(),Blend::Normal,1).pixels());
    drawing.setBlur(1);
    auto full=piece.render();
    Image crop(23,25,white);
    auto cropped=piece.renderRegion(crop,57,53);
    for(int y=0;y<crop.height();++y)for(int x=0;x<crop.width();++x)
        CHECK(cropped.at(x,y)==full.at(x+57,y+53));
    CHECK(full.at(64,62)!=white);
    Piece fresh(base);
    auto& blank=fresh.layer(Channel::Drawing);
    blank.paint({erase,{{64,64,1}}});
    CHECK(blank.allocatedRasterBytes()==0&&fresh.render().pixels()==base.pixels());
    std::cout<<"Sparse 64x64 painting, tile release, copy, snapshot and crop tests passed\n";
}
