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
attrs=(I*13)(0x3033,1,0x3040,4,0x3024,8,0x3023,8,0x3022,8,0x3038,0,0)
config=P();num=I()
assert fn(egl,'eglChooseConfig',U,[P,P,P,I,P])(display,attrs,C.byref(config),1,C.byref(num)) and num.value
ctxa=(I*3)(0x3098,2,0x3038)
ctx=fn(egl,'eglCreateContext',P,[P,P,P,P])(display,config,None,ctxa)
pa=(I*5)(0x3057,1,0x3056,1,0x3038)
surf=fn(egl,'eglCreatePbufferSurface',P,[P,P,P])(display,config,pa)
assert fn(egl,'eglMakeCurrent',U,[P,P,P,P])(display,surf,surf,ctx)
src=(Path(__file__).resolve().parents[1] / 'shaders/paint.glsl').read_text().replace('extern ','uniform ')
src='precision highp float;\n#define Image sampler2D\n#define Texel texture2D\n'+src+'\nuniform sampler2D artwork; void main(){gl_FragColor=effect(vec4(1.0),artwork,vec2(0.5),vec2(0.0));}'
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
setu('artwork',0);setu('normals',0);setu('fullBody',1.0)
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
print('PASS: 7 real GPU pixel tests — skin shading, fabric, fold, shoes, hair ornament')
