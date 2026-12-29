import ctypes as C
from pathlib import Path
egl=C.CDLL('libEGL.so.1'); gl=C.CDLL('libGLESv2.so.2')
def fn(lib,name,restype,args):
 f=getattr(lib,name);f.restype=restype;f.argtypes=args;return f
P=C.c_void_p; I=C.c_int; U=C.c_uint; S=C.c_char_p
proc=fn(egl,'eglGetProcAddress',P,[S])(b'eglGetPlatformDisplayEXT')
get=C.CFUNCTYPE(P,U,P,P)(proc); display=get(0x31DD,None,None)
major=I();minor=I()
assert fn(egl,'eglInitialize',U,[P,P,P])(display,C.byref(major),C.byref(minor)), 'EGL init'
assert fn(egl,'eglBindAPI',U,[U])(0x30A0)
attrs=(I*13)(0x3033,1,0x3040,4,0x3024,8,0x3023,8,0x3022,8,0x3021,8,0x3038)
config=P();num=I()
assert fn(egl,'eglChooseConfig',U,[P,P,P,I,P])(display,attrs,C.byref(config),1,C.byref(num)) and num.value
ctxa=(I*3)(0x3098,2,0x3038)
ctx=fn(egl,'eglCreateContext',P,[P,P,P,P])(display,config,None,ctxa)
pa=(I*5)(0x3057,1,0x3056,1,0x3038)
surf=fn(egl,'eglCreatePbufferSurface',P,[P,P,P])(display,config,pa)
assert fn(egl,'eglMakeCurrent',U,[P,P,P,P])(display,surf,surf,ctx)
src=(Path(__file__).resolve().parents[1] / 'shaders/paint.glsl').read_text().replace('extern ','uniform ')
src='precision highp float;\n#define Image sampler2D\n#define Texel texture2D\n'+src+'\nuniform sampler2D artwork; uniform vec2 testUV; void main(){gl_FragColor=effect(vec4(1.0),artwork,testUV,vec2(0.0));}'
shader=fn(gl,'glCreateShader',U,[U])(0x8B30)
srcbytes=src.encode(); sources=(S*1)(srcbytes)
fn(gl,'glShaderSource',None,[U,I,P,P])(shader,1,sources,None)
fn(gl,'glCompileShader',None,[U])(shader)
ok=I()
fn(gl,'glGetShaderiv',None,[U,U,P])(shader,0x8B81,C.byref(ok))
buf=C.create_string_buffer(10000)
fn(gl,'glGetShaderInfoLog',None,[U,I,P,P])(shader,len(buf),None,buf)
print(buf.value.decode());assert ok.value,'shader compilation failed'
print('PASS: GLSL fragment compiles in Mesa GLES 2')
versrc=b'attribute vec2 position; void main(){gl_Position=vec4(position,0.0,1.0);}'
v=fn(gl,'glCreateShader',U,[U])(0x8B31)
fn(gl,'glShaderSource',None,[U,I,P,P])(v,1,(S*1)(versrc),None);fn(gl,'glCompileShader',None,[U])(v)
program=fn(gl,'glCreateProgram',U,[])()
for sh in (shader,v):fn(gl,'glAttachShader',None,[U,U])(program,sh)
fn(gl,'glLinkProgram',None,[U])(program);fn(gl,'glGetProgramiv',None,[U,U,P])(program,0x8B82,C.byref(ok));assert ok.value
fn(gl,'glUseProgram',None,[U])(program)
loc=lambda k: fn(gl,'glGetUniformLocation',I,[U,S])(program,k.encode())
def setu(k,val):
 l=loc(k)
 if isinstance(val,int):fn(gl,'glUniform1i',None,[I,I])(l,val)
 elif isinstance(val,(float,)):fn(gl,'glUniform1f',None,[I,C.c_float])(l,val)
 else:fn(gl,'glUniform'+str(len(val))+'f',None,[I]+[C.c_float]*len(val))(l,*val)
