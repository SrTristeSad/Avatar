#include "avatar/paint.hpp"
#include <iostream>
#include <stdexcept>
using namespace avatar;
#define CHECK(x) do{if(!(x))throw std::runtime_error("check failed: " #x);}while(0)
namespace {
void equal(const Layer& a,const Layer& b){
    CHECK(a.raster().pixels()==b.raster().pixels());
    CHECK(a.affectedBounds()==b.affectedBounds());
    CHECK(a.strokes().size()==b.strokes().size());
    CHECK(a.allocatedTileCount()==b.allocatedTileCount());
    CHECK(a.historyCacheBytes()<=a.historyCacheBudget());
}
}
int main(){
    Layer fast(257,193,Blend::Normal),reference(257,193,Blend::Normal);
    reference.setHistoryCacheBudget(0);
    const auto& view=fast.raster();
    Image art(12,7,{20,140,240,255});art.at(2,2)={};
    auto stamp=makeImageBrush(art,ImageBrushMode::ColorStamp);
    for(int i=0;i<22;++i){
        auto b=i%4==0?stamp:makeBrushPreset(brushPresets()[i%9].id,{120,30,75,230});
        b.size=16+i;b.rotation=i*13.f;b.textureSeed=i*5;
        Stroke s{b,{{float(7+i*9),float(8+i*6),.6f},{float(24+i*9),float(27+i*6),1}}};
        fast.paint(s);reference.paint(s);equal(fast,reference);
    }
    for(int i=0;i<15;++i){CHECK(fast.undo()&&reference.undo());equal(fast,reference);}
    CHECK(fast.historyStats().cachedUndo>0&&reference.historyStats().replayedUndo==15);
    for(int i=0;i<6;++i){CHECK(fast.redo()&&reference.redo());equal(fast,reference);}
    CHECK(fast.historyStats().cachedRedo>0);
    // Cancelling a live stroke must preserve the old redo branch and flat view.
    auto before=view.pixels();auto bounds=fast.affectedBounds();
    for(auto* l:{&fast,&reference}){
        l->beginStroke(makeBrushPreset("chalk",{70,70,90,255}),{63,64,1});
        l->appendPoint({150,120,.8f});l->cancelStroke();
    }
    equal(fast,reference);CHECK(view.pixels()==before&&fast.affectedBounds()==bounds);
    CHECK(fast.historyStats().cachedCancel==1&&reference.historyStats().replayedCancel==1);
    CHECK(fast.redo()&&reference.redo());equal(fast,reference);
    // Branch replacement invalidates deltas of discarded redos.
    Stroke branch{Brush{{10,220,20,255},15,0,1,false,false},{{190,162,1}}};
    fast.paint(branch);reference.paint(branch);
    CHECK(!fast.redo()&&!reference.redo());equal(fast,reference);
    CHECK(fast.undo()&&reference.undo());equal(fast,reference);
    CHECK(fast.redo()&&reference.redo());equal(fast,reference);
    // Force eviction; old undo operations must still work.
    fast.setHistoryCacheBudget(40000);CHECK(fast.historyCacheBytes()<=40000);
    for(int i=0;i<6;++i){
        Stroke d{branch.brush,{{float(25+i*2),25,1}}};fast.paint(d);reference.paint(d);equal(fast,reference);
    }
    auto hit=fast.historyStats().cachedUndo;
    auto miss=fast.historyStats().replayedUndo;
    CHECK(fast.undo()&&reference.undo());equal(fast,reference);
    CHECK(fast.historyStats().cachedUndo==hit+1);
    CHECK(fast.undo()&&reference.undo());equal(fast,reference);
    CHECK(fast.historyStats().replayedUndo==miss+1);
    CHECK(fast.redo()&&reference.redo());equal(fast,reference);
    // A stroke larger than the cache budget is replayed, not truncated.
    auto broad=branch.brush;broad.size=150;
    fast.beginStroke(broad,{125,95,1});reference.beginStroke(broad,{125,95,1});
    CHECK(fast.historyCacheBytes()<=fast.historyCacheBudget());
    fast.cancelStroke();reference.cancelStroke();equal(fast,reference);
    CHECK(fast.historyStats().replayedCancel==1);
    fast.paint({broad,{{125,95,1}}});reference.paint({broad,{{125,95,1}}});equal(fast,reference);
    CHECK(fast.undo()&&reference.undo());equal(fast,reference);
    // Copy-on-write must isolate both cached deltas and current tiles.
    auto copied=fast;auto unchanged=fast.raster().pixels();
    copied.paint(branch);copied.undo();copied.redo();
    CHECK(fast.raster().pixels()==unchanged);
    fast.setHistoryCacheBudget(0);CHECK(fast.historyCacheBytes()==0);
    while(fast.undo()){CHECK(reference.undo());equal(fast,reference);}
    CHECK(!reference.undo());
    while(fast.redo()){CHECK(reference.redo());equal(fast,reference);}
    CHECK(!reference.redo());
    std::cout<<"Incremental history, bounded cache, eviction, branching and replay tests passed\n";
}
