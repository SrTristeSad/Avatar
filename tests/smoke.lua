-- Run at repository root. Does not require real or copyrighted artwork.
unpack=unpack or table.unpack
math.atan2=math.atan2 or function(y,x) return math.atan(y,x) end
local fs,draws,uniforms={}, {}, {}
local mx,my=0,0
local labels={}
local windowWidth,windowHeight=1200,850
local function obj(path)
 return setmetatable({path=path}, {__index=function(_,k)
  if k=='getWidth' or k=='getHeight' then return function()return 2000 end end
  return function()end
 end})
end
local shader={send=function(_,k,v)uniforms[k]=v end,hasUniform=function()return true end}
local canvas=obj('canvas')
canvas.newImageData=function()local d=obj();d.encode=function()local f=obj();f.getString=function()return 'PNG' end;return f end;return d end
local G=setmetatable({
 newShader=function()return shader end,newCanvas=function()return canvas end,
 newImage=function(path)return obj(path)end,newFont=function()return obj()end,
 getDimensions=function()return windowWidth,windowHeight end,getWidth=function()return windowWidth end,
 printf=function(t,x,y,w)labels[#labels+1]={text=t,x=x+w/2,y=y+8} end,
 draw=function(a) if type(a.path)=='string' and a.path:match('^assets/') then
  draws[#draws+1]={path=a.path,kind=uniforms.kind,primary=uniforms.primary,full=uniforms.fullBody,eyeStyle=uniforms.eyeStyle,hetero=uniforms.hetero,irisRight=uniforms.irisRight,eyeStyleRight=uniforms.eyeStyleRight,strength=uniforms.strength,volume=uniforms.volume,gloss=uniforms.gloss,cel=uniforms.cel,blush=uniforms.blush,textureStyle=uniforms.textureStyle,pairedShoe=uniforms.pairedShoe,lineMode=uniforms.lineMode,lineColor=uniforms.lineColor,castStrength=uniforms.castStrength,castHair=uniforms.castHair,castGarment=uniforms.castGarment,textureScale=uniforms.textureScale,partShadow=uniforms.partShadow,partRim=uniforms.partRim,manualShadow=uniforms.manualShadowSettings,manualLight=uniforms.manualLightSettings}
 end end,
},{__index=function()return function()end end})
local categories={'corpos','cabelos/atras','cabelos/frente','cabelos/completos','olhos','sobrancelhas','bocas','narizes','roupas/completas','roupas/superiores','roupas/inferiores','calcados'}
local counts={Retrato={1,3,3,3,5,4,5,1,6,2,2,0},corpo_inteiro={1,3,3,3,5,4,5,1,8,7,3,4}}
for mode, values in pairs(counts) do
 for i,cat in ipairs(categories) do
  local dir='assets/'..mode..'/'..cat
  fs[dir]={}
  for j=1,values[i] do fs[dir][j]=string.format('%03d.png',j) end
 end
end
local written,external={},{}
local counter=0
package.loaded.export={
 valid=function(p)return type(p)=='string' and p:sub(1,1)=='/' end,
 check=function(p)return p=='/custom avatars' or p=='/project' end,
 choose=function()return '/custom avatars' end,
 url=function(p)return 'file://'..p end,
 read=function(p)return external[p] end,
 save=function(dir,stamp,png,project)
  counter=counter+1;local base=dir..'/avatar_test'..counter
  external[base..'.png']=png;external[base..'.txt']=project;return base..'.png',base..'.txt'
 end
}
local function project()return external[written['last-export.txt']] end
love={graphics=G, image={newImageData=function()return obj()end},
 filesystem={getInfo=function(p)return fs[p] and {} end,getDirectoryItems=function(p)return fs[p] or {} end,
  createDirectory=function()end,write=function(p,x)written[p]=x end,read=function(p)return written[p] end,getSource=function()return '/project' end,getSaveDirectory=function()return '/internal' end},
 mouse={getPosition=function()return mx,my end,getX=function()return mx end},
 keyboard={setTextInput=function()end,isDown=function()return false end},
 math={random=math.random,newRandomGenerator=function()return {random=function()return .5 end}end},
 system={openURL=function()end}}
dofile('main.lua')
local function frame()draws={};labels={};love.draw()end
local function click(x,y)mx,my=x,y;love.mousepressed(x,y,1);love.mousereleased(x,y,1);frame()end
local function clickLabel(prefix)
 for _,l in ipairs(labels) do if l.text:sub(1,#prefix)==prefix and l.y>=15 and l.y<=windowHeight-84 then click(l.x,l.y);return end end
 error('Visible control missing: '..prefix)
end
local function has(part,mode)
 for i,d in ipairs(draws) do if d.path:find('/'..part..'/',1,true) and d.path:find('/'..mode..'/',1,true) then return i,d end end
end
love.load();frame()
assert(has('corpos','Retrato') and not has('corpos','corpo_inteiro'))
click(1155,65+43);click(1155,65+2*43);click(1155,65+2*43) -- independent back 1 / front 2
local back=has('cabelos/atras','Retrato')
assert(back and has('corpos','Retrato')<back and back<has('cabelos/frente','Retrato'))
click(400,30)
assert(has('corpos','corpo_inteiro') and has('calcados','corpo_inteiro'))
assert(not has('corpos','Retrato'))
click(1155,65+43);click(1155,65+2*43);click(1155,65+2*43) -- independent back 1 / front 2
local fullBack=has('cabelos/atras','corpo_inteiro')
assert(fullBack and has('corpos','corpo_inteiro')<fullBack and fullBack<has('cabelos/frente','corpo_inteiro'))
local _,backAsset=has('cabelos/atras','corpo_inteiro');local _,frontAsset=has('cabelos/frente','corpo_inteiro');assert(backAsset.path:find('001.png',1,true) and frontAsset.path:find('002.png',1,true))
local _,shoe=has('calcados','corpo_inteiro')
assert(shoe.kind==7 and shoe.full==1)
assert(math.abs(shoe.primary[1]-0xC2/255)<.001)
click(740,814);clickLabel('Escolher pasta');clickLabel('Confirmar pasta');assert(written['export-folder.txt']=='/custom avatars')
click(300,814) -- Save PNG/project
assert(project():find('mode=corpo_inteiro',1,true) and project():find('part2=1',1,true) and project():find('part3=2',1,true))
assert(written['last-export.txt']:find('/custom avatars/',1,true) and not written['ultimo.txt'])
click(280,30)
assert(has('corpos','Retrato') and has('cabelos/atras','Retrato'))
click(450,814) -- Restore last full mode
assert(has('corpos','corpo_inteiro'));local _,restoredFront=has('cabelos/frente','corpo_inteiro');assert(restoredFront.path:find('002.png',1,true))
-- Dedicated eyes tab: choose fantasy style, then independent ninja style.
click(1055,30);clickLabel('Alternativo');local _,shape=has('olhos','corpo_inteiro');assert(shape.path:find('005.png',1,true));clickLabel('Fechados');clickLabel('Iris');clickLabel('Fantasia');clickLabel('Vortice')
local _,eye=has('olhos','corpo_inteiro')
assert(eye and eye.eyeStyle==15 and eye.path:find('004.png',1,true))
clickLabel('Olho direito');clickLabel('Ninja');clickLabel('Sharingan')
_,eye=has('olhos','corpo_inteiro');assert(eye and eye.eyeStyle==15 and eye.eyeStyleRight==30 and eye.hetero==1)
clickLabel('Ajustes');clickLabel('Usar cor sugerida');clickLabel('Direito  #');love.textinput('AABBCC');frame()
_,eye=has('olhos','corpo_inteiro')
assert(eye and eye.hetero==1 and math.abs(eye.irisRight[1]-170/255)<.001)
click(300,814)
assert(project():find('eyeStyle=15',1,true) and project():find('eyeStyleRight=30',1,true) and project():find('irisRight=AABBCC',1,true))
click(280,30);_,eye=has('olhos','Retrato');assert(eye and eye.eyeStyle==2)
click(400,30);_,eye=has('olhos','corpo_inteiro');assert(eye and eye.eyeStyle==15 and eye.eyeStyleRight==30)
clickLabel('Iris');clickLabel('Principal / ambos');clickLabel('Classicos');clickLabel('Plano');_,eye=has('olhos','corpo_inteiro');assert(eye and eye.eyeStyle==0)
-- Reorganised effects can be enabled, disabled without losing values, and reset.
click(1145,30);clickLabel('Suave');local _,body=has('corpos','corpo_inteiro')
assert(body and body.strength==.65 and body.gloss==.35 and body.castStrength==.40 and body.castHair==1)
clickLabel('Sem efeitos');_,body=has('corpos','corpo_inteiro');assert(body and body.strength==0 and body.gloss==0)
clickLabel('Com efeitos');_,body=has('corpos','corpo_inteiro');assert(body and body.strength==.65)
clickLabel('Cartoon');_,body=has('corpos','corpo_inteiro');assert(body and body.cel==.85)
clickLabel('Pele');clickLabel('Sortear distribuicao');click(300,814);assert(project():find('freckles=28',1,true))
clickLabel('Contornos');clickLabel('Cor unica');_,body=has('corpos','corpo_inteiro');assert(body and body.lineMode==1)
clickLabel('Cor da peca');clickLabel('Sem efeitos');clickLabel('Cor do contorno');love.textinput('18A040');frame()
_,body=has('corpos','corpo_inteiro');assert(body.lineMode==1 and math.abs(body.lineColor[2]-160/255)<.001)
clickLabel('Texturas');clickLabel('Jeans');local _,cloth=has('roupas/completas','corpo_inteiro');assert(cloth.textureStyle==2)
click(880,30);click(1155,65+8*43);local _,second=has('roupas/completas','corpo_inteiro');assert(second and second.textureStyle==0 and second.path:find('002.png',1,true))
click(1145,30);clickLabel('Cetim');_,second=has('roupas/completas','corpo_inteiro');assert(second.textureStyle==4)
click(880,30);click(1040,65+8*43);_,cloth=has('roupas/completas','corpo_inteiro');assert(cloth and cloth.textureStyle==2 and cloth.path:find('001.png',1,true))
click(1145,30)
clickLabel('Rosto');clickLabel('Corpo / pele');clickLabel('Grao fino');_,body=has('corpos','corpo_inteiro');assert(body.textureStyle==1)
clickLabel('Cabelos');clickLabel('Cabelo frente');clickLabel('Mechas curvas');local _,hair=has('cabelos/frente','corpo_inteiro');assert(hair.textureStyle==2);local _,back=has('cabelos/atras','corpo_inteiro');assert(back.textureStyle==0);clickLabel('Cabelo atras');clickLabel('Fios desenhados');_,back=has('cabelos/atras','corpo_inteiro');assert(back.textureStyle==1);_,hair=has('cabelos/frente','corpo_inteiro');assert(hair.textureStyle==2)
clickLabel('Sem efeitos');_,body=has('corpos','corpo_inteiro');assert(body.textureStyle==0)
clickLabel('Com efeitos');_,body=has('corpos','corpo_inteiro');assert(body.textureStyle==1)
click(300,814);assert(project():find('tex9p1Texture=2',1,true) and project():find('tex1p1Texture=1',1,true))
assert(project():find('tex9p2Texture=4',1,true))
click(450,814);_,cloth=has('roupas/completas','corpo_inteiro');assert(cloth.textureStyle==2)
click(880,30);click(1155,65+8*43);_,second=has('roupas/completas','corpo_inteiro');assert(second.textureStyle==4)
click(1040,65+8*43);click(1145,30)

mx,my=1000,450;love.wheelmoved(0,-20);frame();clickLabel('Remover todas as texturas');_,body=has('corpos','corpo_inteiro');assert(body.textureStyle==0)
clickLabel('Opcoes');clickLabel('Ver PNG original');clickLabel('Com efeitos');_,body=has('corpos','corpo_inteiro');assert(body and body.strength==.75)
clickLabel('Restaurar somente os efeitos');_,body=has('corpos','corpo_inteiro');assert(body and body.strength==0 and body.gloss==0 and body.cel==0)
-- Manual masks are editable, coexist with automatic effects and survive save/load.
clickLabel('Pintar')
clickLabel('Corpo')
love.mousepressed(400,300,1);love.mousemoved(435,310,35,10);love.mousereleased(435,310,1);frame()
_,body=has('corpos','corpo_inteiro');assert(body.manualShadow[1]==1 and body.manualShadow[2]==2)
local _,other=has('cabelos/frente','corpo_inteiro');assert(other.manualShadow[1]==0)
clickLabel('Luz manual');click(420,320)
_,body=has('corpos','corpo_inteiro');assert(body.manualShadow[1]==1 and body.manualLight[1]==1 and body.manualLight[2]==5)
clickLabel('Desfazer');_,body=has('corpos','corpo_inteiro');assert(body.manualLight[1]==0 and body.manualShadow[1]==1)
clickLabel('Refazer');_,body=has('corpos','corpo_inteiro');assert(body.manualLight[1]==1)
clickLabel('Sem efeitos');_,body=has('corpos','corpo_inteiro');assert(body.manualShadow[1]==0 and body.manualLight[1]==0)
clickLabel('Com efeitos');_,body=has('corpos','corpo_inteiro');assert(body.manualShadow[1]==1)
click(300,814);assert(project():find('paint1p1c1s1=',1,true) and project():find('paint1p1c2s1=',1,true))
click(280,30);_,body=has('corpos','Retrato');assert(body.manualShadow[1]==0)
click(400,30);_,body=has('corpos','corpo_inteiro');assert(body.manualShadow[1]==1)
click(450,814);_,body=has('corpos','corpo_inteiro');assert(body.manualShadow[1]==1 and body.manualLight[1]==1)
clickLabel('Limpar');clickLabel('Limpar');_,body=has('corpos','corpo_inteiro');assert(body.manualLight[1]==0 and body.manualShadow[1]==1)
print('PASS: manual painting, independent shadow/light, undo/redo, mode isolation and export/restore')
-- Legacy 09/10 style IDs are remapped and independent styles restored.
external[written['last-export.txt']]=nil;written['ultimo.txt']='part1=1\npart5=4\neyeStyle=22\neyeStyleRight=25\nhetero=1'
click(450,814);_,eye=has('olhos','Retrato');assert(eye and eye.eyeStyle==30 and eye.eyeStyleRight==33 and eye.hetero==1)
windowWidth,windowHeight=900,650;frame();mx,my=700,400;love.wheelmoved(0,-50);frame()
click(864,30);click(735,30);windowWidth,windowHeight=1200,850;frame()
print('PASS: legacy iris restoration, independent styles, reorganised effect presets, comparison and reset')
-- The random button actually changes skin in both modes and saves it.
local skinGroups={}
for g,group in ipairs(require('skin_palette').groups) do for _,hex in ipairs(group) do skinGroups[hex]=g end end
for _,mode in ipairs({'Retrato','corpo_inteiro'}) do
 click(mode=='Retrato' and 280 or 400,30)
 local got={}
 for j=1,6 do
  click(70,814);click(300,814)
  local hex=project():match('\nskin=(%x+)')
  local g=skinGroups[hex];assert(g and not got[g],mode..' missing unique skin group')
  got[g]=true
 end
 for j=1,6 do assert(got[j]) end
end
print('PASS: random button exports all six skin ranges for both catalogues')
-- Grouped color panel and the independent palette command.
local before=project()
click(969,30)
clickLabel('Sortear cores')
click(300,814)
local after=project()
assert(before:match('\nskin=(%x+)')==after:match('\nskin=(%x+)'))
for i=1,14 do
 assert(before:match('\npart'..i..'=(%d+)')==after:match('\npart'..i..'=(%d+)'))
end
assert(before:match('\nprimary=(%x+)')~=after:match('\nprimary=(%x+)'))
clickLabel('Roupa');clickLabel('Inferior 2')
clickLabel('Geral');clickLabel('Fundo')
clickLabel('Rosto');clickLabel('Pele')
windowWidth,windowHeight=900,650;frame();mx,my=700,400;love.wheelmoved(0,-12);frame()
windowWidth,windowHeight=1200,850;frame()
print('PASS: grouped color controls, only-color randomization and responsive panel')
-- Verify empty package doesn't crash on opening or exporting.
for k in pairs(fs) do fs[k]=nil end
love.load();frame();assert(#draws==0)
click(300,814)
print('PASS: both catalogues, independent hair and layer order, shoe palette, mode state, save/restore, empty package')