setu('shadowColor',(.69,.58,.79));setu('partShadow',1.0);setu('partRim',1.0);setu('testUV',(.5,.5));setu('artwork',0);setu('normals',0);setu('fullBody',1.0)
setu('faceCenter',(.455,.25));setu('faceHalf',(.15,.145));setu('lightDir',(0,0,1))
setu('primary',(.2,.4,.6));setu('secondary',(.8,.2,.3));setu('third',(.3,.8,.4));setu('skin',(.7,.4,.2));setu('shoeDetail',(.1,.8,.9));setu('hairExtra',(0,.3,.7))
tex=U();fn(gl,'glGenTextures',None,[I,P])(1,C.byref(tex))
fn(gl,'glBindTexture',None,[U,U])(0x0DE1,tex.value)
for param in [0x2800,0x2801]:fn(gl,'glTexParameteri',None,[U,U,I])(0x0DE1,param,0x2600)
pos=fn(gl,'glGetAttribLocation',I,[U,S])(program,b'position')
verts=(C.c_float*6)(-1,-1,3,-1,-1,3)
fn(gl,'glEnableVertexAttribArray',None,[U])(pos)
fn(gl,'glVertexAttribPointer',None,[U,I,U,U,I,P])(pos,2,0x1406,0,0,verts)
fn(gl,'glViewport',None,[I,I,I,I])(0,0,1,1)
def check(kind, marker, target, fold=0.0):
 setu('kind',kind);setu('fold',fold)
 pix=(C.c_ubyte*4)(*marker,255)
 fn(gl,'glTexImage2D',None,[U,I,I,I,I,I,U,U,P])(0x0DE1,0,0x1908,1,1,0,0x1908,0x1401,pix)
 fn(gl,'glDrawArrays',None,[U,I,I])(4,0,3)
 out=(C.c_ubyte*4)()
 fn(gl,'glReadPixels',None,[I,I,I,I,U,U,P])(0,0,1,1,0x1908,0x1401,out)
 expected=[round(x*255) for x in target]
 assert all(abs(a-b)<=2 for a,b in zip(out,expected)), (kind,marker,list(out),expected)
check(5,(255,255,0),(.2,.4,.6))
check(5,(255,0,255),(.8,.2,.3))
check(5,(0,255,255),(.3,.8,.4))
check(5,(149,149,149),tuple(.73*x+.27 for x in (.2,.4,.6)),1.0)
check(7,(255,43,254),(.1,.8,.9))
check(2,(255,202,235),(0,.3,.7))
check(1,(191,191,191),tuple(x*191/255 for x in (.7,.4,.2)))
check(5,(240,0,0),(240/255,0,0))
check(5,(120,9,5),(120/255,9/255,5/255))
check(5,(149,149,149),(149/255,149/255,149/255))
check(5,(92,92,92),(92/255,92/255,92/255))
check(5,(220,220,220),(220/255,220/255,220/255))
print('PASS: 12 real GPU pixel tests — dye slots, original red and metal, fabric fold')

# Verify all gallery styles produce distinct multi-point preview signatures.
def sample(uv):
 setu('testUV',uv)
 fn(gl,'glDrawArrays',None,[U,I,I])(4,0,3)
 out=(C.c_ubyte*4)()
 fn(gl,'glReadPixels',None,[I,I,I,I,U,U,P])(0,0,1,1,0x1908,0x1401,out)
 return tuple(out)
setu('previewMode',2.0);setu('iris',(.75,.2,.5));setu('eyeShine',.85);setu('eyePupil',.48)
points=[(.5+x*.48,.5+y*.48) for x in (-.75,-.45,-.25,-.12,0,.12,.25,.45,.75) for y in (-.75,-.48,-.24,-.08,.12,.3,.48,.75) if x*x+y*y<.9]
signatures={}
for style in range(39):
 setu('eyeStyle',float(style))
 signatures[style]=tuple(sample(uv) for uv in points)
