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
extern float eyeStyle,eyeShine,eyePupil,hetero;
extern float previewMode;
float disk(vec2 p,vec2 center,vec2 radius){return 1.0-smoothstep(.85,1.0,length((p-center)/radius));}
vec3 irisPattern(vec2 p,vec3 base){
 if(eyeStyle<.5)return base;
 float r=length(p); float ang=atan(p.y,p.x);
 vec3 q=mix(base*.38,mix(base,vec3(1),.48),smoothstep(-.85,.9,p.y));
 if(eyeStyle<1.5)q=mix(base*.65,base,smoothstep(-.8,.7,p.y));
 if(abs(eyeStyle-3.0)<.5 || abs(eyeStyle-6.0)<.5){float rays=pow(.5+.5*sin(ang*27.0+sin(ang*13.0)*2.0),5.0);q=mix(q,vec3(1),rays*smoothstep(.28,.6,r)*(1.0-smoothstep(.83,1.0,r))*.36);}
 q=mix(q,base*.22,smoothstep(.83,1.02,r)*.8);
 vec2 pr=vec2(eyePupil*.62,eyePupil*1.18);if(abs(eyeStyle-5.0)<.5)pr.x*=.28;
 float pupil=disk(p,vec2(0,-.08),pr);q=mix(q,base*.09,pupil);
 if(abs(eyeStyle-4.0)<.5){vec2 a=abs(p-vec2(0,-.08));float star=1.0-smoothstep(.08,.11,min(a.x,a.y)+max(a.x,a.y)*.23);q=mix(q,mix(base,vec3(1),.8),star*(1.0-smoothstep(.4,.55,length(a))));}
 if(abs(eyeStyle-7.0)<.5){vec2 h=(p-vec2(0,-.05))*2.6;h.y=-h.y;float f=(dot(h,h)-1.0)*(dot(h,h)-1.0)*(dot(h,h)-1.0)-h.x*h.x*h.y*h.y*h.y;q=mix(q,mix(base,vec3(1),.75),1.0-smoothstep(-.04,.04,f));}
 float shine=max(disk(p,vec2(-.33,-.45),vec2(.23,.18)),disk(p,vec2(.37,.53),vec2(.10,.12)));
 if(abs(eyeStyle-6.0)<.5)shine=max(shine,max(disk(p,vec2(-.45,.48),vec2(.08)),disk(p,vec2(.45,-.24),vec2(.07))));
 // Original supernatural designs, independent of any existing anime character.
 if(eyeStyle>13.5){
  vec3 ink=base*.12; vec3 glow=mix(base,vec3(1),.73);
  float rim=1.0-smoothstep(.025,.05,abs(r-.86));
  q=mix(q,ink,rim*.85);
  if(eyeStyle<14.5){ // Eclipse: a luminous asymmetric crescent
   float crescent=disk(p,vec2(0),vec2(.76))*(1.0-disk(p,vec2(.27,-.12),vec2(.68)));
   q=mix(base*.28,glow,crescent*.92);
  }else if(eyeStyle<15.5){ // Vortex: three flowing energy ribbons
   float wave=pow(.5+.5*cos(ang*3.0-r*13.0),8.0);
   q=mix(base*.28,glow,wave*smoothstep(.23,.42,r)*(1.0-smoothstep(.83,.99,r)));
  }else if(eyeStyle<16.5){ // Astral seal: four angular marks and an outer orbit
   float sector=abs(sin(ang*2.0+.36));
   float mark=(1.0-smoothstep(.12,.27,sector))*(1.0-smoothstep(.05,.16,abs(r-.63)));
   q=mix(q,ink,mark*.95);q=mix(q,glow,rim*.68);
  }else if(eyeStyle<17.5){ // Oracle: angular triangular light
   float edge=abs(r-(.52+.14*cos(ang*3.0)));
   q=mix(base*.36,glow,(1.0-smoothstep(.025,.085,edge))*.95);
   q=mix(q,ink,smoothstep(.86,1.0,r));
  }else if(eyeStyle<18.5){ // Spectral rift: paired split highlights
   float slit=exp(-abs(p.x-.13*sin(p.y*8.0))*20.0);
   float side=pow(.5+.5*cos(ang*6.0+r*4.0),6.0);
   q=mix(base*.25,glow,max(slit*.8,side*.35));
   pupil=disk(p,vec2(0,-.05),vec2(eyePupil*.23,eyePupil*1.18));
  }else if(eyeStyle<19.5){ // Prism: asymmetrically lit radial facets
   float facet=floor((ang+3.141593)/.698132);
   float tone=.30+.62*fract(facet*.618033+r*.25);
   q=mix(base*.22,glow,tone);
  }else if(eyeStyle<20.5){ // Rune orbit: segmented radial marks
   float rune=pow(max(0.0,cos(ang*7.0+.4)),14.0)*(1.0-smoothstep(.035,.12,abs(r-.68)));
   float inner=1.0-smoothstep(.02,.045,abs(r-(.39+.045*sin(ang*3.0))));
   q=mix(base*.35,glow,max(rune,inner*.75));
  }else{ // Aurora: luminous bands
   float band=pow(.5+.5*cos(p.y*15.0+sin(p.x*5.0)*2.4),4.0);
   q=mix(base*.28,mix(base,vec3(.4,.95,.85),.6),band);
  }
  q=mix(q,ink,pupil);
 }else if(eyeStyle>7.5){
 if(eyeStyle<8.5) q=mix(base*.15,base,smoothstep(.1,.95,r));
 else if(eyeStyle<9.5) q=mix(base*.25,mix(base,vec3(.95,.65,1),.55),.5+.5*sin(ang*5.0+r*9.0));
 else if(eyeStyle<10.5) q=mix(base*.2,base,smoothstep(.05,.12,abs(r-.65)));
 else if(eyeStyle<11.5) q=mix(base,vec3(1,.75,.35),smoothstep(.1,.9,p.y));
 else if(eyeStyle<12.5) q=mix(base*.3,vec3(.85,.95,1),pow(max(0.0,1.0-r),2.0));
 else q=mix(base*.2,base,.5+.5*cos(r*22.0));
 q=mix(q,base*.06,pupil);
 }
 return mix(q,vec3(1),shine*eyeShine);
}
vec3 animeIris(vec2 uv,vec3 base){
 bool right=uv.x>faceCenter.x; vec4 b=right?eyeRightBox:eyeLeftBox;
 if(right && hetero>.5)base=irisRight;
 return irisPattern((uv-b.xy)/max(b.zw,vec2(.0001)),base);
}
// Original thumbnail drawn by the same iris renderer as the character.
vec4 irisPreview(vec2 uv){
 vec2 p=(uv-vec2(.5,.5))*vec2(2.0,2.0);
 float shape=1.0-smoothstep(.025,.055,abs(p.y)-.61*(1.0-p.x*p.x));
 shape*=1.0-smoothstep(.91,.98,abs(p.x));
 float r=length(p/vec2(.42,.85));
 vec3 white=mix(vec3(.7,.73,.82),vec3(.98,.96,1),smoothstep(-.55,.55,p.y));
 float alpha=1.0-smoothstep(.94,1.0,r);
 vec3 q=mix(white,irisPattern(p/vec2(.42,.85),iris),alpha);
 return vec4(q,shape);
}
extern Image normals;
extern vec3 lightDir;
extern float strength,blush,spread;
extern float gloss,cel,warmth;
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
// Choose a single marker instead of recoloring overlapping masks in sequence.
void candidate(vec3 c,vec3 key,vec3 target,inout float best,inout vec3 result,inout float weight){
 float exact=distance(c,key);
 // Match solid markers first; proportional edges preserve the original ink weight.
 float w=clamp(dot(c,key)/max(dot(key,key),.001),0.0,1.0);
 float residual=distance(c,key*w);
 float score=exact<.025 ? exact*.2 : residual+.035;
 if(exact>.025 && (w<.12 || residual>.085))return;
 if(score<best){best=score;result=clamp(c+w*(target-key),0.0,1.0);weight=w;}
}
vec3 fullPaint(vec3 c,inout float material){
 float best=1.0;vec3 q=c;
 if(kind==1){
  // White and grey are the same skin material at different intensities.
  float chroma=max(c.r,max(c.g,c.b))-min(c.r,min(c.g,c.b));
  if(chroma<.045){float w=(c.r+c.g+c.b)/3.0;q=skin*w;material=w;}
 }else if(kind==2){
  candidate(c,vec3(1,0,0),hair,best,q,material);
  candidate(c,vec3(1,.502,0),accessory,best,q,material);
  candidate(c,vec3(255,202,235)/255.0,hairExtra,best,q,material);
  candidate(c,vec3(202,248,255)/255.0,hairExtra2,best,q,material);
 }else if(kind==5 || kind==7 || kind==8){
  candidate(c,vec3(1,1,0),primary,best,q,material);
  candidate(c,vec3(1,0,1),secondary,best,q,material);
  candidate(c,vec3(0,1,1),third,best,q,material);
  candidate(c,vec3(1,.502,0),accessory,best,q,material);
  if(kind==7){
   candidate(c,vec3(255,43,254)/255.0,shoeDetail,best,q,material);
  } else {
   // Neutral details are matched only near their original solid marker;
   // this avoids changing antialiased dark outlines.
   if(fold>.5 && distance(c,vec3(149.0/255.0))<.055)
    candidate(c,vec3(149.0/255.0),mix(primary,vec3(1),.27),best,q,material);
   if(distance(c,vec3(1))<.05)
    candidate(c,vec3(1),clothWhite,best,q,material);
  }
 }
 return q;
}
vec4 effect(vec4 color,Image tex,vec2 uv,vec2 screen){
 if(previewMode>.5)return irisPreview(uv)*color;
 vec4 p=Texel(tex,uv);vec3 c=p.rgb,q=c;float material=0.0;
 // Original red prints and neutral metal on full-body clothing are not dye slots.
 // The first two shorts explicitly use neutral grey as a folded fabric marker.
 if(fullBody>.5 && kind==5){
  bool fixedRed=c.r>.10 && c.g<c.r*.16 && c.b<c.r*.16;
  float chroma=max(c.r,max(c.g,c.b))-min(c.r,min(c.g,c.b));
  bool fixedMetal=fold<.5 && chroma<.045 && c.r>.12 && c.r<.94;
  if(fixedRed || fixedMetal)return p*color;
 }
 if(fullBody>.5 && (kind==1 || kind==2 || kind==5 || kind==7 || kind==8)){q=fullPaint(c,material);}
 else if(kind==1){material=mask(c,vec3(1));q=change(q,c,vec3(1),skin);}
 else if(kind==2){material=max(mask(c,vec3(1,0,0)),mask(c,vec3(1,.502,0)));q=change(q,c,vec3(1,0,0),hair);q=change(q,c,vec3(1,.502,0),accessory);}
 else if(kind==3){float m=max(mask(c,vec3(0,1,1)),coverage(c,vec3(0,1,1)));q=change(q,c,vec3(.502),vec3(1));q=clamp(q+m*(animeIris(uv,iris)-vec3(0,1,1)),0.0,1.0);}
 else if(kind==4){q=change(q,c,vec3(0,0,1),brow);q=change(q,c,vec3(1),brow);}
 else if(kind==5){material=max(max(mask(c,vec3(1,1,0)),mask(c,vec3(1,0,1))),max(mask(c,vec3(0,1,1)),mask(c,vec3(1,.502,0))));q=change(q,c,vec3(1,1,0),primary);q=change(q,c,vec3(1,0,1),secondary);q=change(q,c,vec3(0,1,1),third);q=change(q,c,vec3(1,.502,0),accessory);}
 else if(kind==6)q=change(q,c,vec3(.502),vec3(1));
 if(material>0.0){vec3 n=normalize(Texel(normals,uv).rgb*2.0-1.0);if(kind==1 && uv.y<faceCenter.y+faceHalf.y*.76){vec2 v=(uv-faceCenter)/faceHalf;vec3 face=normalize(vec3(v,sqrt(max(.08,1.0-dot(v,v)))));n=mix(n,face,1.0-smoothstep(faceCenter.y+faceHalf.y*.51,faceCenter.y+faceHalf.y*.76,uv.y));}float l=dot(n,normalize(lightDir));float s=smoothstep(.15,.85,1.0-l)*strength*.48*material;q=mix(q,q*vec3(.76,.65,.88),s);q=mix(q,vec3(1),max(l-.55,0.0)*strength*.12*material);}
 if(kind==1){vec2 center=faceCenter+vec2(0,faceHalf.y*.35);vec2 offset=vec2(faceHalf.x*.32,0);float scale=fullBody>.5?.64:1.0;vec2 a=(uv-center+offset)/vec2(spread,spread*.72)/scale;vec2 b=(uv-center-offset)/vec2(spread,spread*.72)/scale;float f=max(exp(-dot(a,a)*2.5),exp(-dot(b,b)*2.5));q=mix(q,blushColor,f*blush*material*.7);}
 if(material>0.0){
 vec2 pos=(uv-(faceCenter-faceHalf*.38))/faceHalf;
 float highlight=exp(-dot(pos,pos)*3.0);
 q=mix(q,vec3(1),highlight*gloss*.28*material);
 float shade=smoothstep(.49,.51,uv.y+uv.x*.18);
 q=mix(q,q*.72,shade*cel*.55*material);
 q=mix(q,q*(warmth>0.0?vec3(1.0,.88,.76):vec3(.78,.9,1.0)),abs(warmth)*.45*material);
 }
 if(lineMode>.5 && (linePart!=5 || lineEyes>.5) && (linePart!=7 || lineMouth>.5)){
  float m=max(lineMatch(c,vec3(11,1,16)/255.0),lineMatch(c,vec3(46,0,6)/255.0));
  m=max(m,lineMatch(c,vec3(95,67,107)/255.0));
  m=max(m,lineMatch(c,vec3(99,29,46)/255.0));
  m=max(m,lineMatch(c,vec3(0)));
  if(kind!=4) m=max(m,lineMatch(c,vec3(0,0,1)));
  if(kind==4) m*=1.0-mask(c,vec3(0,0,1));
  vec3 target=lineColor;
  if(lineMode>1.5){
   vec3 base=skin;
   if(kind==2)base=hair; else if(kind==3)base=iris; else if(kind==4)base=brow; else if(kind==5 || kind==7 || kind==8)base=primary;
   target=base*.38;
  }
  q=mix(q,target,m);
 }
 return vec4(q,p.a)*color;
}
