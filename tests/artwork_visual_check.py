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
pa=(I*5)(0x3057,512,0x3056,512,0x3038)
surf=fn(egl,'eglCreatePbufferSurface',P,[P,P,P])(display,config,pa)
assert fn(egl,'eglMakeCurrent',U,[P,P,P,P])(display,surf,surf,ctx)
import argparse
parser=argparse.ArgumentParser(description='Render an optional private artwork comparison using Mesa EGL/GLES.')
parser.add_argument('--assets-root',type=Path,default=Path(__file__).resolve().parents[1])
parser.add_argument('--output',type=Path,default=Path('artwork_qa.png'))
args=parser.parse_args()
src=(Path(__file__).resolve().parents[1]/'shaders/paint.glsl').read_text().replace('extern ','uniform ')
src='precision highp float;\n#define Image sampler2D\n#define Texel texture2D\n'+src+'\nuniform sampler2D artwork; uniform vec2 testUV; void main(){gl_FragColor=effect(vec4(1.0),artwork,vec2(gl_FragCoord.x/512.0,1.0-gl_FragCoord.y/512.0),vec2(0.0));}'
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
setu('testUV',(.5,.5));setu('artwork',0);setu('normals',1);setu('fullBody',1.0)
setu('faceCenter',(.455,.25));setu('faceHalf',(.15,.145));setu('lightDir',(0,0,1))
setu('primary',(.2,.4,.6));setu('secondary',(.8,.2,.3));setu('third',(.3,.8,.4));setu('skin',(.7,.4,.2));setu('shoeDetail',(.1,.8,.9));setu('hairExtra',(0,.3,.7))
tex=U();fn(gl,'glGenTextures',None,[I,P])(1,C.byref(tex))
fn(gl,'glBindTexture',None,[U,U])(0x0DE1,tex.value)
for param in [0x2800,0x2801]:fn(gl,'glTexParameteri',None,[U,U,I])(0x0DE1,param,0x2600)
pos=fn(gl,'glGetAttribLocation',I,[U,S])(program,b'position')
verts=(C.c_float*6)(-1,-1,3,-1,-1,3)
fn(gl,'glEnableVertexAttribArray',None,[U])(pos)
fn(gl,'glVertexAttribPointer',None,[U,I,U,U,I,P])(pos,2,0x1406,0,0,verts)
fn(gl,'glViewport',None,[I,I,I,I])(0,0,512,512)

import numpy as np
from PIL import Image,ImageDraw,ImageFilter
root=args.assets_root
assert (root/'assets/Retrato').is_dir() and (root/'assets/corpo_inteiro').is_dir(), 'Private artwork package required'
textures=(U*6)();fn(gl,'glGenTextures',None,[I,P])(6,textures)
def upload(unit,img):
 fn(gl,'glActiveTexture',None,[U])(0x84C0+unit);fn(gl,'glBindTexture',None,[U,U])(0x0DE1,textures[unit])
 for param in [0x2800,0x2801]:fn(gl,'glTexParameteri',None,[U,U,I])(0x0DE1,param,0x2600)
 data=img.convert('RGBA').tobytes()
 fn(gl,'glTexImage2D',None,[U,I,I,I,I,I,U,U,P])(0x0DE1,0,0x1908,img.width,img.height,0,0x1908,0x1401,C.c_char_p(data))
