#include "avatar/paint.hpp"
#include <iostream>
#include <stdexcept>
using namespace avatar;
#define CHECK(x) do{if(!(x))throw std::runtime_error("check failed: " #x);}while(0)
int main(){
    constexpr int n=64;
    Image source(n,n);std::vector<std::uint8_t> material(n*n,255);
    for(int y=6;y<58;++y)for(int x=6;x<58;++x)source.at(x,y)={200,180,160,230};
    material[20*n+20]=0;source.at(24,24)={};
    Piece piece(source,material);
    auto selection=featherSelection(*rectangleSelection(n,n,{8,8,57,54}),2);
    SurfaceStyle style;style.first={70,20,10,255};style.second={80,120,240,20};style.opacity=.8f;
    SurfaceDraft draft{SurfacePaint{style,{8,8,1},{40,29,1},{}},selection};
    auto original=piece.render();
    auto preview=piece.renderSurfacePreviewRegion(source,0,0,n,n,Channel::Shadow,draft);
    CHECK(preview.pixels()!=original.pixels()&&piece.layers().empty()&&piece.render().pixels()==original.pixels());
    CHECK(piece.paintSurface(Channel::Shadow,style,draft.paint.start,draft.paint.end,selection));
    CHECK(piece.render().pixels()==preview.pixels());
    auto& shadow=piece.layer(Channel::Shadow);shadow.setBlur(.45f);
    // Compare using blurred composition and another surface in a later channel.
    SurfaceStyle highlight;highlight.first={255,255,255,180};highlight.second={255,255,255,0};
    CHECK(piece.paintSurface(Channel::Light,highlight,{10,10,1},{50,50,1}));
    auto firstShadow=shadow.raster().pixels();
    auto firstFrame=piece.render();
    CHECK(piece.paintSurface(Channel::Shadow,style,{18,5,1},{32,44,1}));
    auto secondFrame=piece.render();auto secondShadow=shadow.raster().pixels();
    const auto& last=shadow.strokes().back();
    auto base=shadow.prepareSurfaceEdit();CHECK(base);
    auto staged=SurfaceDraft{*last.surface,last.selection,&*base};
    CHECK(piece.renderSurfacePreviewRegion(source,0,0,n,n,Channel::Shadow,staged).pixels()==secondFrame.pixels());
    staged.paint.style.mode=SurfaceMode::Checker;staged.paint.style.opacity=.4f;staged.paint.end={53,36,1};
    auto edited=piece.renderSurfacePreviewRegion(source,0,0,n,n,Channel::Shadow,staged);
    CHECK(edited.pixels()!=secondFrame.pixels()&&piece.render().pixels()==secondFrame.pixels()&&shadow.raster().pixels()==secondShadow);
    CHECK(shadow.replaceLastSurface(*base,staged.paint.style,staged.paint.start,staged.paint.end));
    CHECK(shadow.strokes().size()==2&&piece.render().pixels()==edited.pixels());
    auto replacement=shadow.raster().pixels();
    CHECK(!shadow.replaceLastSurface(*base,style,{0,0,1},{32,32,1})); // Stale edit token.
    CHECK(shadow.undo()&&shadow.raster().pixels()==firstShadow&&piece.render().pixels()==firstFrame.pixels());
    CHECK(shadow.redo()&&shadow.raster().pixels()==replacement);
    // Repeat when cached undo is unavailable; the reconstructed base must be exact.
    shadow.setHistoryCacheBudget(0);
    base=shadow.prepareSurfaceEdit();CHECK(base);
    staged={*shadow.strokes().back().surface,shadow.strokes().back().selection,&*base};
    staged.paint.style.opacity=0;
    auto removed=piece.renderSurfacePreviewRegion(source,0,0,n,n,Channel::Shadow,staged);
    CHECK(removed.pixels()==firstFrame.pixels());
    CHECK(shadow.replaceLastSurface(*base,staged.paint.style,staged.paint.start,staged.paint.end));
    CHECK(shadow.raster().pixels()==firstShadow&&shadow.strokes().size()==2);
    CHECK(shadow.undo()&&shadow.redo()&&shadow.raster().pixels()==firstShadow);
    shadow.paint({makeBrushPreset("ink",{0,0,0,255}),{{22,22,1}}});CHECK(!shadow.canEditLastSurface()&&!shadow.prepareSurfaceEdit());
    std::cout<<"Surface draft and replacement: exact compositing, cached/replayed bases, isolation and history passed\n";
}
