#include "visual_math.hpp"

namespace avatar::visual {
using std::sin; using std::cos; using std::pow; using std::sqrt; using std::exp; using std::atan2; using std::floor;
// Ported from Avatar Studio 1.6 shaders/paint.glsl.
float disk(vec2 p,vec2 center,vec2 radius){return 1.0-smoothstep(.85,1.0,length((p-center)/radius));}
vec3 irisPattern(vec2 p,vec3 base,int style,float eyePupil,float eyeShine){
 if(style<.5)return base;
 float r=length(p); float ang=atan2(p.y,p.x);
 vec3 q=mix(base*.38,mix(base,vec3(1),.48),smoothstep(-.85,.9,p.y));
 if(style<1.5)q=mix(base*.65,base,smoothstep(-.8,.7,p.y));
 if(abs(style-3.0)<.5 || abs(style-6.0)<.5){float rays=pow(.5+.5*sin(ang*27.0+sin(ang*13.0)*2.0),5.0);q=mix(q,vec3(1),rays*smoothstep(.28,.6,r)*(1.0-smoothstep(.83,1.0,r))*.36);}
 q=mix(q,base*.22,smoothstep(.83,1.02,r)*.8);
 vec2 pr=vec2(eyePupil*.62,eyePupil*1.18);if(abs(style-5.0)<.5)pr.x*=.28;
 float pupil=disk(p,vec2(0,-.08),pr);q=mix(q,base*.09,pupil);
 if(abs(style-4.0)<.5){vec2 a=abs(p-vec2(0,-.08));float star=1.0-smoothstep(.08,.11,min(a.x,a.y)+max(a.x,a.y)*.23);q=mix(q,mix(base,vec3(1),.8),star*(1.0-smoothstep(.4,.55,length(a))));}
 if(abs(style-7.0)<.5){vec2 h=(p-vec2(0,-.05))*2.6;h.y=-h.y;float f=(dot(h,h)-1.0)*(dot(h,h)-1.0)*(dot(h,h)-1.0)-h.x*h.x*h.y*h.y*h.y;q=mix(q,mix(base,vec3(1),.75),1.0-smoothstep(-.04,.04,f));}
 float shine=max(disk(p,vec2(-.33,-.45),vec2(.23,.18)),disk(p,vec2(.37,.53),vec2(.10,.12)));
 if(abs(style-6.0)<.5)shine=max(shine,max(disk(p,vec2(-.45,.48),vec2(.08)),disk(p,vec2(.45,-.24),vec2(.07))));
 // Original supernatural designs, independent of any existing anime character.
 if(style>21.5){
  float legacyStyle=style-8.0;
 if(legacyStyle>=13.5 && legacyStyle<21.5){
 float rays=pow(.5+.5*cos(ang*32.0+r*4.0),4.0); float rim=smoothstep(.82,.98,r);
 q=mix(base*.25,mix(base,vec3(1),.55),smoothstep(-.7,.85,p.y));
 if(legacyStyle<14.5 || abs(legacyStyle-16.0)<.5 || abs(legacyStyle-18.0)<.5)q=mix(q,vec3(1),rays*smoothstep(.3,.6,r)*.48);
 if(abs(legacyStyle-17.0)<.5){q=base*.32;shine*=.2;}
 if(abs(legacyStyle-19.0)<.5)q=mix(base*.4,base,step(0.0,p.y));
 if(abs(legacyStyle-20.0)<.5)pupil=disk(p,vec2(0),vec2(.09,.7));
 if(abs(legacyStyle-21.0)<.5)pupil=disk(p,vec2(0),vec2(.48,.65));
 q=mix(q,base*.12,max(pupil,rim*.75));
 if(abs(legacyStyle-18.0)<.5){vec2 v=abs(p);q=mix(q,vec3(1),1.0-smoothstep(.04,.08,min(v.x,v.y)+max(v.x,v.y)*.22));}
 if(legacyStyle<14.5 || abs(legacyStyle-21.0)<.5)shine=max(shine,disk(p,vec2(-.32,-.42),vec2(.31,.25)));
 }
 if(legacyStyle>=21.5){
 vec3 ink=base*.08; q=base; float ring=1.0-smoothstep(.025,.055,abs(r-.62));float mark=0.0;
 if(legacyStyle<22.5){mark=max(ring,disk(p,vec2(0),vec2(.17)));for(int j=0;j<3;j++){float a=static_cast<float>(j)*2.0944-1.57;vec2 v=vec2(cos(a),sin(a));mark=max(mark,disk(p,v*.62,vec2(.14)));mark=max(mark,disk(p,v*.68+vec2(-v.y,v.x)*.11,vec2(.08)));}}
 else if(legacyStyle<24.5){float blades=1.0-smoothstep(.16,.29,abs(sin(ang*1.5+r*2.4)));mark=max(disk(p,vec2(0),vec2(.22)),blades*smoothstep(.15,.35,r));if(legacyStyle>23.5)mark=max(mark,ring);}
 else if(legacyStyle<25.5){mark=1.0-smoothstep(.08,.20,abs(sin(r*15.7)));}
 else if(legacyStyle<26.5){q=mix(base,vec3(1),.78);mark=ring*.15;ink=base;}
 else if(legacyStyle<27.5){q=mix(base,vec3(1),.45+.35*cos(ang*12.0));mark=ring*.4;}
 else if(legacyStyle<28.5){mark=disk(p,vec2(0),vec2(.65,.13));}
 else if(legacyStyle<29.5){mark=disk(p,vec2(0),vec2(.12,.72));}
 else {mark=max(disk(p,vec2(0),vec2(.65,.12)),disk(p,vec2(0),vec2(.12,.65)));}
 q=mix(q,ink,max(mark,smoothstep(.88,1.0,r)*.8));shine*=.35;
 }

 }else if(style>13.5){
  vec3 ink=base*.12; vec3 glow=mix(base,vec3(1),.73);
  float rim=1.0-smoothstep(.025,.05,abs(r-.86));
  q=mix(q,ink,rim*.85);
  if(style<14.5){ // Eclipse: a luminous asymmetric crescent
   float crescent=disk(p,vec2(0),vec2(.76))*(1.0-disk(p,vec2(.27,-.12),vec2(.68)));
   q=mix(base*.28,glow,crescent*.92);
  }else if(style<15.5){ // Vortex: three flowing energy ribbons
   float wave=pow(.5+.5*cos(ang*3.0-r*13.0),8.0);
   q=mix(base*.28,glow,wave*smoothstep(.23,.42,r)*(1.0-smoothstep(.83,.99,r)));
  }else if(style<16.5){ // Astral seal: four angular marks and an outer orbit
   float sector=abs(sin(ang*2.0+.36));
   float mark=(1.0-smoothstep(.12,.27,sector))*(1.0-smoothstep(.05,.16,abs(r-.63)));
   q=mix(q,ink,mark*.95);q=mix(q,glow,rim*.68);
  }else if(style<17.5){ // Oracle: angular triangular light
   float edge=abs(r-(.52+.14*cos(ang*3.0)));
   q=mix(base*.36,glow,(1.0-smoothstep(.025,.085,edge))*.95);
   q=mix(q,ink,smoothstep(.86,1.0,r));
  }else if(style<18.5){ // Spectral rift: paired split highlights
   float slit=exp(-abs(p.x-.13*sin(p.y*8.0))*20.0);
   float side=pow(.5+.5*cos(ang*6.0+r*4.0),6.0);
   q=mix(base*.25,glow,max(slit*.8,side*.35));
   pupil=disk(p,vec2(0,-.05),vec2(eyePupil*.23,eyePupil*1.18));
  }else if(style<19.5){ // Prism: asymmetrically lit radial facets
   float facet=floor((ang+3.141593)/.698132);
   float tone=.30+.62*fract(facet*.618033+r*.25);
   q=mix(base*.22,glow,tone);
  }else if(style<20.5){ // Rune orbit: segmented radial marks
   float rune=pow(max(0.0,cos(ang*7.0+.4)),14.0)*(1.0-smoothstep(.035,.12,abs(r-.68)));
   float inner=1.0-smoothstep(.02,.045,abs(r-(.39+.045*sin(ang*3.0))));
   q=mix(base*.35,glow,max(rune,inner*.75));
  }else{ // Aurora: luminous bands
   float band=pow(.5+.5*cos(p.y*15.0+sin(p.x*5.0)*2.4),4.0);
   q=mix(base*.28,mix(base,vec3(.4,.95,.85),.6),band);
  }
  q=mix(q,ink,pupil);
 }else if(style>7.5){
 if(style<8.5) q=mix(base*.15,base,smoothstep(.1,.95,r));
 else if(style<9.5) q=mix(base*.25,mix(base,vec3(.95,.65,1),.55),.5+.5*sin(ang*5.0+r*9.0));
 else if(style<10.5) q=mix(base*.2,base,smoothstep(.05,.12,abs(r-.65)));
 else if(style<11.5) q=mix(base,vec3(1,.75,.35),smoothstep(.1,.9,p.y));
 else if(style<12.5) q=mix(base*.3,vec3(.85,.95,1),pow(max(0.0,1.0-r),2.0));
 else q=mix(base*.2,base,.5+.5*cos(r*22.0));
 q=mix(q,base*.06,pupil);
 }
 return mix(q,vec3(1),shine*eyeShine);
}


V irisAt(vec2 uv,Mode mode,int ordinal,const Palette& palette,const EyeSettings& eyes){
    // Boxes from the original Lua catalogue: x0,y0,x1,y1 on 2000px.
    static constexpr int portrait[5][2][4]={
      {{0,0,1,1},{0,0,1,1}},{{0,0,1,1},{1148,786,1262,919}},
      {{828,786,938,917},{0,0,1,1}},{{833,788,945,918},{1149,785,1263,918}},
      {{828,786,938,917},{1152,783,1262,915}}
    };
    static constexpr int whole[5][2][4]={
      {{0,0,1,1},{0,0,1,1}},{{0,0,1,1},{972,478,1030,547}},
      {{799,479,857,548},{0,0,1,1}},{{801,481,859,549},{965,480,1024,548}},
      {{800,481,857,549},{968,479,1025,548}}
    };
    bool right=uv.x>(mode==Mode::WholeBody?.455f:.522f);
    auto base=from(right&&eyes.heterochromia?palette.irisRight:palette.iris);
    int style=right&&eyes.heterochromia?eyes.rightStyle:eyes.style;
    if(ordinal<1||ordinal>5)return base;
    const auto& b=(mode==Mode::WholeBody?whole:portrait)[ordinal-1][right?1:0];
    if(b[2]<=1&&b[3]<=1)return base; // Closed eye: no iris to sample.
    vec2 center{(b[0]+b[2])/4000.f,(b[1]+b[3])/4000.f};
    vec2 radius{(b[2]-b[0])/4000.f,(b[3]-b[1])/4000.f};
    return irisPattern((uv-center)/radius,base,style,eyes.pupil,eyes.shine);
}
} // namespace avatar::visual
namespace avatar {
Image irisPreview(Pixel base,int style,float pupil,float shine,int size){
    using namespace visual;
    style=std::clamp(style,0,38);
    pupil=finite(pupil,.15f,.85f);
    shine=finite(shine,0,1);
    Image out(size,size);
    for(int y=0;y<size;++y)for(int x=0;x<size;++x){
        vec2 p{(x+.5f)/size*2-1,(y+.5f)/size*2-1};
        auto r=length(p);
        float alpha=1-smooth(.94f,1.f,r);
        if(alpha>0)out.at(x,y)=to(irisPattern(p,from(base),style,pupil,shine),byte(alpha));
    }
    return out;
}
}

