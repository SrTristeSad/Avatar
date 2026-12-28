#include "avatar/character.hpp"
#include <iostream>
#include <limits>
#include <set>
#include <stdexcept>

using namespace avatar;
#define CHECK(x) do{if(!(x))throw std::runtime_error("check failed: " #x);}while(0)
namespace {
constexpr Pixel yellow{255,255,0,255},white{255,255,255,255},black{0,0,0,255},red{255,0,0,255},cyan{0,255,255,255};
std::uint64_t hash(const Image& image){
    std::uint64_t value=1469598103934665603ull;
    for(auto p:image.pixels())for(auto c:{p.r,p.g,p.b,p.a})value=(value^c)*1099511628211ull;
    return value;
}
}
int main(){
    Palette palette;
    palette.outfit.primary={200,150,100,255};
    constexpr int size=128;
    Image cloth(size,size);
    for(int y=20;y<100;++y)for(int x=20;x<100;++x)cloth.at(x,y)=yellow;
    cloth.at(40,40)=red;cloth.at(41,40)={149,149,149,255};cloth.at(42,40)=black;
    cloth.at(43,40)={255,255,0,99};
    const auto base=recolor(cloth,Mode::WholeBody,Category::Outfit,1,palette).image;
    VisualContext v;
    auto neutral=recolor(cloth,Mode::WholeBody,Category::Outfit,1,palette,&v).image;
    CHECK(neutral.pixels()==base.pixels());
    v.effects.warmth=1;
    auto warm=recolor(cloth,Mode::WholeBody,Category::Outfit,1,palette,&v).image;
    CHECK(warm.at(50,50).b<base.at(50,50).b);
    CHECK(warm.at(40,40)==red);
    CHECK(warm.at(41,40)==cloth.at(41,40));
    CHECK(warm.at(42,40)==black);
    CHECK(warm.at(43,40).a==99);
    CHECK(warm.at(0,0).a==0);
    v.effectsEnabled=false;
    CHECK(recolor(cloth,Mode::WholeBody,Category::Outfit,1,palette,&v).image.pixels()==base.pixels());
    v=VisualContext{};
    v.effects.strength=1;v.effects.cel=1;v.effects.angle=0;v.effects.volume=1;
    auto shaded=recolor(cloth,Mode::WholeBody,Category::Outfit,1,palette,&v).image;
    CHECK(shaded.at(20,70).b<base.at(20,70).b);
    CHECK(shaded.at(60,70)==base.at(60,70));
    v.finish.shadow=0;
    CHECK(recolor(cloth,Mode::WholeBody,Category::Outfit,1,palette,&v).image.pixels()==base.pixels());
    v=VisualContext{};
    v.effects.gloss=1;v.effects.angle=0;v.effects.volume=1;
    auto rim=recolor(cloth,Mode::Portrait,Category::Outfit,1,palette,&v).image;
    const auto portraitBase=recolor(cloth,Mode::Portrait,Category::Outfit,1,palette).image;
    CHECK(rim.at(99,70).b>portraitBase.at(99,70).b);
    v=VisualContext{};
    v.effects.lineMode=1;palette.lineColor={200,50,80,255};
    auto lines=recolor(cloth,Mode::WholeBody,Category::Outfit,1,palette,&v).image;
    CHECK(lines.at(42,40)==palette.lineColor);
    CHECK(lines.at(40,40)==red);
    CHECK(lines.at(41,40)==cloth.at(41,40));
    v.finish.line=0;
    CHECK(recolor(cloth,Mode::WholeBody,Category::Outfit,1,palette,&v).image.pixels()==base.pixels());
    v=VisualContext{};v.finish.textureAmount=1;
    std::set<std::uint64_t> textures;
    for(int style=1;style<=6;++style){
        v.finish.textureStyle=style;
        auto textured=recolor(cloth,Mode::WholeBody,Category::Outfit,1,palette,&v).image;
        CHECK(textured.at(40,40)==red);
        CHECK(textured.at(41,40)==cloth.at(41,40));
        CHECK(textured.at(43,40).a==99);
        CHECK(textured.pixels()!=base.pixels());
        textures.insert(hash(textured));
    }
    CHECK(textures.size()==6);
    Image body(size,size,white),caster(size,size);
    for(int y=30;y<90;++y)for(int x=60;x<80;++x)caster.at(x,y)=white;
    const auto bodyBase=recolor(body,Mode::Portrait,Category::Body,1,palette).image;
    v=VisualContext{};v.effects.castStrength=1;v.effects.angle=0;v.effects.volume=1;v.hairCaster=&caster;
    auto cast=recolor(body,Mode::Portrait,Category::Body,1,palette,&v).image;
    CHECK(cast.at(58,50).r<bodyBase.at(58,50).r);
    CHECK(cast.at(50,50)==bodyBase.at(50,50));
    CHECK(cast.at(65,50)==bodyBase.at(65,50));
    v=VisualContext{};v.effects.strength=1;v.effects.angle=0;v.effects.volume=1;
    auto face=recolor(body,Mode::Portrait,Category::Body,1,palette,&v).image;
    CHECK(face.at(0,40)==bodyBase.at(0,40)); // no jaw/face silhouette band
    CHECK(face.at(0,100).r<bodyBase.at(0,100).r);
    v=VisualContext{};v.effects.blush=1;
    auto blush=recolor(body,Mode::Portrait,Category::Body,1,palette,&v).image;
    CHECK(blush.at(57,60).g<bodyBase.at(57,60).g);
    // Verify all 39 compatible IDs (38 gallery entries + legacy heart).
    std::set<std::uint64_t> irises;
    for(int style=0;style<=38;++style){
        auto preview=irisPreview(palette.iris,style,.48f,.85f,64);
        CHECK(preview.at(0,0).a==0);
        CHECK(preview.at(32,32).a==255);
        irises.insert(hash(preview));
    }
    CHECK(irises.size()==39);
    CHECK(hash(irisPreview(palette.iris,2,.2f,.85f,64))!=hash(irisPreview(palette.iris,2,.7f,.85f,64)));
    CHECK(hash(irisPreview(palette.iris,2,.48f,0,64))!=hash(irisPreview(palette.iris,2,.48f,1,64)));
    Image eyes(200,200);
    eyes.at(88,85)=cyan;eyes.at(120,85)=cyan;
    v=VisualContext{};v.eyes.style=0;v.eyes.rightStyle=0;v.eyes.heterochromia=true;
    palette.iris={30,120,170,255};palette.irisRight={170,50,90,255};
    auto hetero=recolor(eyes,Mode::Portrait,Category::Eyes,4,palette,&v).image;
    CHECK(hetero.at(88,85)==palette.iris);
    CHECK(hetero.at(120,85)==palette.irisRight);
    v.effectsEnabled=false;
    CHECK(recolor(eyes,Mode::Portrait,Category::Eyes,4,palette,&v).image.pixels()==hetero.pixels());
    v.eyes.rightStyle=2;
    CHECK(recolor(eyes,Mode::Portrait,Category::Eyes,4,palette,&v).image.at(120,85)!=palette.irisRight);
    Image f1(1000,1000,white),f2=f1,f3=f1;
    Effects freckles;freckles.freckles=40;
    applyFreckles(f1,Mode::Portrait,palette,freckles);
    applyFreckles(f2,Mode::Portrait,palette,freckles);
    CHECK(f1.pixels()==f2.pixels());
    CHECK(f1.pixels()!=f3.pixels());
    freckles.seed++;
    applyFreckles(f3,Mode::Portrait,palette,freckles);
    CHECK(f1.pixels()!=f3.pixels());
    bool rejected=false;
    try{v.effects.strength=std::numeric_limits<float>::quiet_NaN();(void)recolor(cloth,Mode::WholeBody,Category::Outfit,1,palette,&v);}
    catch(const std::invalid_argument&){rejected=true;}
    CHECK(rejected);
    std::cout<<"Avatar 2D effects and 39 iris IDs tests passed\n";
}