fn(gl,'glEnable',None,[U])(0x0BE2)
fn(gl,'glBlendFuncSeparate',None,[U,U,U,U])(0x0302,0x0303,1,0x0303)
setu('skin',(.95,.76,.65));setu('hair',(.52,.28,.72));setu('primary',(.65,.76,.88));setu('secondary',(.72,.65,.82));setu('third',(.77,.54,.60));setu('accessory',(.68,.39,.53));setu('brow',(.45,.23,.56));setu('iris',(.32,.7,.9));setu('blushColor',(.95,.25,.45));setu('lineColor',(.12,.48,.22))
setu('eyeStyle',2.0);setu('eyeShine',.85);setu('eyePupil',.48);setu('lineTolerance',.10);setu('volume',.85);setu('lightDir',(-.8,-.4,.6));setu('lineEyes',1.0);setu('lineMouth',1.0);setu('spread',.065)
layers=[('corpos',1,1,1),('cabelos/atras',2,2,1),('roupas/completas',5,9,1),('calcados',7,14,3),('olhos',3,5,4),('bocas',6,7,1),('narizes',0,8,1),('cabelos/frente',2,3,1),('sobrancelhas',4,6,1)]
def render(mode,lines,shade, textured=False, direction=(-.8,-.4,.6),manual=False):
 fn(gl,'glClearColor',None,[C.c_float]*4)(.88,.88,.91,1);fn(gl,'glClear',None,[U])(0x4000)
 full=mode=='corpo_inteiro';setu('fullBody',float(full));setu('faceCenter',(.455,.25) if full else (.522,.385));setu('faceHalf',(.15,.145) if full else (.24,.245))
 setu('eyeLeftBox',(.415,.257,.0145,.017) if full else (.4445,.4265,.028,.033));setu('eyeRightBox',(.497,.257,.0145,.017) if full else (.603,.426,.028,.033))
 setu('partShadow',1.0);setu('partRim',1.0);setu('lightDir',direction);setu('castStrength',.7 if shade else 0.0);setu('shadowColor',(.69,.63,.78))
 for unit,name in [(1,'hairCaster'),(2,'garmentCaster'),(3,'upperCaster')]:
  setu(name,unit)
  if unit==1: mask=root/'assets'/mode/'cabelos/frente/001.png'
  elif unit==2:mask=root/'assets'/mode/'roupas/completas'/('007.png' if full else '001.png')
  else:mask=None
  upload(unit,Image.open(mask) if mask and mask.exists() else Image.new('RGBA',(1,1),(0,0,0,0)))
 setu('manualShadowMask',4);setu('manualLightMask',5)
 setu('manualShadowColor',(.44,.30,.55));setu('manualLightColor',(1.,.92,.65))
 mask=Image.new('L',(512,512));pen=ImageDraw.Draw(mask)
 # Synthetic test stroke, with a deliberately soft border, not a new art asset.
 if full:pen.line([(187,154),(204,167),(219,170)],fill=255,width=22)
 else:pen.line([(211,260),(232,278),(256,284)],fill=255,width=35)
 mask=mask.filter(ImageFilter.GaussianBlur(7));upload(4,mask);upload(5,Image.new('L',(1,1),0))
 setu('lineMode',float(lines));setu('strength',.85 if shade else 0.0);setu('cel',.9 if shade else 0.0);setu('gloss',.25 if shade else 0.0);setu('blush',0.0)
 for cat,kind,part,num in layers:
  if full and part==9:num=7
  path=root/'assets'/mode/cat/('%03d.png'%num)
  if not path.exists():continue
  im=Image.open(path).convert('RGBA')
  x0,y0,x1,y1=im.getbbox();setu('partBox',((x0+x1)/4000,(y0+y1)/4000,(x1-x0)/4000,(y1-y0)/4000))
  setu('manualShadowSettings',(float(manual and part==1),2.,.55,.25));setu('manualLightSettings',(0.,5.,0.,0.))
  setu('kind',kind);setu('linePart',part);setu('castHair',float(kind in (1,5)));setu('castGarment',float(kind==1));setu('castUpper',0.0)
  setu('pairedShoe',float(full and part==14 and num==3))
  setu('textureStyle',1.0 if textured and kind in (1,2,5) else 0.0);setu('textureAmount',.8);setu('textureScale',2.0)
  setu('shoeDetail',(.35,.6,.8))
  if full and part==9:
   setu('primary',(.32,.40,.64));setu('secondary',(.32,.40,.64));setu('third',(.42,.53,.75))
  else:
   setu('primary',(.65,.76,.88));setu('secondary',(.72,.65,.82));setu('third',(.77,.54,.60))
  upload(0,im)
  fn(gl,'glDrawArrays',None,[U,I,I])(4,0,3)
 out=(C.c_ubyte*(512*512*4))()
 fn(gl,'glReadPixels',None,[I,I,I,I,U,U,P])(0,0,512,512,0x1908,0x1401,out)
 return Image.frombytes('RGBA',(512,512),bytes(out)).transpose(Image.Transpose.FLIP_TOP_BOTTOM).convert('RGB')
board=Image.new('RGB',(2560,1080),'#262632');d=ImageDraw.Draw(board)
for i,mode in enumerate(['Retrato','corpo_inteiro']):
 images=[render(mode,False,False),render(mode,True,False),render(mode,True,True),render(mode,True,True,True,(.8,-.4,.6)),render(mode,False,False,manual=True)]
 vals=[np.asarray(im).astype(int) for im in images]
 dl=np.max(np.abs(vals[1]-vals[0]),axis=2);ds=np.max(np.abs(vals[2]-vals[1]),axis=2)
 print(mode,'outline changed',np.sum(dl>12),'shadow changed',np.sum(ds>12));assert np.sum(dl>12)>250 and np.sum(ds>12)>250
 manual_diff=np.max(np.abs(vals[4]-vals[0]),axis=2)
 assert 30<np.sum(manual_diff>3)<4000,(mode,np.sum(manual_diff>3))
 assert len(np.unique(manual_diff))>15
 print('PASS: manual feathered stroke on original',mode,np.sum(manual_diff>3))
 if mode=='corpo_inteiro':
  shoe=np.asarray(Image.open(root/'assets'/mode/'calcados/003.png').convert('RGBA').resize((512,512),Image.Resampling.NEAREST))
  masks=[np.all(shoe[:,:,:3]==rgb,axis=2)&(shoe[:,:,3]==255) for rgb in [(255,43,254),(255,0,255)]]
  colours=[np.median(vals[0][m],axis=0) for m in masks]
  assert np.max(np.abs(colours[0]-colours[1]))<=2,colours
  print('PASS: actual sneaker panels match',colours)
 for j,im in enumerate(images):
  board.paste(im,(j*512,i*540+27));d.text((j*512+12,i*540+7),mode+' - '+['Sem efeitos','Contorno verde','Sombra 2D','Texturas e luz oposta','Sombra manual suave'][j],fill='white')
board.save(args.output)