assert len(set(signatures.values()))==39, [(a,b) for a in signatures for b in signatures if a<b and signatures[a]==signatures[b]]
assert sample((0.01,.01))[3]<10 and sample((.5,.5))[3]>245, 'Preview silhouette alpha'
# Verify the same shader applies independent colours to actual cyan eye artwork.
setu('previewMode',0.0);setu('kind',3);setu('eyeStyle',0.0)
setu('iris',(.2,.55,.8));setu('irisRight',(.8,.3,.2));setu('hetero',1.0)
setu('eyeLeftBox',(.25,.5,.15,.2));setu('eyeRightBox',(.75,.5,.15,.2))
pix=(C.c_ubyte*4)(0,255,255,255)
fn(gl,'glTexImage2D',None,[U,I,I,I,I,I,U,U,P])(0x0DE1,0,0x1908,1,1,0,0x1908,0x1401,pix)
left,right=sample((.25,.5)),sample((.75,.5))
assert left[2]>left[0] and right[0]>right[2],(left,right)
setu('eyeStyle',16.0);setu('eyeStyleRight',33.0)
assert len({sample((.25+x*.15,.5+y*.2)) for x in (-.5,0,.5) for y in (-.5,0,.5)})>2
print('PASS: 39 distinct shader preview signatures, transparent eye shape, original visible iris rendering and heterochromia')

# Effects must visibly change actual material pixels, including the no-normal-map path.
setu('hetero',0.0);setu('kind',1);setu('fullBody',1.0)
setu('partBox',(.455,.529,.184,.411));setu('volume',.8);setu('hasNormal',0.0)
setu('faceCenter',(.455,.25));setu('faceHalf',(.15,.145));setu('skin',(.8,.56,.43))
setu('lightDir',(-.8,-.4,.6));setu('strength',0.0)
pix=(C.c_ubyte*4)(255,255,255,255)
fn(gl,'glTexImage2D',None,[U,I,I,I,I,I,U,U,P])(0x0DE1,0,0x1908,1,1,0,0x1908,0x1401,pix)
uv=(.989,.8)
base=sample(uv)
setu('strength',1.0); lit=sample(uv)
setu('lightDir',(.8,.4,.6)); other=sample(uv)
assert sum(abs(a-b) for a,b in zip(base,lit))>12 and sum(abs(a-b) for a,b in zip(lit,other))>20,(base,lit,other)
setu('lightDir',(-.8,-.4,.6));setu('volume',0.0); flat=sample(uv);assert flat!=lit
setu('strength',0.0);setu('volume',.8)
setu('lightDir',(.8,.4,.6));setu('gloss',1.0);gloss=sample((.999,.8));assert gloss!=base;setu('gloss',0.0)
setu('warmth',1.0);warm=sample(uv);assert warm[2]<base[2]-10;setu('warmth',0.0)
setu('lightDir',(-.8,-.4,.6));setu('cel',1.0);cel=sample(uv);assert cel!=base;setu('cel',0.0)
setu('blushColor',(.92,.12,.25));setu('spread',.065)
cheek=(.455+.15*.32,.25+.145*.19);bare=sample(cheek);setu('blush',1.0);rouge=sample(cheek)
assert rouge[1]<bare[1]-20;setu('blush',0.0)
# Existing artwork colours remain fixed even with all finishing effects enabled.
setu('strength',1.0);setu('gloss',1.0);setu('warmth',1.0);setu('cel',1.0)
check(5,(240,0,0),(240/255,0,0));check(5,(149,149,149),(149/255,149/255,149/255))
print('PASS: directional light without a normal map, volume, shine, cartoon shadow, warmth, blush and fixed artwork colours')

# Use actual ink colours sampled from both asset catalogues.
setu('strength',0.0);setu('gloss',0.0);setu('warmth',0.0);setu('cel',0.0)
setu('lineTolerance',.10);setu('lineMode',1.0);setu('lineColor',(.1,.8,.25))
setu('linePart',1.0)
for marker in [(0,0,0),(2,2,0),(46,0,6)]:
 check(1,marker,(.1,.8,.25))
