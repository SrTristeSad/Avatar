#include "avatar/editor.hpp"
#include "avatar/png.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace avatar;
namespace fs=std::filesystem;
#define CHECK(x) do{if(!(x))throw std::runtime_error("check failed: " #x);}while(0)
struct Temp{
    fs::path path=fs::temp_directory_path()/("avatar-editor-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Temp(){fs::create_directory(path);}
    ~Temp(){std::error_code ec;fs::remove_all(path,ec);}
};
int main(){
    Temp t;constexpr int size=128;
    for(auto m:{Mode::Portrait,Mode::WholeBody})for(auto c:{Category::Body,Category::Outfit,Category::Eyes}){
        auto dir=t.path/"assets"/modeDirectory(m)/categoryDirectory(c);fs::create_directories(dir);
        savePng(dir/"01.png",Image(size,size,c==Category::Outfit?Pixel{255,255,0,255}:c==Category::Eyes?Pixel{0,255,255,255}:Pixel{255,255,255,255}));
    }
    for(auto m:{Mode::Portrait,Mode::WholeBody})for(int i=2;i<=5;++i)
        savePng(t.path/"assets"/modeDirectory(m)/categoryDirectory(Category::Eyes)/("0"+std::to_string(i)+".png"),Image(size,size,{0,255,255,255}));
    CanvasViewport camera;camera.setArea(900,600);
    auto initial=camera.artwork();CHECK(initial.width()==564&&camera.zoom()==1);
    int anchorX=initial.x0+141,anchorY=initial.y0+282;
    camera.zoomAt(anchorX,anchorY,2);auto zoomed=camera.artwork();
    CHECK(zoomed.width()==1128&&camera.zoom()==2);
    CHECK(std::abs((anchorX-zoomed.x0)/double(zoomed.width())-.25)<.002);
    CHECK(std::abs((anchorY-zoomed.y0)/double(zoomed.height())-.5)<.002);
    camera.panBy(51,-20);CHECK(camera.artwork().x0==zoomed.x0+51&&camera.artwork().y0==zoomed.y0-20);
    camera.panBy(100000,100000);CHECK(camera.artwork().x0<=900-24&&camera.artwork().y0<=600-24);
    camera.zoomAt(450,300,100);CHECK(camera.zoom()==8);
    camera.reset();CHECK(camera.artwork()==initial);
    camera.zoomAt(450,300,.1);CHECK(camera.zoom()==.5&&camera.artwork().width()==282);
    camera.reset();
    Image margin(100,100);
    for(int y=25;y<75;++y)for(int x=35;x<65;++x)margin.at(x,y)={255,0,0,255};
    margin.at(50,50)={0,255,0,0};
    auto thumb=makeThumbnail(margin,64);auto tb=thumb.alphaBounds();
    CHECK(tb.height()==56&&tb.width()<tb.height());
    for(auto p:thumb.pixels())CHECK(p.g==0);
    CHECK(makeThumbnail(Image(20,20),32).alphaBounds().empty());
    // Batched input equals individually delivered input, including pressure-only changes.
    Layer sequential(128,128,Blend::Normal),batched(128,128,Blend::Normal);
    Brush testBrush=makeBrushPreset("chalk",{180,65,40,255});
    Point start{12,12,.3f};
    std::array<Point,5> samples{{start,{34,60,.5f},{34,60,.5f},{34,60,.8f},{110,98,1}}};
    sequential.beginStroke(testBrush,start);batched.beginStroke(testBrush,start);
    for(auto p:samples)sequential.appendPoint(p);
    batched.appendPoints(samples);
    CHECK(sequential.raster().pixels()==batched.raster().pixels());
    auto before=batched.raster().pixels();auto revision=batched.revision();
    std::array<Point,2> invalid{{{60,60,.7f},{200,0,1}}};
    bool bad=false;try{batched.appendPoints(invalid);}catch(const std::invalid_argument&){bad=true;}
    CHECK(bad&&batched.revision()==revision&&batched.raster().pixels()==before);
    sequential.endStroke();batched.endStroke();
    CHECK(batched.strokes().size()==1&&batched.strokes()[0].points.size()==4);
    CHECK(batched.undo()&&batched.redo()&&batched.raster().pixels()==before);
    // Geometry shares the same stroke history, masks, brushes and project format.
    auto rectPath=shapePath(PaintTool::Rectangle,{90,65,.1f},{20,15,.8f});
    CHECK(rectPath.size()==5&&rectPath[0].x==20&&rectPath[0].y==15&&rectPath[4].x==20&&rectPath[4].y==15);
    auto ellipsePath=shapePath(PaintTool::Ellipse,{15,20,0},{100,85,0});
    CHECK(ellipsePath.size()>=25&&ellipsePath.size()<=513&&ellipsePath.front().x==ellipsePath.back().x);
    for(auto p:ellipsePath)CHECK(p.x>=15&&p.x<=100&&p.y>=20&&p.y<=85&&p.pressure==1);
    CHECK(shapePath(PaintTool::Ellipse,{20,10,1},{20,90,1}).size()==2);
    EditorSession tools(t.path,size);
    tools.engine().select(Category::Eyes,0); // Opaque synthetic eyes would obscure the garment.
    auto clean=tools.engine().render();
    Rect geometryView{20,30,276,286};
    tools.brush().size=6;tools.brush().color={230,10,40,255};
    tools.setPaintTool(PaintTool::Rectangle);
    CHECK(tools.beginStroke(geometryView,60,60));
    tools.appendStroke(geometryView,220,240,.2f);
    CHECK(tools.shapeActive()&&tools.strokeActive()&&tools.shapePreview().size()==5);
    CHECK(!tools.dirty()&&tools.engine().editedPiece(Category::Outfit)==nullptr&&tools.engine().render().pixels()==clean.pixels());
    tools.cancelStroke();CHECK(!tools.strokeActive()&&!tools.dirty());
    CHECK(tools.beginStroke(geometryView,60,60));
    tools.appendStroke(geometryView,220,240,.2f);tools.endStroke();
    CHECK(tools.dirty()&&!tools.shapeActive());
    auto painted=tools.engine().render();CHECK(painted.pixels()!=clean.pixels());
    auto* geometryPiece=tools.engine().editedPiece(Category::Outfit);
    CHECK(geometryPiece&&geometryPiece->layer(Channel::Drawing).strokes().size()==1);
    CHECK(geometryPiece->layer(Channel::Drawing).strokes().front().points.size()==5);
    CHECK(tools.undo()&&tools.engine().render().pixels()==clean.pixels());
    CHECK(tools.redo()&&tools.engine().render().pixels()==painted.pixels());
    tools.setPaintTool(PaintTool::Line);CHECK(tools.beginStroke(geometryView,60,80));
    std::array<CanvasSample,3> lineSamples{{{100,90,.2f},{120,110,.4f},{200,180,.1f}}};
    tools.appendStroke(geometryView,lineSamples);CHECK(tools.shapePreview().size()==2);tools.endStroke();
    CHECK(geometryPiece->layer(Channel::Drawing).strokes().back().points.size()==2);
    tools.setPaintTool(PaintTool::Ellipse);CHECK(tools.beginStroke(geometryView,80,90));
    tools.appendStroke(geometryView,200,210);tools.endStroke();
    CHECK(geometryPiece->layer(Channel::Drawing).strokes().back().points.size()>=25);
    tools.setPaintTool(PaintTool::Stamp);CHECK(tools.beginStroke(geometryView,90,100));
    tools.appendStroke(geometryView,170,160);tools.endStroke();
    CHECK(geometryPiece->layer(Channel::Drawing).strokes().back().points.size()==1);
    auto geometryProject=t.path/"geometry.avatar";tools.save(geometryProject);
    auto full=tools.engine().render();EditorSession reloaded(t.path,size);reloaded.open(geometryProject);
    CHECK(reloaded.engine().render().pixels()==full.pixels());
    reloaded.setPaintTool(PaintTool::Eyedropper);auto expected=reloaded.engine().renderPreview(64).at(32,32);
    CHECK(reloaded.pickBrushColor(geometryView,148,158,64)&&!reloaded.dirty());
    CHECK(reloaded.brush().color==(Pixel{expected.r,expected.g,expected.b,255}));
    CHECK(!reloaded.pickBrushColor(geometryView,19,158,64)&&!reloaded.beginStroke(geometryView,148,158));
    EditorSession bucket(t.path,size);bucket.engine().select(Category::Eyes,0);
    auto bucketClean=bucket.engine().render();bucket.setPaintTool(PaintTool::Fill);
    bucket.fillOptions().tolerance=0;bucket.brush().color={12,130,230,255};
    CHECK(!bucket.fillAt(geometryView,19,158)&&!bucket.dirty());
    CHECK(bucket.fillAt(geometryView,148,158)&&bucket.dirty());
    auto bucketPainted=bucket.engine().render();CHECK(bucketPainted.pixels()!=bucketClean.pixels());
    CHECK(bucket.undo()&&bucket.engine().render().pixels()==bucketClean.pixels()&&bucket.redo());
    auto mixedPng=t.path/"mixed.png";savePng(mixedPng,Image(6,6,{200,30,70,255}));bucket.stampImage(mixedPng);
    bucket.setPaintTool(PaintTool::Stamp);CHECK(bucket.beginStroke(geometryView,100,100));bucket.endStroke();
    auto bucketFile=t.path/"fill.avatar";bucket.save(bucketFile);
    auto mixedFrame=bucket.engine().render();
    {std::ifstream in(bucketFile);std::string line;bool version4=false;while(std::getline(in,line))if(line=="format=avatar-native-4")version4=true;CHECK(version4);}
    EditorSession reopened(t.path,size);reopened.open(bucketFile);
    CHECK(reopened.engine().render().pixels()==mixedFrame.pixels()&&!reopened.dirty());
    auto& mixedLayer=reopened.engine().editedPiece(Category::Outfit)->layer(Channel::Drawing);
    CHECK(mixedLayer.strokes()[0].fill.size()==static_cast<std::size_t>(size)&&mixedLayer.strokes()[1].brush.image.get());
    // Selection is transient UI state; clipped historical strokes persist.
    EditorSession selectionEditor(t.path,size);selectionEditor.engine().select(Category::Eyes,0);
    selectionEditor.setPaintTool(PaintTool::SelectRectangle);
    CHECK(selectionEditor.beginStroke(geometryView,60,70));selectionEditor.appendStroke(geometryView,180,190);selectionEditor.endStroke();
    CHECK(selectionEditor.selection()&&selectionEditor.selection()->pixelCount()==60*60&&!selectionEditor.dirty());
    CHECK(selectionEditor.engine().editedPiece(Category::Outfit)==nullptr);
    auto savedMask=selectionEditor.selection();
    selectionEditor.setPaintTool(PaintTool::Freehand);selectionEditor.brush().size=32;selectionEditor.brush().color={235,40,80,255};
    CHECK(selectionEditor.beginStroke(geometryView,60,120));selectionEditor.appendStroke(geometryView,230,120);selectionEditor.endStroke();
    selectionEditor.setPaintTool(PaintTool::Line);CHECK(selectionEditor.beginStroke(geometryView,70,130));selectionEditor.appendStroke(geometryView,230,130);selectionEditor.endStroke();
    auto& selectedLayer=selectionEditor.engine().editedPiece(Category::Outfit)->layer(Channel::Drawing);
    CHECK(selectedLayer.strokes()[0].selection==savedMask&&selectedLayer.strokes()[1].selection==savedMask);
    for(int y=0;y<size;++y)for(int x=0;x<size;++x)if(!savedMask->contains(x,y))CHECK(!selectedLayer.pixelAt(x,y).a);
    auto selectedPng=t.path/"selected-stamp.png";savePng(selectedPng,Image(6,6,{44,210,90,255}));
    selectionEditor.stampImage(selectedPng);selectionEditor.setPaintTool(PaintTool::Stamp);
    CHECK(selectionEditor.beginStroke(geometryView,120,145));selectionEditor.endStroke();
    selectionEditor.setPaintTool(PaintTool::Fill);selectionEditor.brush().color={23,60,180,255};
    CHECK(selectionEditor.fillAt(geometryView,170,180));
    CHECK(selectedLayer.strokes()[2].selection==savedMask&&!selectedLayer.strokes()[3].fill.empty());
    selectionEditor.clearSelection();CHECK(!selectionEditor.selection());
    auto selectionPath=t.path/"selected.avatar";selectionEditor.save(selectionPath);
    {std::ifstream in(selectionPath);std::string line;int masks=0;bool v5=false;while(std::getline(in,line)){if(line.starts_with("selection."))++masks;if(line=="format=avatar-native-5")v5=true;}CHECK(v5&&masks==1);}
    EditorSession selectionReload(t.path,size);selectionReload.open(selectionPath);
    CHECK(!selectionReload.selection()&&selectionReload.engine().render().pixels()==selectionEditor.engine().render().pixels());
    const auto& loadedSelectionLayer=selectionReload.engine().editedPiece(Category::Outfit)->layer(Channel::Drawing);
    CHECK(loadedSelectionLayer.strokes()[0].selection==loadedSelectionLayer.strokes()[1].selection&&loadedSelectionLayer.strokes()[2].brush.image.get()&&!loadedSelectionLayer.strokes()[3].fill.empty());
    selectionEditor.setPaintTool(PaintTool::Lasso);
    CHECK(selectionEditor.beginStroke(geometryView,60,70));
    selectionEditor.appendStroke(geometryView,180,70);
    selectionEditor.appendStroke(geometryView,180,190);
    selectionEditor.appendStroke(geometryView,60,190);
    CHECK(selectionEditor.shapePreview().size()==5);
    selectionEditor.endStroke();
    CHECK(selectionEditor.selection()->pixelCount()==3600&&!selectionEditor.dirty());
    auto beforeTransform=selectedLayer.raster().pixels();
    selectionEditor.setPaintTool(PaintTool::TransformMove);
    CHECK(selectionEditor.beginStroke(geometryView,100,100));
    selectionEditor.appendStroke(geometryView,120,100);selectionEditor.endStroke();
    CHECK(selectionEditor.selection()->contains(30,20)&&!selectionEditor.selection()->contains(20,20));
    CHECK(selectionEditor.dirty()&&selectedLayer.raster().pixels()!=beforeTransform);
    CHECK(selectionEditor.undo()&&selectedLayer.raster().pixels()==beforeTransform);
    CHECK(selectionEditor.redo());
    CHECK(selectionEditor.transformCurrentSelection({0,0,90,1.2f,.8f}));
    auto transformedFrame=selectionEditor.engine().render().pixels();
    auto transformPath=t.path/"transformed.avatar";selectionEditor.save(transformPath);
    {std::ifstream in(transformPath);std::string line;bool v6=false;while(std::getline(in,line))if(line=="format=avatar-native-6")v6=true;CHECK(v6);}
    EditorSession transformedReload(t.path,size);transformedReload.open(transformPath);
    CHECK(!transformedReload.selection()&&transformedReload.engine().render().pixels()==transformedFrame);
    auto& transformedLayer=transformedReload.engine().editedPiece(Category::Outfit)->layer(Channel::Drawing);
    CHECK(transformedLayer.strokes().size()==6&&transformedLayer.strokes()[4].transform&&transformedLayer.strokes()[5].transform);
    CHECK(transformedLayer.raster().pixels()==selectedLayer.raster().pixels());
    // Full avatar preview matches the committed pixels, without changing dirty state or history.
    auto currentRaster=selectedLayer.raster().pixels();
    SelectionTransform soft{.5f,1.5f,17,1.1f,.9f,TransformSampling::Bilinear};
    auto softPreview=selectionEditor.renderTransformPreview(size,soft);
    CHECK(!selectionEditor.dirty()&&selectedLayer.raster().pixels()==currentRaster&&selectedLayer.strokes().size()==6);
    CHECK(selectionEditor.engine().render().pixels()==transformedFrame);
    CHECK(softPreview.pixels()!=transformedFrame);
    CHECK(selectionEditor.transformCurrentSelection(soft)&&selectionEditor.engine().render().pixels()==softPreview.pixels());
    // Handle gestures use the same preview and commit path. Cancelling cannot change the raster.
    auto bounds=selectionBounds(*selectionEditor.selection());
    int handleX=geometryView.x0+bounds.x1*2,handleY=geometryView.y0+bounds.y1*2;
    auto preHandle=selectedLayer.raster().pixels();
    SelectionTransform defaults{0,0,0,1,1,TransformSampling::Bilinear};
    CHECK(selectionEditor.beginTransformDrag(geometryView,handleX,handleY,defaults,TransformHandle::BottomRight));
    selectionEditor.appendStroke(geometryView,handleX+16,handleY+12);
    auto gesture=selectionEditor.pendingSelectionTransform();
    CHECK(gesture&&gesture->scaleX>1&&gesture->scaleY>1);
    auto gesturePreview=selectionEditor.renderTransformPreview(size,*gesture);
    selectionEditor.cancelStroke();
    CHECK(!selectionEditor.pendingSelectionTransform()&&selectedLayer.raster().pixels()==preHandle);
    CHECK(selectionEditor.beginTransformDrag(geometryView,handleX,handleY,defaults,TransformHandle::BottomRight));
    selectionEditor.appendStroke(geometryView,handleX+16,handleY+12);selectionEditor.endStroke();
    CHECK(selectionEditor.engine().render().pixels()==gesturePreview.pixels());
    auto softPath=t.path/"smooth.avatar";selectionEditor.save(softPath);
    {std::ifstream in(softPath);std::string line;bool v7=false;while(std::getline(in,line))if(line=="format=avatar-native-7")v7=true;CHECK(v7);}
    EditorSession softReload(t.path,size);softReload.open(softPath);
    auto& softLayer=softReload.engine().editedPiece(Category::Outfit)->layer(Channel::Drawing);
    CHECK(softLayer.strokes().size()==8&&softLayer.strokes()[4].transform->sampling==TransformSampling::Nearest&&softLayer.strokes()[7].transform->sampling==TransformSampling::Bilinear);
    CHECK(softLayer.raster().pixels()==selectedLayer.raster().pixels()&&softReload.engine().render().pixels()==gesturePreview.pixels());
    // Copy paint across channels and pieces; the clipboard is not part of the project.
    CHECK(selectionEditor.refineCurrentSelection(SelectionRefinement::Grow,2)&&!selectionEditor.dirty());
    auto expectedCrop=selectedLayer.copySelection(selectionEditor.selection());
    CHECK(expectedCrop&&selectionEditor.copyCurrentSelection()&&!selectionEditor.dirty());
    CHECK(selectionEditor.clipboardBounds().width()==expectedCrop->image->width());
    auto rasterBeforeCopy=selectedLayer.raster().pixels();
    selectionEditor.setChannel(Channel::Texture);
    CHECK(selectionEditor.pasteClipboard()&&selectionEditor.dirty());
    auto& textureLayer=selectionEditor.engine().editedPiece(Category::Outfit)->layer(Channel::Texture);
    auto& p1=*textureLayer.strokes().back().patch;
    CHECK(p1.image->pixels()==expectedCrop->image->pixels()&&p1.x==expectedCrop->x&&p1.y==expectedCrop->y);
    selectionEditor.setCategory(Category::Body);
    selectionEditor.setChannel(Channel::Drawing);
    CHECK(!selectionEditor.selection()&&selectionEditor.hasClipboard()&&selectionEditor.pasteClipboard());
    auto& bodyLayer=selectionEditor.engine().editedPiece(Category::Body)->layer(Channel::Drawing);
    CHECK(bodyLayer.strokes().back().patch->image==p1.image&&selectedLayer.raster().pixels()==rasterBeforeCopy);
    auto bodyRaster=bodyLayer.raster().pixels();
    CHECK(selectionEditor.undo()&&bodyLayer.raster().alphaBounds().empty()&&selectionEditor.redo()&&bodyLayer.raster().pixels()==bodyRaster);
    auto pastedFrame=selectionEditor.engine().render().pixels();
    auto clipboardPath=t.path/"clipboard.avatar";selectionEditor.save(clipboardPath);
    {std::ifstream in(clipboardPath);std::string line;int patchCount=0;bool v8=false;
     while(std::getline(in,line)){if(line=="format=avatar-native-8")v8=true;if(line.starts_with("patchImage."))++patchCount;}
     CHECK(v8&&patchCount==1);}
    EditorSession clipboardReload(t.path,size);clipboardReload.open(clipboardPath);
    CHECK(!clipboardReload.hasClipboard()&&clipboardReload.engine().render().pixels()==pastedFrame);
    const auto& r1=clipboardReload.engine().editedPiece(Category::Outfit)->layer(Channel::Texture);
    const auto& r2=clipboardReload.engine().editedPiece(Category::Body)->layer(Channel::Drawing);
    CHECK(r1.strokes().back().patch->image==r2.strokes().back().patch->image&&r2.raster().pixels()==bodyRaster);
    CHECK(loadPng(t.path/"assets"/modeDirectory(Mode::Portrait)/categoryDirectory(Category::Outfit)/"01.png").pixels()==Image(size,size,{255,255,0,255}).pixels());
    // Bad references fail transactionally; prior loaded project survives.
    auto corrupted=t.path/"bad-patch.avatar";
    {std::ifstream in(clipboardPath);std::ofstream out(corrupted);std::string line;bool changed=false;
     while(std::getline(in,line)){if(!changed){auto at=line.find("=patch,1,");if(at!=std::string::npos){line.replace(at,9,"=patch,999,");changed=true;}}out<<line<<'\n';}
     CHECK(changed);}
    bool badPatch=false;try{clipboardReload.open(corrupted);}catch(const std::runtime_error&){badPatch=true;}
    CHECK(badPatch&&clipboardReload.engine().render().pixels()==pastedFrame);
    auto encoded=encodePng(*p1.image);CHECK(decodePng(encoded).pixels()==p1.image->pixels());
    bool limited=false;try{decodePng(encoded,8192,1);}catch(const std::runtime_error&){limited=true;}CHECK(limited);
    // Soft selection and erasure persist alongside old patches and transforms.
    clipboardReload.setCategory(Category::Body);clipboardReload.setChannel(Channel::Drawing);
    CHECK(clipboardReload.selectCurrentAlpha()&&clipboardReload.selection()->hasCoverage()&&!clipboardReload.dirty());
    CHECK(clipboardReload.featherCurrentSelection(2)&&!clipboardReload.dirty());
    auto softMask=clipboardReload.selection();
    auto& cutLayer=clipboardReload.engine().editedPiece(Category::Body)->layer(Channel::Drawing);
    auto originalCut=cutLayer.raster().pixels();
    CHECK(clipboardReload.cutCurrentSelection()&&clipboardReload.hasClipboard()&&clipboardReload.dirty());
    CHECK(cutLayer.strokes().back().eraseSelection&&cutLayer.strokes().back().selection==softMask);
    auto cutRaster=cutLayer.raster().pixels();
    CHECK(cutRaster!=originalCut&&clipboardReload.undo()&&cutLayer.raster().pixels()==originalCut);
    CHECK(clipboardReload.redo()&&cutLayer.raster().pixels()==cutRaster);
    clipboardReload.setChannel(Channel::Light);
    CHECK(clipboardReload.pasteClipboard()&&clipboardReload.featherCurrentSelection(2));
    auto lightBounds=clipboardReload.clipboardBounds();
    int cx=(lightBounds.x0+lightBounds.x1)/2,cy=(lightBounds.y0+lightBounds.y1)/2;
    int screenX=geometryView.x0+2*cx,screenY=geometryView.y0+2*cy;
    clipboardReload.setPaintTool(PaintTool::Freehand);clipboardReload.brush().size=12;
    clipboardReload.brush().color={230,40,60,255};
    CHECK(clipboardReload.beginStroke(geometryView,screenX,screenY));clipboardReload.endStroke();
    clipboardReload.setPaintTool(PaintTool::Fill);clipboardReload.fillOptions().tolerance=255;
    clipboardReload.fillOptions().contiguous=false;clipboardReload.brush().color={70,100,220,255};
    CHECK(clipboardReload.fillAt(geometryView,screenX,screenY));
    CHECK(clipboardReload.transformCurrentSelection({2,0,0,1,1,TransformSampling::Bilinear}));
    CHECK(clipboardReload.deleteCurrentSelection());
    auto& lightLayer=clipboardReload.engine().editedPiece(Category::Body)->layer(Channel::Light);
    auto finalLight=lightLayer.raster().pixels();auto finalFrame=clipboardReload.engine().render().pixels();
    auto softFile=t.path/"soft-selection.avatar";clipboardReload.save(softFile);
    {std::ifstream in(softFile);std::string line;bool v9=false;int masks=0;
     while(std::getline(in,line)){if(line=="format=avatar-native-9")v9=true;if(line.starts_with("selectionCoverage."))++masks;}
     CHECK(v9&&masks>=2);}
    EditorSession softRestored(t.path,size);softRestored.open(softFile);
    CHECK(softRestored.engine().render().pixels()==finalFrame);
    auto& restoredLight=softRestored.engine().editedPiece(Category::Body)->layer(Channel::Light);
    CHECK(restoredLight.raster().pixels()==finalLight&&restoredLight.strokes().back().eraseSelection);
    CHECK(restoredLight.strokes()[1].selection->hasCoverage()&&restoredLight.strokes()[2].selection==restoredLight.strokes()[1].selection);
    auto badSoft=t.path/"bad-coverage.avatar";
    {std::ifstream in(softFile);std::ofstream out(badSoft);std::string line;bool changed=false;
     while(std::getline(in,line)){if(!changed&&line.starts_with("selectionCoverage.")){line=line.substr(0,line.find('=')+1)+"raw,00";changed=true;}out<<line<<'\n';}CHECK(changed);}
    bool badCoverage=false;try{softRestored.open(badSoft);}catch(const std::runtime_error&){badCoverage=true;}
    CHECK(badCoverage&&softRestored.engine().render().pixels()==finalFrame);
    selectionReload.setPaintTool(PaintTool::MagicWand);selectionReload.fillOptions().tolerance=0;
    CHECK(selectionReload.wandAt(geometryView,220,240)&&selectionReload.selection()&&!selectionReload.dirty());
    selectionReload.setChannel(Channel::Shadow);CHECK(selectionReload.selection());
    selectionReload.setCategory(Category::Body);CHECK(!selectionReload.selection());
    EditorSession e(t.path,size);CHECK(!e.dirty()&&e.canPaint()&&e.colorCount()==3);
    auto firstThumb=e.assetThumbnail(1);CHECK(firstThumb.width()==80&&e.thumbnailCacheEntries()==1);
    CHECK(e.assetThumbnail(1).pixels()==firstThumb.pixels()&&e.thumbnailCacheEntries()==1);
    e.setColor(0,{21,80,160,255});CHECK(e.engine().state().palette.outfit.primary==e.color(0)&&e.dirty());
    e.setCategory(Category::Eyes);CHECK(!e.canPaint()&&e.colorCount()==2);
    e.setColor(1,{90,70,230,255});CHECK(e.engine().state().eyes.heterochromia);
    CHECK(!e.beginStroke({0,0,100,100},50,50));
    e.setCategory(Category::Outfit);
    const auto& ids=eyeStyleIds();CHECK(ids.size()==38&&ids.front()==0&&ids.back()==38);
    CHECK(std::find(ids.begin(),ids.end(),7)==ids.end());
    e.selectEyeShape(1);e.setEyeStyle(EyeSide::Left,15);
    CHECK(e.category()==Category::Outfit&&e.engine().selected(Category::Eyes)==4);
    e.setEyeStyle(EyeSide::Right,38);e.setEyeColor(EyeSide::Right,{23,150,90,255});
    CHECK(e.eyeStyle(EyeSide::Left)==15&&e.eyeStyle(EyeSide::Right)==38&&e.engine().state().eyes.heterochromia);
    e.setHeterochromia(false);CHECK(!e.engine().state().eyes.heterochromia&&e.eyeStyle(EyeSide::Right)==38);
    e.setHeterochromia(true);CHECK(e.eyeColor(EyeSide::Right)==(Pixel{23,150,90,255}));
    e.engine().setRawPreview(true);e.setEyePupil(.65f);CHECK(!e.engine().state().rawPreview);
    e.engine().setRawPreview(true);e.setEyeShine(.2f);CHECK(!e.engine().state().rawPreview);
    CHECK(suggestedEyeColor(30)==Pixel(201,39,60,255)&&!suggestedEyeColor(29));
    CHECK(e.eyeThumbnail(EyeSide::Right,30).pixels()==irisPreview(*suggestedEyeColor(30),30,.65f,.2f,64).pixels());
    auto iris=e.eyeThumbnail(EyeSide::Right,38);
    CHECK(iris.width()==64&&iris.at(0,0).a==0&&iris.at(32,32).a==255);
    CHECK(e.eyeThumbnail(EyeSide::Left,15).pixels()!=iris.pixels());
    CHECK(e.assetThumbnail(Category::Eyes,4,64).width()==64&&e.category()==Category::Outfit);
    bool rejected=false;try{e.setEyeStyle(EyeSide::Left,39);}catch(const std::out_of_range&){rejected=true;}CHECK(rejected);
    rejected=false;try{e.setEyePupil(.9f);}catch(const std::invalid_argument&){rejected=true;}CHECK(rejected);
    auto outfit=e.color(0);e.resetEyes();CHECK(e.engine().state().eyes==EyeSettings{}&&e.color(0)==outfit);
    CHECK(e.engine().selected(Category::Eyes)==4&&e.eyeColor(EyeSide::Right)==Palette{}.irisRight);
    e.setEyeStyle(EyeSide::Right,28);e.setEyePupil(.75f);e.setEyeShine(.4f);
    e.usePreset("ink");e.brush().size=8;
    const auto ink=e.brush();auto sample=e.brushPreview();CHECK(sample.width()==240&&!sample.alphaBounds().empty());
    e.usePreset("chalk");e.brush().flow=.3f;CHECK(e.brushPreview().pixels()!=sample.pixels());
    e.toggleEraser();CHECK(e.brush().erase&&!e.brushPreview().alphaBounds().empty());
    e.toggleEraser();CHECK(!e.brush().erase&&e.brush().flow==.3f);
    e.resetBrush();CHECK(e.brush().flow==makeBrushPreset("chalk",e.brush().color).flow);
    e.usePreset("ink");CHECK(e.brush()==ink);
    CHECK(!e.canUndo()&&!e.canRedo()&&e.layerVisible()&&e.layerBlur()==0);
    CHECK(e.previewResolution(1000)==size);
    auto largeRoot=t.path/"large";
    auto largeDir=largeRoot/"assets"/modeDirectory(Mode::Portrait)/categoryDirectory(Category::Outfit);
    fs::create_directories(largeDir);savePng(largeDir/"01.png",Image(800,800,{255,255,0,255}));
    EditorSession large(largeRoot,800);
    CHECK(large.previewResolution(2000)==800);
    CHECK(large.beginStroke({0,0,800,800},400,400));
    CHECK(large.previewResolution(2000)==500&&large.previewResolution(320)==320&&large.previewResolution(2000,false)==800);
    large.cancelStroke();CHECK(large.previewResolution(2000)==800);
    Rect view{20,30,276,286};CHECK(!e.beginStroke(view,19,50));
    CHECK(e.beginStroke(view,148,158,.7f));
    std::array<CanvasSample,2> screenSamples{{{148,158,.7f},{999,-10,1}}};
    e.appendStroke(view,screenSamples);e.endStroke();
    auto* piece=e.engine().editedPiece(Category::Outfit);CHECK(piece!=nullptr);
    const auto& stroke=piece->layer(Channel::Drawing).strokes().front();
    CHECK(stroke.points[0].x==64&&stroke.points[0].y==64&&stroke.points[0].pressure==.7f);
    CHECK(stroke.points[1].x==128&&stroke.points[1].y==0);
    auto frame=e.engine().render();CHECK(e.canUndo()&&!e.canRedo());CHECK(e.undo()&&e.canRedo()&&e.redo());CHECK(e.engine().render().pixels()==frame.pixels());
    e.beginStroke(view,100,100);e.setChannel(Channel::Light);CHECK(!e.strokeActive());
    CHECK(e.layerBlend()==Blend::Screen);e.setLayerBlend(Blend::Add);CHECK(e.layerBlend()==Blend::Add);
    CHECK(e.layerOpacity()==1);e.setLayerOpacity(.3f);CHECK(e.layerOpacity()==.3f);
    auto png=t.path/"stamp.png";savePng(png,Image(8,8,{210,10,70,255}));e.stampImage(png);
    CHECK(e.brush().tip==BrushTip::ImageColor);CHECK(e.beginStroke(view,120,120));e.endStroke();
    auto stamp=e.brush();e.usePreset("ink");CHECK(e.hasImageBrush()&&e.brush()==ink);
    e.useImageBrush();CHECK(e.brush()==stamp);e.toggleEraser();e.toggleEraser();CHECK(e.brush()==stamp);
    e.stampImage(png,ImageBrushMode::AlphaMask);CHECK(e.brush().tip==BrushTip::ImageMask);
    e.stampImage(png,ImageBrushMode::LuminanceMask);CHECK(e.brush().tip==BrushTip::ImageMask);
    e.setLayerBlur(.22f);e.setLayerVisible(false);CHECK(!e.layerVisible()&&e.layerBlur()==.22f&&!e.beginStroke(view,120,120));
    e.setLayerVisible(true);CHECK(e.layerVisible());
    // Roundtrip preferences independently of the avatar and source PNG.
    e.brush().size=27;e.brush().rotation=45;e.brush().color={123,45,67,255};
    auto importedBrush=e.brush();
    e.toggleEraser();e.brush().size=17;
    auto preferences=t.path/"brushes.avbrush";
    e.saveBrushPreferences(preferences);e.saveBrushPreferences(preferences);
    fs::remove(png);
    EditorSession restored(t.path,size);restored.loadBrushPreferences(preferences);
    CHECK(!restored.dirty()&&restored.brush().erase&&restored.brush().size==17);
    EditorSession copied(t.path,size);copied.copyBrushPreferencesFrom(restored);
    copied.toggleEraser();CHECK(copied.brush()==importedBrush&&!copied.dirty());
    restored.toggleEraser();CHECK(restored.brush()==importedBrush);
    restored.resetBrush();CHECK(restored.brush().size==8&&restored.brush().color==importedBrush.color);
    restored.usePreset("ink");CHECK(restored.brush().size==8&&restored.brush().color==importedBrush.color);
    auto savedBrush=restored.brush();
    {std::ofstream broken(preferences);broken<<"format=invalid\n";}
    bad=false;try{restored.loadBrushPreferences(preferences);}catch(const std::runtime_error&){bad=true;}
    CHECK(bad&&restored.brush()==savedBrush&&!restored.dirty());
    auto path=t.path/"project.avatar";e.save(path);CHECK(!e.dirty());
    auto saved=e.engine().render();e.setMode(Mode::WholeBody);CHECK(e.dirty());
    e.open(path);CHECK(!e.dirty()&&e.engine().mode()==Mode::Portrait&&e.engine().render().pixels()==saved.pixels());
    CHECK(e.eyeStyle(EyeSide::Right)==28&&e.engine().state().eyes.heterochromia&&e.engine().state().eyes.pupil==.75f);
    CHECK(e.layerOpacity()==.3f&&e.layerBlend()==Blend::Add&&e.layerBlur()==.22f&&e.layerVisible());e.select(0);CHECK(!e.canPaint());
    // Guide coordinates, stabilization, and a symmetric stroke roundtrip.
    EditorSession assisted(t.path,size),batchAssist(t.path,size);
    Rect nativeView{0,0,size,size};
    DrawingAssist assist;assist.guide=GuideMode::Grid;assist.gridSpacing=16;
    assisted.setDrawingAssist(assist);assisted.setPaintTool(PaintTool::Line);
    CHECK(assisted.beginStroke(nativeView,13,21));assisted.appendStroke(nativeView,71,39);
    auto gridPath=assisted.shapePreview();CHECK(gridPath.front().x==16&&gridPath.front().y==16&&gridPath.back().x==64&&gridPath.back().y==32);
    assisted.cancelStroke();CHECK(!assisted.dirty());
    assist.guide=GuideMode::Horizontal;assisted.setDrawingAssist(assist);
    CHECK(assisted.beginStroke(nativeView,10,20));assisted.appendStroke(nativeView,60,60);
    CHECK(assisted.shapePreview().back().y==20);assisted.cancelStroke();
    assist.guide=GuideMode::Diagonal45;assisted.setDrawingAssist(assist);
    CHECK(assisted.beginStroke(nativeView,10,20));assisted.appendStroke(nativeView,60,60);
    auto diagonal=assisted.shapePreview().back();CHECK(diagonal.x-10==diagonal.y-20);assisted.cancelStroke();
    assist.guide=GuideMode::None;assist.stabilization=70;assist.verticalSymmetry=true;assist.horizontalSymmetry=true;
    assisted.setPaintTool(PaintTool::Freehand);assisted.setDrawingAssist(assist);batchAssist.setDrawingAssist(assist);
    CHECK(assisted.beginStroke(nativeView,15,15)&&batchAssist.beginStroke(nativeView,15,15));
    std::array<CanvasSample,3> assistedSamples{{{20,20,.6f},{25,34,.8f},{35,42,1}}};
    for(auto q:assistedSamples)assisted.appendStroke(nativeView,q.x,q.y,q.pressure);
    batchAssist.appendStroke(nativeView,assistedSamples);assisted.endStroke();batchAssist.endStroke();
    auto& assistedLayer=assisted.engine().editedPiece(Category::Outfit)->layer(Channel::Drawing);
    const auto& batchLayer=batchAssist.engine().editedPiece(Category::Outfit)->layer(Channel::Drawing);
    const auto& assistedStroke=assistedLayer.strokes().front();
    CHECK(assistedStroke.symmetry&&assistedStroke.points.size()==5&&assistedStroke.points.back().x==35&&assistedStroke.points[1].x<20);
    CHECK(assistedLayer.raster().pixels()==batchLayer.raster().pixels());
    // Format selection must not downgrade when a later ordinary stroke exists.
    assist.verticalSymmetry=assist.horizontalSymmetry=false;assist.stabilization=0;assisted.setDrawingAssist(assist);
    CHECK(assisted.beginStroke(nativeView,5,5));assisted.endStroke();
    auto assistFile=t.path/"assist.avatar";assisted.save(assistFile);
    {std::ifstream in(assistFile);std::string line;bool v10=false;while(std::getline(in,line))if(line=="format=avatar-native-10")v10=true;CHECK(v10);}
    EditorSession assistReload(t.path,size);assistReload.open(assistFile);
    auto& reloadedAssist=assistReload.engine().editedPiece(Category::Outfit)->layer(Channel::Drawing);
    CHECK(reloadedAssist.raster().pixels()==assistedLayer.raster().pixels()&&reloadedAssist.strokes().front().symmetry->axisX==64);
    // Surface drag commits one operation; PNG pattern is embedded independently of the source file.
    EditorSession surfaces(t.path,size);surfaces.setPaintTool(PaintTool::Surface);
    SurfaceStyle gradient;gradient.first={200,20,40,255};gradient.second={20,20,80,0};
    surfaces.setSurfaceStyle(gradient);
    CHECK(surfaces.beginStroke(nativeView,10,10));surfaces.appendStroke(nativeView,40,50);
    CHECK(surfaces.shapePreview().size()==2&&!surfaces.dirty());surfaces.cancelStroke();
    CHECK(!surfaces.dirty()&&surfaces.engine().editedPiece(Category::Outfit)==nullptr);
    CHECK(surfaces.beginStroke(nativeView,10,10));surfaces.endStroke();CHECK(!surfaces.dirty());
    surfaces.setChannel(Channel::Shadow);
    CHECK(surfaces.beginStroke(nativeView,10,10));surfaces.appendStroke(nativeView,40,50);surfaces.endStroke();
    auto& shadow=surfaces.engine().editedPiece(Category::Outfit)->layer(Channel::Shadow);
    CHECK(shadow.strokes().size()==1&&shadow.strokes().front().surface&&surfaces.dirty());
    auto surfacePixels=shadow.raster().pixels();
    CHECK(surfaces.undo()&&surfaces.redo()&&shadow.raster().pixels()==surfacePixels);
    auto tileFile=t.path/"pattern.png";Image patternTile(4,4,{50,60,80,255});patternTile.at(1,1)={200,130,20,100};
    savePng(tileFile,patternTile);surfaces.importSurfaceImage(tileFile);fs::remove(tileFile);
    surfaces.setChannel(Channel::Texture);surfaces.selectAll();CHECK(surfaces.featherCurrentSelection(2));
    CHECK(surfaces.beginStroke(nativeView,20,20));surfaces.appendStroke(nativeView,38,27);surfaces.endStroke();
    const auto& patterned=surfaces.engine().editedPiece(Category::Outfit)->layer(Channel::Texture);
    CHECK(patterned.strokes().front().surface->style.image.get()&&patterned.strokes().front().selection->hasCoverage());
    auto patternedPixels=patterned.raster().pixels();
    auto surfaceFile=t.path/"surfaces.avatar";surfaces.save(surfaceFile);
    {std::ifstream in(surfaceFile);std::string line;bool v11=false;int imageCount=0;
     while(std::getline(in,line)){if(line=="format=avatar-native-11")v11=true;if(line.starts_with("brushImage."))++imageCount;}CHECK(v11&&imageCount==1);}
    EditorSession surfaceReload(t.path,size);surfaceReload.open(surfaceFile);
    const auto* surfacePiece=surfaceReload.engine().editedPiece(Category::Outfit);
    CHECK(surfacePiece->layer(Channel::Shadow).raster().pixels()==surfacePixels);
    CHECK(surfacePiece->layer(Channel::Texture).raster().pixels()==patternedPixels);
    CHECK(surfaceReload.engine().render().pixels()==surfaces.engine().render().pixels());
    // Preview is transient: no edited piece, dirty flag or cached draft pixels survive cancellation.
    EditorSession materialEditor(t.path,size);materialEditor.engine().select(Category::Eyes,0);
    materialEditor.setPaintTool(PaintTool::Surface);materialEditor.setSurfaceStyle(gradient);
    auto cleanMaterial=materialEditor.engine().renderPreview(64);
    CHECK(materialEditor.beginStroke(nativeView,10,10));materialEditor.appendStroke(nativeView,55,45);
    auto draftMaterial=materialEditor.renderSurfacePreview(64);
    CHECK(draftMaterial.pixels()!=cleanMaterial.pixels()&&!materialEditor.dirty());
    CHECK(materialEditor.engine().editedPiece(Category::Outfit)==nullptr);
    CHECK(materialEditor.engine().renderPreview(64).pixels()==cleanMaterial.pixels());
    materialEditor.cancelStroke();CHECK(!materialEditor.pendingSurface()&&materialEditor.engine().renderPreview(64).pixels()==cleanMaterial.pixels());
    CHECK(materialEditor.beginStroke(nativeView,10,10));materialEditor.appendStroke(nativeView,55,45);materialEditor.endStroke();
    CHECK(materialEditor.engine().renderPreview(64).pixels()==draftMaterial.pixels());
    auto editFile=t.path/"edit-material.avatar";materialEditor.save(editFile);
    CHECK(materialEditor.beginSurfaceEdit()&&materialEditor.editingSurface()&&!materialEditor.dirty());
    auto editedStyle=materialEditor.surfaceStyle();editedStyle.mode=SurfaceMode::Stripes;
    editedStyle.second={30,200,40,255};materialEditor.setSurfaceStyle(editedStyle);
    CHECK(materialEditor.beginStroke(nativeView,20,12));materialEditor.appendStroke(nativeView,35,20);materialEditor.endStroke();
    auto editPreview=materialEditor.renderSurfacePreview(64);
    CHECK(editPreview.pixels()!=draftMaterial.pixels()&&!materialEditor.dirty());
    CHECK(materialEditor.engine().renderPreview(64).pixels()==draftMaterial.pixels());
    materialEditor.cancelSurfaceEdit();CHECK(!materialEditor.editingSurface()&&materialEditor.engine().renderPreview(64).pixels()==draftMaterial.pixels());
    CHECK(materialEditor.beginSurfaceEdit());materialEditor.setSurfaceStyle(editedStyle);
    CHECK(materialEditor.beginStroke(nativeView,20,12));materialEditor.appendStroke(nativeView,35,20);materialEditor.endStroke();
    CHECK(materialEditor.applySurfaceEdit()&&materialEditor.dirty()&&!materialEditor.editingSurface());
    CHECK(materialEditor.engine().renderPreview(64).pixels()==editPreview.pixels());
    CHECK(materialEditor.engine().editedPiece(Category::Outfit)->layer(Channel::Drawing).strokes().size()==1);
    CHECK(materialEditor.undo()&&materialEditor.engine().renderPreview(64).pixels()==cleanMaterial.pixels());
    CHECK(materialEditor.redo()&&materialEditor.engine().renderPreview(64).pixels()==editPreview.pixels());
    materialEditor.save(editFile);
    EditorSession editedReload(t.path,size);editedReload.open(editFile);
    CHECK(editedReload.engine().renderPreview(64).pixels()==editPreview.pixels()&&editedReload.canEditLastSurface());
    CHECK(editedReload.beginSurfaceEdit());editedReload.setChannel(Channel::Light);CHECK(!editedReload.editingSurface());
    EditorSession empty(t.path/"empty",size);CHECK(!empty.canPaint());
    std::cout<<"Native editor controller: fill, geometric tools, eyedropper, batched input and project persistence passed\n";
}
