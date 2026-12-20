extern vec3 skin,hair,iris,brow,primary,secondary,third,accessory;
extern int kind,linePart;
extern float fullBody,fold;
extern vec2 faceCenter,faceHalf;
extern vec3 hairExtra,hairExtra2,clothWhite,shoeDetail;
extern vec3 lineColor;
extern float lineMode,lineTolerance,lineEyes,lineMouth;
float lineMatch(vec3 c,vec3 k){return 1.0-smoothstep(lineTolerance*.25,lineTolerance,distance(c,k));}
extern vec3 irisRight;
extern vec4 eyeLeftBox,eyeRightBox;
extern float eyeStyle,eyeStyleRight,eyeShine,eyePupil,hetero;
extern float previewMode;
float disk(vec2 p,vec2 center,vec2 radius){return 1.0-smoothstep(.85,1.0,length((p-center)/radius));}
vec3 irisPattern(vec2 p,vec3 base,float style){
 if(style<.5)return base;
 float r=length(p); float ang=atan(p.y,p.x);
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
 if(legacyStyle<22.5){mark=max(ring,disk(p,vec2(0),vec2(.17)));for(int j=0;j<3;j++){float a=float(j)*2.0944-1.57;vec2 v=vec2(cos(a),sin(a));mark=max(mark,disk(p,v*.62,vec2(.14)));mark=max(mark,disk(p,v*.68+vec2(-v.y,v.x)*.11,vec2(.08)));}}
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
vec3 animeIris(vec2 uv,vec3 base){
 bool right=uv.x>faceCenter.x; vec4 b=right?eyeRightBox:eyeLeftBox;
 if(right && hetero>.5)base=irisRight;
 return irisPattern((uv-b.xy)/max(b.zw,vec2(.0001)),base,right && hetero>.5?eyeStyleRight:eyeStyle);
}
// Original thumbnail drawn by the same iris renderer as the character.
vec4 irisPreview(vec2 uv){
 vec2 p=(uv-vec2(.5,.5))*vec2(2.0,2.0);
 float shape=1.0-smoothstep(.025,.055,abs(p.y)-.61*(1.0-p.x*p.x));
 shape*=1.0-smoothstep(.91,.98,abs(p.x));
 float r=length(p/vec2(.42,.85));
 vec3 white=mix(vec3(.7,.73,.82),vec3(.98,.96,1),smoothstep(-.55,.55,p.y));
 float alpha=1.0-smoothstep(.94,1.0,r);
 vec3 q=mix(white,irisPattern(p/vec2(.42,.85),iris,eyeStyle),alpha);
 return vec4(q,shape);
}
extern Image hairCaster, garmentCaster, upperCaster;
extern float castHair,castGarment,castUpper,castStrength,partShadow,partRim;
extern vec3 shadowColor;
extern vec4 partBox;
extern float volume;
extern vec3 lightDir;
extern float strength,blush,spread;
extern float gloss,cel,warmth;
extern float pairedShoe,textureStyle,textureAmount,textureScale;
extern vec3 blushColor;
float mask(vec3 c,vec3 k){return 1.0-smoothstep(0.015,0.16,distance(c,k));}
// Recover mixed edge colors along the segment from dark ink to marker.
float coverage(vec3 c,vec3 k){
 vec3 ink=vec3(46,0,6)/255.0; vec3 d=k-ink;
 float w=clamp(dot(c-ink,d)/max(dot(d,d),.001),0.0,1.0);
 float err=distance(c,ink+w*d);
 return w*(1.0-smoothstep(.055,.19,err));
}
vec3 change(vec3 q,vec3 c,vec3 k,vec3 t){float w=max(mask(c,k),coverage(c,k));return clamp(q+w*(t-k),0.0,1.0);}
// Recover a palette component from a mixture with the actual ink, rather
// than subtracting a marker and leaving its hue in antialiased pixels.
void candidate(vec3 c,vec3 key,vec3 target,vec3 ink,inout float best,inout vec3 result,inout float weight){
 vec3 d=key-ink;
 float w=clamp(dot(c-ink,d)/max(dot(d,d),.001),0.0,1.0);
 float err=distance(c,ink+w*d);
 if(err>.115 || w<.025)return;
 if(err<best){best=err;result=mix(ink,target,w);weight=w;}
}
vec3 inkForPart(){
 if(fullBody>.5)return kind==2?vec3(97,67,106)/255.0:vec3(0.0);
 if(kind==2)return vec3(95,67,107)/255.0;
 if(kind==5)return vec3(99,29,46)/255.0;
 return vec3(46,0,6)/255.0;
}
vec3 materialPaint(vec3 c,inout float material){
 vec3 q=c,ink=inkForPart();float best=1.0;
 if(kind==1){
  if(fullBody>.5 && max(c.r,max(c.g,c.b))-min(c.r,min(c.g,c.b))<.045){
   float w=(c.r+c.g+c.b)/3.0;material=w;return skin*w;
  }
  candidate(c,vec3(1),skin,ink,best,q,material);
 }else if(kind==2){
  candidate(c,vec3(1,0,0),hair,ink,best,q,material);
  candidate(c,vec3(1,.502,0),accessory,ink,best,q,material);
  if(fullBody>.5){
   candidate(c,vec3(255,202,235)/255.0,hairExtra,ink,best,q,material);
   candidate(c,vec3(202,248,255)/255.0,hairExtra2,ink,best,q,material);
  }
 }else if(kind==5 || kind==7 || kind==8){
  vec3 second=(kind==7 && pairedShoe>.5)?shoeDetail:secondary;
  candidate(c,vec3(1,1,0),primary,ink,best,q,material);
  candidate(c,vec3(1,0,1),second,ink,best,q,material);
  candidate(c,vec3(0,1,1),third,ink,best,q,material);
  if(fullBody<.5)candidate(c,vec3(1,.502,0),accessory,ink,best,q,material);
  if(kind==7){
   candidate(c,vec3(255,43,254)/255.0,shoeDetail,ink,best,q,material);
  }else if(fullBody>.5){
   if(fold>.5 && distance(c,vec3(149.0/255.0))<.055)
    candidate(c,vec3(149.0/255.0),mix(primary,vec3(1),.27),ink,best,q,material);
   if(distance(c,vec3(1))<.05)candidate(c,vec3(1),clothWhite,ink,best,q,material);
  }
  // Recover mixtures across two adjacent flat dyes (including the ribbon).
  // CMY basis plus dark ink; normalize the original ink contribution.
  vec3 v=c-ink;
  float total=(v.r+v.g+v.b)/max(2.0-ink.r-ink.g-ink.b,.1);
  vec3 m=c-ink*(1.0-total);
  vec3 w=vec3(m.r+m.g-m.b,m.r+m.b-m.g,m.g+m.b-m.r)*.5;
  if(min(w.x,min(w.y,w.z))>-.018 && total>.035 && total<1.04){
   w=max(w,vec3(0));float sum=w.x+w.y+w.z;
   if(sum>1.0)w/=sum;
   vec3 reconstructed=ink*(1.0-min(sum,1.0))+vec3(w.x+w.y,w.x+w.z,w.y+w.z);
   float err=distance(c,reconstructed);
   // Do not steal solid nearby special markers (e.g. the pink sneaker).
   if(err+.012<best && max(w.x,max(w.y,w.z))<sum-.018){
    material=min(sum,1.0);q=ink*(1.0-material)+w.x*primary+w.y*second+w.z*third;
   }
  }
 }
 return q;
}
// 2D paper-cut shadow. Sample translated silhouettes in screen space.
 // No normals, specular lighting, sphere or 3D material model.
float alphaAt(Image tex,vec2 uv){
 if(uv.x<0.0 || uv.y<0.0 || uv.x>1.0 || uv.y>1.0)return 0.0;
 return Texel(tex,uv).a;
}
float edgeBand(Image tex,vec2 uv,vec2 shift){
 return max(0.0,alphaAt(tex,uv)-alphaAt(tex,uv-shift));
}
float projectedBand(Image caster,vec2 uv,vec2 shift){
 return clamp(alphaAt(caster,uv+shift)-alphaAt(caster,uv),0.0,1.0);
}
float inkAt(Image tex,vec2 uv){
 vec4 p=Texel(tex,uv);
 float peak=max(p.r,max(p.g,p.b));
 return p.a*(1.0-smoothstep(.07,.24,peak));
}
float grain(vec2 p){return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453);}
float texturePattern(vec2 uv){
 vec2 p=uv*2000.0/max(textureScale,.5);
 float noise=grain(floor(p*.5))-.5;
 if(kind==5 || kind==7 || kind==8){
  if(textureStyle<1.5)return sin(p.x*1.2)*sin(p.y*1.2)*.65+noise*.35;
  if(textureStyle<2.5)return sin((p.x+p.y)*1.1)*.52+sin((p.x-p.y)*.40)*.22+noise*.26;
  if(textureStyle<3.5)return sin(p.y*.62+sin(p.x*.8)*1.4)*.72+noise*.28;
  if(textureStyle<4.5)return .75*(smoothstep(.32,.78,sin(p.y*.08+p.x*.055))-.45)+noise*.08;
  if(textureStyle<5.5)return sin(p.x*.73)*.36+sin(p.y*.35)*.35+noise*.38;
  return sin(p.x*.079)*.52+noise*.12;
 }
 if(kind==1){
  if(textureStyle<1.5)return noise*.7;
  if(textureStyle<2.5)return (grain(floor(p*.18))-.5)*.7+noise*.3;
  return sin(p.x*.23)*sin(p.y*.19)*.35+noise*.35;
 }
 // Inked locks: curved, interrupted groups of strands. The head is a
 // 2D guide for the curves; the PNG silhouette still clips each stroke.
 vec2 local=(uv-partBox.xy)/max(partBox.zw,vec2(.03));
 float side=local.x<0.0?-1.0:1.0;
 float sweep=p.x+side*(sin(local.y*2.7+abs(local.x)*1.8)*43.0+local.y*local.y*27.0)/max(textureScale,.5);
 float group=sin(sweep*.043+sin(local.y*5.0)*.8);
 float stroke=pow(.5+.5*sin(sweep*.34+group*1.2),8.0);
 float interruption=smoothstep(-.35,.35,sin(local.y*10.0+group*2.0));
 if(textureStyle<1.5)return -stroke*.8*interruption+.12*group;
 if(textureStyle<2.5)return .48*group*interruption-.30*stroke;
 return .65*(smoothstep(.55,.83,group)-.25)*interruption-.20*stroke;
}
extern Image manualShadowMask;
extern Image manualLightMask;
extern vec3 manualShadowColor;
extern vec3 manualLightColor;
extern vec4 manualShadowSettings;
extern vec4 manualLightSettings;
vec3 manualBlend(vec3 q, vec3 c, float mode){
 if(mode<1.5)return c;
 if(mode<2.5)return q*c;
 if(mode<3.5)return mix(2.0*q*c,1.0-2.0*(1.0-q)*(1.0-c),step(vec3(.5),q));
 if(mode<4.5)return mix(q-(1.0-2.0*c)*q*(1.0-q),q+(2.0*c-1.0)*(sqrt(q)-q),step(vec3(.5),c));
 if(mode<5.5)return 1.0-(1.0-q)*(1.0-c);
 return min(q+c,vec3(1.0));
}
vec3 manualPaint(vec3 q,Image maskTex,vec3 c,vec4 settings,vec2 uv,float weight){
 if(settings.x<.5)return q;
 float a=Texel(maskTex,uv).r;
 if(settings.w>.001){
  float r=settings.w*.018;
  vec2 x=vec2(r,0),y=vec2(0,r);
  a=(4.0*a+2.0*(Texel(maskTex,uv+x).r+Texel(maskTex,uv-x).r+Texel(maskTex,uv+y).r+Texel(maskTex,uv-y).r)+Texel(maskTex,uv+x+y).r+Texel(maskTex,uv+x-y).r+Texel(maskTex,uv-x+y).r+Texel(maskTex,uv-x-y).r)/16.0;
 }
 return mix(q,manualBlend(q,c,settings.y),clamp(a*settings.z*weight,0.0,1.0));
}
vec4 effect(vec4 color,Image tex,vec2 uv,vec2 screen){
 if(previewMode>1.5){
  vec2 point=(uv-.5)*2.0;
  return vec4(irisPattern(point,iris,eyeStyle),1.0-smoothstep(.94,1.0,length(point)))*color;
 }
 if(previewMode>.5)return irisPreview(uv)*color;
 vec4 p=Texel(tex,uv);vec3 c=p.rgb,q=c;float material=0.0;
 // Original red prints and neutral metal on full-body clothing are not dye slots.
 // The first two shorts explicitly use neutral grey as a folded fabric marker.
 if(fullBody>.5 && kind==5){
  bool fixedRed=c.r>.10 && c.g<c.r*.16 && c.b<c.r*.16;
  float chroma=max(c.r,max(c.g,c.b))-min(c.r,min(c.g,c.b));
  bool fixedMetal=fold<.5 && chroma<.045 && c.r>.20 && c.r<.94;
  if(fixedRed || fixedMetal)return p*color;
 }
 if(kind==1 || kind==2 || kind==5 || kind==7 || kind==8)q=materialPaint(c,material);
 else if(kind==3){float m=max(mask(c,vec3(0,1,1)),coverage(c,vec3(0,1,1)));q=change(q,c,vec3(.502),vec3(1));q=clamp(q+m*(animeIris(uv,iris)-vec3(0,1,1)),0.0,1.0);}
 else if(kind==4){q=change(q,c,vec3(0,0,1),brow);q=change(q,c,vec3(1),brow);}
 else if(kind==6)q=change(q,c,vec3(.502),vec3(1));
 // The finish is a flat colour overlay, clipped to the original dye.
 if(material>0.0){
  float weight=smoothstep(.10,.85,material);
  if(textureStyle>.5 && textureAmount>0.0 && (kind==1 || kind==2 || kind==5 || kind==7 || kind==8)){
   float hairOnly=kind==2?smoothstep(.02,.2,c.r-max(c.g,c.b)):1.0;
   q=clamp(q*(1.0+texturePattern(uv)*textureAmount*.24*weight*hairOnly),0.0,1.0);
  }
  if(strength>0.0 || cel>0.0 || gloss>0.0 || castStrength>0.0){
   vec2 dir=normalize(lightDir.xy+vec2(.00001,0));
   float scale=fullBody>.5?.64:1.0;
   float width=(.007+.021*volume)*scale;
   // 2D edge on the side facing away from the light, not a gradient
   // across the whole character. The same translation follows each limb.
   float small=edgeBand(tex,uv,dir*width*.35);
   float large=edgeBand(tex,uv,dir*width);
   float soft=(small*.40+large*.60)*strength;
   float hard=smoothstep(.35,.73,large)*cel;
   float shadow=max(soft,hard)*.65;
   // Thin hand-drawn contact near existing seams and folds.
   float seam=inkAt(tex,uv-dir*width*.13)*(.12*max(strength,cel));
   shadow=max(shadow,seam);
   bool faceZone=kind==1 && uv.y<faceCenter.y+faceHalf.y*.95;
   if(faceZone)shadow=0.0;
   vec2 castShift=dir*width*(.55+lightDir.z*.60);
   float projected=0.0;
   if(castHair>.5)projected=max(projected,projectedBand(hairCaster,uv,castShift));
   if(castGarment>.5)projected=max(projected,projectedBand(garmentCaster,uv,castShift));
   if(castUpper>.5)projected=max(projected,projectedBand(upperCaster,uv,castShift));
   shadow=max(shadow,smoothstep(.35,.75,projected)*castStrength*.75);
   q=mix(q,q*shadowColor,clamp(shadow*weight*partShadow,0.0,.85));
   // Thin directional highlight drawn like a separate stroke.
   float rim=faceZone?0.0:edgeBand(tex,uv,-dir*width*.22);
   q=mix(q,vec3(1),rim*gloss*.22*weight*partRim*(1.0-shadow*partShadow));
  }
  q=mix(q,q*(warmth>0.0?vec3(1.0,.80,.60):vec3(.68,.85,1.0)),abs(warmth)*.56*weight);
  q=manualPaint(q,manualShadowMask,manualShadowColor,manualShadowSettings,uv,weight);
  q=manualPaint(q,manualLightMask,manualLightColor,manualLightSettings,uv,weight);
 }
 if(kind==1){
  vec2 center=faceCenter+vec2(0,faceHalf.y*(fullBody>.5?.19:.35));
  vec2 offset=vec2(faceHalf.x*.32,0);float scale=fullBody>.5?.64:1.0;
  vec2 a=(uv-center+offset)/vec2(spread,spread*.72)/scale;
  vec2 b=(uv-center-offset)/vec2(spread,spread*.72)/scale;
  float f=max(exp(-dot(a,a)*2.0),exp(-dot(b,b)*2.0));
  q=mix(q,blushColor,f*blush*material*.88);
 }
 // Preserve the author's exact portrait ink in the Original mode.
 if(fullBody<.5 && lineMode<.5){
  float d=min(min(distance(c,vec3(46,0,6)/255.0),distance(c,vec3(95,67,107)/255.0)),distance(c,vec3(99,29,46)/255.0));
  q=mix(q,c,1.0-smoothstep(.005,.025,d));
 }
 if(lineMode>.5 && (linePart!=5 || lineEyes>.5) && (linePart!=7 || lineMouth>.5)){
  float m=max(lineMatch(c,vec3(11,1,16)/255.0),lineMatch(c,vec3(46,0,6)/255.0));
  m=max(m,lineMatch(c,vec3(95,67,107)/255.0));
  m=max(m,lineMatch(c,vec3(99,29,46)/255.0));
  m=max(m,lineMatch(c,vec3(0)));
  // The new body/full-body clothing has black and dark antialiased ink,
  // not only the four flat RGB values from the old portrait catalogue.
  float peak=max(c.r,max(c.g,c.b));
  float blackWeight=1.0-smoothstep(.06,.24+lineTolerance*.95,peak);
  if(fullBody>.5)m=max(m,blackWeight);
  m*=1.0-smoothstep(.10,.85,material);
  if(kind!=4) m=max(m,lineMatch(c,vec3(0,0,1)));
  if(kind==4) m*=1.0-mask(c,vec3(0,0,1));
  vec3 target=lineColor;
  if(lineMode>1.5){
   vec3 base=skin;
   if(kind==2)base=hair; else if(kind==3)base=iris; else if(kind==4)base=brow; else if(kind==5 || kind==7 || kind==8)base=primary;
   target=base*.55;
  }
  q=mix(q,target,m);
 }
 return vec4(q,p.a)*color;
}