check(5,(240,0,0),(240/255,0,0));check(5,(149,149,149),(149/255,149/255,149/255))
setu('fullBody',0.0);setu('linePart',2.0)
check(2,(95,67,107),(.1,.8,.25))
setu('linePart',9.0)
check(5,(99,29,46),(.1,.8,.25))
setu('lineMode',0.0);check(5,(99,29,46),(99/255,29/255,46/255))
# Cartoon shadow remains visible even with volume and light intensity zero.
setu('fullBody',1.0);setu('linePart',1.0);setu('kind',1);setu('volume',0.0)
setu('lightDir',(-.8,-.4,.6));setu('cel',0.0)
pix=(C.c_ubyte*4)(255,255,255,255)
fn(gl,'glTexImage2D',None,[U,I,I,I,I,I,U,U,P])(0x0DE1,0,0x1908,1,1,0,0x1908,0x1401,pix)
base=sample((.998,.8));setu('cel',1.0);shadow=sample((.998,.8))
assert sum(a-b for a,b in zip(base,shadow))>25,(base,shadow)
print('PASS: sampled portrait/full-body outlines, protected colours and shadow independent of light intensity and volume')

# Identical panels on sneaker model 003 are authored in two pink markers.
setu('hair',(.55,.31,.72))
setu('cel',0.0);setu('kind',7);setu('pairedShoe',1.0);setu('lineMode',0.0)
check(7,(255,0,255),(.1,.8,.9));check(7,(255,43,254),(.1,.8,.9))
setu('pairedShoe',0.0);check(7,(255,0,255),(.8,.2,.3))
# Realistic ribbon edge colours between magenta/yellow must mix their new dyes.
check(5,(255,128,127),tuple((a+b)/2 for a,b in zip((.2,.4,.6),(.8,.2,.3))))
check(5,(128,0,128),tuple(x*128/255 for x in (.8,.2,.3)))
setu('kind',5);setu('textureStyle',0.0);setu('textureAmount',1.0);setu('textureScale',1.5)
pix=(C.c_ubyte*4)(255,255,0,255)
fn(gl,'glTexImage2D',None,[U,I,I,I,I,I,U,U,P])(0x0DE1,0,0x1908,1,1,0,0x1908,0x1401,pix)
points=[(.4+i*.002,.5+j*.002) for i in range(8) for j in range(8)]
for kind,marker in [(5,(255,255,0)),(1,(255,255,255)),(2,(255,0,0))]:
 setu('kind',kind);pix=(C.c_ubyte*4)(*marker,255)
 fn(gl,'glTexImage2D',None,[U,I,I,I,I,I,U,U,P])(0x0DE1,0,0x1908,1,1,0,0x1908,0x1401,pix)
 setu('textureStyle',0.0);base=tuple(sample(uv) for uv in points)
 signatures=[]
 for style in range(1,7 if kind==5 else 4):
  setu('textureStyle',float(style));sig=tuple(sample(uv) for uv in points);assert sig!=base,(kind,style,base[:4],sig[:4]);signatures.append(sig)
 assert len(set(signatures))==len(signatures)
setu('textureStyle',3.0);setu('kind',5);check(5,(240,0,0),(240/255,0,0));check(5,(149,149,149),(149/255,149/255,149/255))
print('PASS: paired sneakers, mixed dye edge reconstruction, twelve independent texture patterns and fixed colours')

setu('textureStyle',0.0);setu('kind',1);setu('strength',1.0);setu('cel',1.0);setu('gloss',.0);setu('volume',.8);setu('lightDir',(-1.,0.,.5))
pix=(C.c_ubyte*4)(255,255,255,255)
fn(gl,'glTexImage2D',None,[U,I,I,I,I,I,U,U,P])(0x0DE1,0,0x1908,1,1,0,0x1908,0x1401,pix)
center=sample((.5,.5))
setu('strength',0.0);setu('cel',0.0);assert center==sample((.5,.5)), '2D flat centre must remain unchanged'
caster=U();fn(gl,'glGenTextures',None,[I,P])(1,C.byref(caster))
fn(gl,'glActiveTexture',None,[U])(0x84C1);fn(gl,'glBindTexture',None,[U,U])(0x0DE1,caster.value)
for param in [0x2800,0x2801]:fn(gl,'glTexParameteri',None,[U,U,I])(0x0DE1,param,0x2600)
maskpix=(C.c_ubyte*8)(255,0,0,255,0,0,0,0)
fn(gl,'glTexImage2D',None,[U,I,I,I,I,I,U,U,P])(0x0DE1,0,0x1908,2,1,0,0x1908,0x1401,maskpix)
setu('hairCaster',1);setu('castHair',1.0);setu('castStrength',1.0)
before=sample((.505,.5));setu('lightDir',(1.,0.,.5));after=sample((.505,.5))
assert sum(after[:3])-sum(before[:3])>25,(before,after)
assert sample((.7,.5))==center
setu('lightDir',(-1.,0.,.5));setu('partShadow',0.0);assert sample((.505,.5))==after
print('PASS: flat illustration interior; directional cast shadow between separate 2D silhouettes')

