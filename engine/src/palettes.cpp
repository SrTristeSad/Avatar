#include "avatar/character.hpp"
#include <algorithm>
#include <cmath>

namespace avatar {
namespace {
struct Theme {const char* name;std::uint32_t main,comp,accent,dark,fantasy;};
constexpr Theme themes[]={
    {"Clássico",0x364B63,0xA9BEC9,0xE1D6C3,0x25313E,0x547488},
    {"Marinho",0x263D60,0x8DA9BD,0xD8B668,0x202B3E,0x556E9A},
    {"Terra",0x8E5139,0xCBA67C,0xEAE0C8,0x493A32,0x835D3F},
    {"Bosque",0x435F49,0xAAB495,0xDDBF93,0x343E39,0x66806C},
    {"Outono",0xA45842,0xCF9D61,0xE9D5B1,0x594044,0x906548},
    {"Lavanda",0xA397C4,0xD6B9D2,0xEEE4E8,0x554969,0x8072A8},
    {"Rosé",0xA65F76,0xE6BBC1,0xF4E5DB,0x56434C,0xAD718A},
    {"Sorvete",0x8FBDB1,0xD8CACB,0xF3E1B5,0x527B75,0x58978D},
    {"Céu",0x7298BD,0xB9CFE1,0xF4E6D0,0x3F5672,0x638BA8},
    {"Vinho",0x74384D,0xBC8A98,0xE6C9AE,0x3F2935,0x986173},
    {"Café",0x695247,0xBCA28D,0xF0E3CF,0x41342E,0x976D50},
    {"Grafite",0x43464C,0xA3A6AD,0xE6D9BC,0x292A30,0x746B88},
    {"Dourado",0xB88842,0xDAC6A3,0xF7E9D1,0x65533D,0xC29456},
    {"Oceano",0x36747E,0x8EBFC3,0xE4D8BE,0x2A4854,0x488994},
    {"Jardim",0x826D95,0xB7C3A1,0xE9DCC3,0x4D455B,0x8976A0},
    {"Pop",0xB45A55,0xE8AC87,0xFAE3B3,0x53495B,0xBA7373}
};
constexpr std::uint32_t skin[6][3]={
 {0xFBE5D5,0xF3D3BD,0xF2C6A8},{0xE8BC99,0xDCAE8C,0xD69E78},
 {0xC58F69,0xB77D58,0xAD7656},{0x99603F,0x8D573E,0x805039},
 {0x75442F,0x693C2E,0x593529},{0x4C2C24,0x40251E,0x35211C}
};
constexpr std::uint32_t warm[]={0x211C1B,0x4B3228,0x68452F,0x865536,0xA86B42,0xA34F32,0xC49B65,0xE0C394};
constexpr std::uint32_t cool[]={0x211C1B,0x302522,0x4B3228,0x68452F,0xA88E71,0xD7CFC2,0x777476};
constexpr std::uint32_t neutral[]={0x211C1B,0x302522,0x4B3228,0x68452F,0x865536,0xC49B65,0xD7CFC2};
constexpr std::uint32_t naturalEyes[]={0x3D2C24,0x5F4632,0x93693B,0x677950,0x4F7C83,0x6E88A6,0x62666F,0x887665};
constexpr int temperature[]={0,1,2,0,2,1,1,1,1,0,2,0,2,1,0,2};
Pixel rgb(std::uint32_t c){return {static_cast<std::uint8_t>(c>>16),static_cast<std::uint8_t>(c>>8),static_cast<std::uint8_t>(c),255};}
int random(std::mt19937& rng,int n){return std::uniform_int_distribution<int>(0,n-1)(rng);}
template<std::size_t N> std::uint32_t pick(std::mt19937& rng,const std::uint32_t(&a)[N]){return a[random(rng,static_cast<int>(N))];}
}
std::span<const Pixel> skinTones()noexcept{
    static const auto colors=[](){std::array<Pixel,18> a{};std::size_t i=0;
        for(auto& row:skin)for(auto c:row)a[i++]=rgb(c);
        return a;
    }();
    return colors;
}
void CharacterEngine::seedRandom(std::uint32_t seed){rng_.seed(seed);bags_={};}
std::string CharacterEngine::randomColors(){
    auto& bag=bags_[mode_==Mode::Portrait?0:1];
    int i=random(rng_,static_cast<int>(std::size(themes)));
    if(i==bag.theme)i=(i+1)%static_cast<int>(std::size(themes));
    bag.theme=i;
    const auto& t=themes[i];
    auto a=t.main,b=t.comp;
    if(random(rng_,2))std::swap(a,b);
    auto hair=random(rng_,4)==0?t.fantasy:temperature[i]==1?pick(rng_,cool):temperature[i]==2?pick(rng_,warm):pick(rng_,neutral);
    auto eye=[&](){return rgb(random(rng_,3)==0?t.fantasy:pick(rng_,naturalEyes));};
    auto& p=palette();
    p.hair=rgb(hair);
    auto dark=[](std::uint8_t n){return static_cast<std::uint8_t>(std::lround(n*.72f));};
    p.brow={dark(p.hair.r),dark(p.hair.g),dark(p.hair.b),255};
    p.iris=eye();p.irisRight=eye();
    p.outfit=p.upper={rgb(a),rgb(b),rgb(t.accent)};
    p.lower={rgb(t.dark),rgb(b),rgb(t.accent)};
    p.shoe={rgb(t.dark),rgb(a),rgb(t.accent)};
    p.shoeDetail=rgb(b);p.hairExtra=rgb(b);
    p.hairExtra2=p.accessory=rgb(t.accent);p.clothWhite=rgb(0xF5F2EB);
    current().rawPreview=false;
    return t.name;
}
PaletteDraw CharacterEngine::randomize(){
    auto before=current();
    auto& bag=bags_[mode_==Mode::Portrait?0:1];
    auto savedBag=bag;
    if(bag.remaining.empty()){
        bag.remaining={0,1,2,3,4,5};
        std::shuffle(bag.remaining.begin(),bag.remaining.end(),rng_);
        if(bag.remaining.back()==bag.last)std::swap(bag.remaining.front(),bag.remaining.back());
    }
    auto group=bag.remaining.back();bag.remaining.pop_back();bag.last=group;
    palette().skin=rgb(pick(rng_,skin[group]));
    auto& selected=current().selected;
    for(int i=1;i<=static_cast<int>(categoryCount);++i){
        auto n=catalog_.list(mode_,static_cast<Category>(i)).size();
        selected[i-1]=n?random(rng_,static_cast<int>(n))+1:0;
    }
    auto exclusive=[&](Category complete,Category a,Category b){
        auto& c=selected[static_cast<int>(complete)-1];
        auto& x=selected[static_cast<int>(a)-1];auto& y=selected[static_cast<int>(b)-1];
        if(c&&(x||y)){if(random(rng_,2))c=0;else x=y=0;}
    };
    exclusive(Category::CompleteHair,Category::BackHair,Category::FrontHair);
    exclusive(Category::Outfit,Category::Upper,Category::Lower);
    try{validateSelection(mode_,current());}
    catch(...){current()=before;bag=std::move(savedBag);prune();throw;}
    prune();
    return {randomColors(),group+1};
}
}

