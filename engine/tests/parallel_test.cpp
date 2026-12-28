#include "avatar/character.hpp"
#include "../src/parallel_rows.hpp"
#include <iostream>
#include <stdexcept>
using namespace avatar;
#define CHECK(x) do{if(!(x))throw std::runtime_error("check failed: " #x);}while(0)
int main(){
    constexpr int w=640,h=512;
    Image source(w,h),caster(w,h);
    const Pixel colors[]={{255,255,255,255},{255,255,0,255},{255,0,255,255},{0,255,255,255},
        {255,0,0,255},{149,149,149,255},{46,0,6,255},{95,67,107,190},{40,50,60,0}};
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        source.at(x,y)=colors[((x/13)+(y/17)*3)%9];
        if((x+y)%11==0)source.at(x,y).a=102;
        if(x>150&&x<310&&y<230)caster.at(x,y)={255,0,0,255};
    }
    Palette p;VisualContext v;v.hairCaster=&caster;v.garmentCaster=&caster;v.upperCaster=&caster;
    v.effects.strength=.73f;v.effects.cel=.29f;v.effects.gloss=.54f;v.effects.castStrength=.65f;
    v.effects.warmth=-.2f;v.effects.blush=.4f;v.effects.angle=37;v.effects.lineMode=2;
    v.effects.lineEyes=true;v.effects.lineMouth=true;v.finish.textureStyle=3;v.finish.textureAmount=.68f;
    v.eyes.style=25;v.eyes.rightStyle=17;v.eyes.heterochromia=true;
    for(auto mode:{Mode::Portrait,Mode::WholeBody})for(auto c:{Category::Body,Category::Outfit,Category::FrontHair,Category::Eyes}){
        auto serial=recolor(source,mode,c,1,p,&v,1);
        auto parallel=recolor(source,mode,c,1,p,&v,4);
        CHECK(serial.image.pixels()==parallel.image.pixels());
        CHECK(serial.editableMask==parallel.editableMask);
        Rect r{9,11,w-7,h-5};
        auto crop=recolorRegion(source,r,mode,c,1,p,&v,8);
        for(int y=0;y<crop.height();++y)for(int x=0;x<crop.width();++x)
            CHECK(crop.at(x,y)==serial.image.at(x+r.x0,y+r.y0));
    }
    auto serialMask=recolor(source,Mode::Portrait,Category::Outfit,1,p,nullptr,1);
    auto parallelMask=recolor(source,Mode::Portrait,Category::Outfit,1,p,nullptr,0);
    CHECK(serialMask.image.pixels()==parallelMask.image.pixels());
    CHECK(serialMask.editableMask==parallelMask.editableMask);
    // Verify the scheduler covers each row exactly once and propagates failures.
    std::vector<int> hits(h);
    detail::parallelRows(0,h,w,4,[&](int a,int b){for(int y=a;y<b;++y)++hits[y];});
    for(auto count:hits)CHECK(count==1);
    bool rejected=false;
    try{detail::parallelRows(0,h,w,4,[](int a,int b){if(a<=32&&b>32)throw std::runtime_error("worker test");});}
    catch(const std::runtime_error&){rejected=true;}
    CHECK(rejected);
    rejected=false;
    try{recolor(source,Mode::Portrait,Category::Body,1,p,&v,9);}
    catch(const std::invalid_argument&){rejected=true;}
    CHECK(rejected);
    std::cout<<"Parallel rows, exact material masks, effects, region and exception tests passed\n";
}