# Face and jaw stay flat when no other layer actually casts a shadow.
setu('castHair',0.0);setu('castStrength',0.0);setu('partShadow',1.0);setu('strength',1.0);setu('cel',1.0);setu('gloss',1.0)
face=sample((.998,.25));setu('strength',0.0);setu('cel',0.0);setu('gloss',0.0);assert face==sample((.998,.25)), 'Face contour must not create a band'
print('PASS: no artificial jaw contour shadow')

# Manual stroke mask: selected material only, six blend modes, feather and opacity.
setu('manualShadowMask',1);setu('manualLightMask',1);setu('manualShadowColor',(.3,.6,.8))
setu('kind',1);setu('manualLightSettings',(0.,5.,1.,0.))
setu('manualShadowSettings',(0.,2.,1.,0.));base=sample((.25,.5))
outs=[]
for blend in range(1,7):
 setu('manualShadowSettings',(1.,float(blend),1.,0.))
 outs.append(sample((.25,.5)))
 assert sample((.75,.5))==base,(blend,base,sample((.75,.5)))
assert len(set(outs))==6,(outs,base)
assert all(abs(a-b*c)<3 for a,b,c in zip(outs[1][:3],base[:3],(.3,.6,.8)))
setu('manualShadowSettings',(1.,2.,.5,0.));half=sample((.25,.5))
assert all(abs(a-(b+c)/2)<3 for a,b,c in zip(half[:3],outs[1][:3],base[:3]))
setu('manualShadowSettings',(1.,2.,1.,1.));edge=sample((.505,.5))
assert sum(outs[1][:3])<sum(edge[:3])<sum(base[:3]),(outs[1],edge,base)
setu('manualShadowSettings',(1.,2.,1.,0.));setu('manualLightColor',(1.,.8,.5));setu('manualLightSettings',(1.,5.,.7,0.))
assert sum(sample((.25,.5))[:3])>sum(outs[1][:3])
# Reset active texture to original artwork before testing protected colors.
fn(gl,'glActiveTexture',None,[U])(0x84C0)
setu('testUV',(.25,.5))
check(5,(240,0,0),(240/255,0,0));check(5,(149,149,149),(149/255,149/255,149/255))
print('PASS: six manual blend modes, selected region, independent light, opacity, dissolve and protected artwork colors')

# Every palette color must survive material recoloring, even the deepest ones.
import re
setu('manualShadowSettings',(0.,2.,0.,0.));setu('manualLightSettings',(0.,5.,0.,0.))
setu('textureStyle',0.0);setu('strength',0.0);setu('cel',0.0);setu('gloss',0.0);setu('warmth',0.0);setu('blush',0.0);setu('lineMode',0.0)
setu('castStrength',0.0)
palette_source=(Path(__file__).resolve().parents[1]/'engine/src/palettes.cpp').read_text()
skin_match=re.search(r"constexpr std::uint32_t skin\[6\]\[3\]=\{(.*?)\};",palette_source,re.S)
assert skin_match, "native skin palette was not found"
palette=re.findall(r"0x([A-Fa-f0-9]{6})",skin_match.group(1))
assert len(palette)==18
for full in (0.0,1.0):
 setu('fullBody',full)
 for hexcolor in palette:
  c=tuple(int(hexcolor[i:i+2],16)/255 for i in (0,2,4))
  setu('skin',c);check(1,(255,255,255),c)
print('PASS: all 18 skin tones render accurately in each catalogue (36 GPU tests)')
