local G=love.graphics
local Export=require("export")
local Paint=require("paint")
local SkinPalette=require("skin_palette")
local OutfitPalette=require("outfit_palette")
local paintPart,paintChannel,paintErase=1,1,false
local paintSize,paintSoft,paintFlow=100,.8,.65
local painting,paintHex,view=nil,nil,{}
local paintEligible={[1]=true,[2]=true,[3]=true,[4]=true,[9]=true,[10]=true,[11]=true,[12]=true,[13]=true,[14]=true}
local exportFolder,projectFolder,lastProject,folderBuffer,folderNotice
local folderDialog=false
local categories={{'Corpo','corpos',1},{'Cabelo atras','cabelos/atras',2},{'Cabelo frente','cabelos/frente',2},{'Cabelo completo','cabelos/completos',2},{'Olhos','olhos',3},{'Sobrancelhas','sobrancelhas',4},{'Boca','bocas',6},{'Nariz','narizes',0},{'Roupa completa','roupas/completas',5},{'Parte superior','roupas/superiores',5},{'Parte inferior','roupas/inferiores',5},{'Acessorio','acessorios',8},{'Meias','meias',7},{'Calcados','calcados',7}}
local names={'skin','hair','iris','brow','primary','secondary','third','accessory','blushColor','irisRight','lineColor','background','hairExtra','hairExtra2','clothWhite','shoePrimary','shoeSecondary','shoeThird','shoeDetail','upperPrimary','upperSecondary','upperThird','lowerPrimary','lowerSecondary','lowerThird','shadowColor'}
local labels={'Pele','Cabelo','Iris','Sobrancelha','Roupa 1','Roupa 2','Roupa 3','Acessorio','Rubor','Iris direita','Contornos','Fundo','Enfeite cabelo 2','Enfeite cabelo 3','Branco roupa','Calcado 1','Calcado 2','Calcado 3','Detalhe / tenis 3','Superior 1','Superior 2','Superior 3','Inferior 1','Inferior 2','Inferior 3','Cor da sombra'}
local defaults={'F2C6A8','9B6248','609AB0','79513E','BBA2D8','F5C6D3','EDE1C9','EAA1BD','D95F78','B681D4','352333','FFFFFF','FFCAEB','CAF8FF','FFFFFF','C2B1D7','F5C6D3','EDE1C9','E7A3CC','BBA2D8','F5C6D3','EDE1C9','BBA2D8','F5C6D3','EDE1C9','B0A0C6'}
local colors,selected,assets,buttons={},{},{},{}
local rawPreview=false; local zoom=1; local state={backgroundOn=0,gloss=0,cel=0,warmth=0,freckleOpacity=.55,freckleSize=1,angle=315,power=0,blush=0,spread=0.065,freckles=0,seed=42,browY=0,browFront=1,link=1,volume=0.65,eyeStyle=2,eyeStyleRight=2,effectsEnabled=1,cast=0,elevation=38,clothTexture=0,skinTexture=0,hairTexture=0,clothAmount=.45,skinAmount=.35,hairAmount=.45,textureScale=1.5,eyeShine=0.85,eyePupil=0.48,hetero=0,lineMode=0,lineTolerance=0.10,lineEyes=0,lineMouth=0}
local shader,canvas,flat,dirty=true,nil,nil,true
local previewShader
local eyeGroup='classic'
local eyePage='shape'
local eyeThumbs={}
local effectGroup='light'
local textureTarget='cloth'
local finishPanel='roupas'
local finishCategory={skin=1,backHair=2,frontHair=3,completeHair=4,eyes=5,brows=6,mouth=7,nose=8,cloth=9,upper=10,lower=11,accessory=12,socks=13,shoe=14}
local materialGroup={'skin','backHair','frontHair','completeHair','eyes','brows','mouth','nose','cloth','upper','lower','accessory','socks','shoe'}
local finishPanels={roupas={{'cloth','Roupa inteira'},{'upper','Superior'},{'lower','Inferior'},{'shoe','Calcados'},{'socks','Meias'}},cabelos={{'backHair','Cabelo atras'},{'frontHair','Cabelo frente'},{'completeHair','Cabelo completo'}},rosto={{'skin','Corpo / pele'},{'eyes','Olhos'},{'brows','Sobrancelhas'},{'mouth','Boca'},{'nose','Nariz'}},outros={{'accessory','Acessorios'}}}
local finishNames={'Texture','Amount','Scale','Shadow','Rim','Line'}
local function finishKey(group,suffix)
 local i=finishCategory[group]
 if i and selected[i] and selected[i]>0 then return 'tex'..i..'p'..selected[i]..suffix end
 return group..suffix
end
local function finishValue(group,suffix)
 local legacy=(group=='frontHair' or group=='backHair' or group=='completeHair') and 'hair' or group
 return state[finishKey(group,suffix)] or state[legacy..suffix] or (suffix=='Texture' and 0) or (suffix=='Amount' and .45) or (suffix=='Scale' and state.textureScale) or 1
end
local function clearFinishes()
 for k in pairs(state) do if k:match('^tex%d+p%d+') then state[k]=nil end end
 for _,g in ipairs({'cloth','upper','lower','shoe','skin','hair'}) do state[g..'Texture']=0;state[g..'Amount']=g=='skin' and .35 or .45;state[g..'Scale']=1.5;state[g..'Shadow']=1;state[g..'Rim']=1 end
end
local eyeColorTarget='iris'
local panelHeaderCount=0
local ninjaPalette={[30]='C9273C',[31]='B8223F',[32]='D33F48',[33]='AB94D1',[34]='DFDEED',[35]='71C8EF',[36]='EDB142',[37]='D96A35',[38]='E9C766'}
local irisStyles={
 {id=0,name='Plano',group='classic'},{id=1,name='Classico',group='classic'},{id=2,name='Degrade',group='classic'},
 {id=3,name='Cristal',group='classic'},{id=4,name='Estrela',group='classic'},{id=5,name='Felino',group='classic'},
 {id=6,name='Brilhante',group='classic'},{id=8,name='Abismo',group='classic'},{id=9,name='Galaxia',group='classic'},
 {id=10,name='Anel',group='classic'},{id=11,name='Solar',group='classic'},{id=12,name='Gelo',group='classic'},{id=13,name='Hipnose',group='classic'},
 {id=14,name='Eclipse',group='fantasy'},{id=15,name='Vortice',group='fantasy'},{id=16,name='Selo astral',group='fantasy'},
 {id=17,name='Oraculo',group='fantasy'},{id=18,name='Fenda',group='fantasy'},{id=19,name='Prisma',group='fantasy'},
 {id=20,name='Runas',group='fantasy'},{id=21,name='Aurora',group='fantasy'},
 {id=22,name='Shoujo',group='anime'},{id=23,name='Anime classico',group='anime'},{id=24,name='Magico',group='anime'},
 {id=25,name='Sombrio',group='anime'},{id=26,name='Divino',group='anime'},{id=27,name='Retro',group='anime'},
 {id=28,name='Demonio',group='anime'},{id=29,name='Kawaii',group='anime'},
 {id=30,name='Sharingan',group='ninja'},{id=31,name='Mangekyo I',group='ninja'},{id=32,name='Mangekyo II',group='ninja'},
 {id=33,name='Rinnegan',group='ninja'},{id=34,name='Byakugan',group='ninja'},{id=35,name='Tenseigan',group='ninja'},
 {id=36,name='Modo Sabio',group='ninja'},{id=37,name='Kurama',group='ninja'},{id=38,name='Seis Caminhos',group='ninja'}
}
-- ID 7 remains supported only for older saved projects (legacy heart style).
local mode='Retrato'
local modeStates={}
local function copy(t) local r={} for k,v in pairs(t) do r[k]=v end return r end
local function full() return mode=='corpo_inteiro' end
local tab=1; local colorIndex=1; local hsv={0,0,1}; local function toHSV(c) local r,g,b=unpack(c); local v=math.max(r,g,b); local d=v-math.min(r,g,b); local h=0; if d>0 then if v==r then h=((g-b)/d)%6 elseif v==g then h=(b-r)/d+2 else h=(r-g)/d+4 end end; return {h/6,v==0 and 0 or d/v,v} end; local function fromHSV(h,s,v) local function f(n) local k=(n+h*6)%6; return v-v*s*math.max(0,math.min(k,4-k,1)) end; return string.format("%02X%02X%02X",math.floor(f(5)*255+.5),math.floor(f(3)*255+.5),math.floor(f(1)*255+.5)) end; local status=''; local hexEdit=nil; local hexBuffer=''; local font; local scroll=0; local maxScroll=0; local panelTop,panelBottom=0,0; local panX,panY=0,0; local panning=false
local function rgb(s) s=(s..'000000'):sub(1,6); return {tonumber(s:sub(1,2),16)/255,tonumber(s:sub(3,4),16)/255,tonumber(s:sub(5,6),16)/255} end
local function reset(preservePaint) if preservePaint~=true then Paint.clearMode(mode) end;clearFinishes();state.cast=0;for i,n in ipairs(names) do colors[n]=defaults[i] end; for i=1,#categories do selected[i]=0 end; for _,i in ipairs({1,4,5,6,7,8,9,14}) do selected[i]=#assets[i]>0 and 1 or 0 end; zoom=1;panX=0;panY=0;rawPreview=false;state.backgroundOn=0;state.gloss=0;state.cel=0;state.warmth=0;state.freckleOpacity=.55;state.freckleSize=1;state.elevation=38;state.clothTexture=0;state.skinTexture=0;state.hairTexture=0;state.clothAmount=.45;state.skinAmount=.35;state.hairAmount=.45;state.textureScale=1.5;state.lineMode=0;state.lineTolerance=.10;state.lineEyes=0;state.lineMouth=0;state.eyeStyle=2;state.eyeStyleRight=2;state.effectsEnabled=1;state.eyeShine=.85;state.eyePupil=.48;state.hetero=0;state.power=0;state.volume=.65;state.angle=315;state.spread=.065;state.seed=42;state.blush=0;state.freckles=0;state.browY=0;state.link=1;state.browFront=1;dirty=true end
local function choose(i,d) local n=#assets[i]; if n==0 then return end; if i==1 then selected[i]=(selected[i]-1+d)%n+1 else selected[i]=(selected[i]+d)%(n+1) end; if selected[i]>0 then if i==4 then selected[2]=0;selected[3]=0 elseif i==2 or i==3 then selected[4]=0 elseif i==9 then selected[10]=0;selected[11]=0 elseif i==10 or i==11 then selected[9]=0 end end; dirty=true end
local portraitEyes={{{0,0,1,1},{0,0,1,1}},{{0,0,1,1},{1148,786,1262,919}},{{828,786,938,917},{0,0,1,1}},{{833,788,945,918},{1149,785,1263,918}},{{828,786,938,917},{1152,783,1262,915}}}
local wholeEyes={{{0,0,1,1},{0,0,1,1}},{{0,0,1,1},{972,478,1030,547}},{{799,479,857,548},{0,0,1,1}},{{801,481,859,549},{965,480,1024,548}},{{800,481,857,549},{968,479,1025,548}}}
-- Approximate category surface bounds used only for procedural illumination.
local portraitBounds={
 [1]={.522,.582,.270,.418},[2]={.519,.463,.378,.372},[3]={.521,.471,.217,.331},[4]={.525,.469,.282,.409},
 [9]={.523,.776,.328,.224},[10]={.520,.780,.226,.159},[11]={.520,.949,.149,.051}
}
local wholeBounds={
 [1]={.455,.529,.184,.411},[2]={.453,.277,.200,.197},[3]={.458,.281,.113,.169},[4]={.457,.327,.150,.270},
 [9]={.455,.568,.170,.238},[10]={.456,.500,.151,.180},[11]={.455,.645,.133,.120},[14]={.456,.895,.077,.064}
}
local function releaseImages()
 for i,list in ipairs(assets) do
  for j,a in ipairs(list) do
   if a.img and j~=selected[i] then
    a.img:release(); a.img=nil
    
   end
  end
 end
end
local function getPartImage(i)
 local a=assets[i] and assets[i][selected[i]]
 if not a then return nil end
 if not a.img then
  a.img=G.newImage(a.path)
  assert(a.img:getWidth()==2000 and a.img:getHeight()==2000,'PNG precisa ter 2000 x 2000: '..a.path)
  a.img:setFilter('nearest','nearest')
 end
 return a.img
end
local function drawPart(i)
 local img=getPartImage(i);if not img then return end
 if rawPreview then G.setShader(); G.draw(img,0,0); return end
 G.setShader(shader)
 local kind=categories[i][3]
 shader:send('kind',kind); shader:send('linePart',i)
 shader:send('pairedShoe',full() and i==14 and selected[i]==3 and 1 or 0)
 local material=materialGroup[i]
 shader:send('lineMode',state.effectsEnabled==1 and finishValue(material,'Line')>0.5 and state.lineMode or 0)
 shader:send('textureStyle',material and state.effectsEnabled==1 and finishValue(material,'Texture') or 0)
 shader:send('textureAmount',material and finishValue(material,'Amount') or 0)
 shader:send('textureScale',material and finishValue(material,'Scale') or 1.5)
 shader:send('partShadow',material and finishValue(material,'Shadow') or 1)
 shader:send('partRim',material and finishValue(material,'Rim') or 1)
 for channel=1,2 do
  local e=state.effectsEnabled==1 and Paint.get(mode,i,selected[i],channel,false)
  local mask=e and Paint.mask(e)
  local prefix=channel==1 and 'manualShadow' or 'manualLight'
  shader:send(prefix..'Mask',mask or flat)
  shader:send(prefix..'Color',rgb(e and e.color or 'FFFFFF'))
  shader:send(prefix..'Settings',{mask and 1 or 0,e and e.blend or 1,e and e.opacity or 0,e and e.blur or 0})
 end
 -- Front hair and clothing alpha masks cast a translated 2D shadow only
 -- onto lower, eligible receiving layers. Rendering order stays body first.
 local hair=(kind==1 or kind==5) and (getPartImage(4) or getPartImage(3)) or nil
 local garment=kind==1 and (getPartImage(9) or getPartImage(11)) or nil
 local upper=(kind==1 or i==11) and getPartImage(10) or nil
 shader:send('hairCaster',hair or flat);shader:send('castHair',hair and 1 or 0)
 shader:send('garmentCaster',garment or flat);shader:send('castGarment',garment and 1 or 0)
 shader:send('upperCaster',upper or flat);shader:send('castUpper',upper and 1 or 0)
 local prefix=full() and (i==10 and 'upper' or i==11 and 'lower' or kind==7 and 'shoe') or nil
 for _,n in ipairs({'primary','secondary','third'}) do
  local key=prefix and prefix..n:sub(1,1):upper()..n:sub(2) or n
  if kind==8 then key='accessory' end
  shader:send(n,rgb(colors[key]))
 end
 -- The grey marker on these shorts is the turned-up fabric, not a separate fabric.
 shader:send('fold',full() and i==11 and selected[i]<=2 and 1 or 0)
 if i==5 then
  local bounds=(full() and wholeEyes or portraitEyes)[selected[i]] or {{0,0,1,1},{0,0,1,1}}
  for j,b in ipairs(bounds) do shader:send(j==1 and 'eyeLeftBox' or 'eyeRightBox',{(b[1]+b[3])/4000,(b[2]+b[4])/4000,(b[3]-b[1])/4000,(b[4]-b[2])/4000}) end
 end
 shader:send('partBox',(full() and wholeBounds or portraitBounds)[i] or {.5,.5,.5,.5}); G.draw(img,0,0)
end
local function render()
 if not dirty then return end; dirty=false; releaseImages(); G.push('all'); G.setCanvas(canvas); G.setBlendMode('alpha','alphamultiply'); if state.backgroundOn==1 then local c=rgb(colors.background); G.clear(c[1],c[2],c[3],1) else G.clear(0,0,0,0) end; G.setColor(1,1,1,1); G.setShader(shader); for _,n in ipairs(names) do if n~='background' and shader:hasUniform(n) then shader:send(n,rgb(n=='brow' and state.link==1 and colors.hair or colors[n])) end end; local fx=state.effectsEnabled==1 and 1 or 0; for _,k in ipairs({'gloss','cel','warmth'}) do shader:send(k,state[k]*fx) end; shader:send('castStrength',state.cast*fx); local a,e=math.rad(state.angle),math.rad(state.elevation); shader:send('lightDir',{math.cos(a)*math.cos(e),math.sin(a)*math.cos(e),math.sin(e)}); shader:send('strength',state.power*fx); shader:send('volume',state.volume); shader:send('blush',state.blush*fx); shader:send('spread',state.spread); shader:send('eyeStyle',state.eyeStyle); shader:send('eyeStyleRight',state.eyeStyleRight); shader:send('eyeShine',state.eyeShine); shader:send('eyePupil',state.eyePupil); shader:send('hetero',state.hetero); for _,k in ipairs({'lineMode','lineTolerance','lineEyes','lineMouth'}) do shader:send(k,k=='lineMode' and state[k]*fx or state[k]) end;
 shader:send('previewMode',0); shader:send('fullBody',full() and 1 or 0); shader:send('faceCenter',full() and {.455,.25} or {.522,.385}); shader:send('faceHalf',full() and {.15,.145} or {.24,.245});
 -- The author's artwork is aligned to the body-first layering convention.
 drawPart(1); drawPart(2); drawPart(13); drawPart(11); drawPart(10); drawPart(9); drawPart(14); G.setShader();
 if not rawPreview and state.effectsEnabled==1 and state.freckles>0 then local r=love.math.newRandomGenerator(state.seed); local c=rgb(colors.skin); for j=1,state.freckles do local side=j%2==0 and 1 or -1; local dx=(r:random()+r:random()-1)*85; local dy=(r:random()+r:random()-1)*35; local x=(full() and 910 or 1044)+side*(full() and 91 or 140)+dx*(full() and .65 or 1); local y=(full() and 560 or 940)+dy*(full() and .65 or 1); G.setColor(c[1]*.53,c[2]*.40,c[3]*.32,(.18+r:random()*.32)*state.freckleOpacity/.55); local radius=(1.2+r:random()*2.8)*state.freckleSize; G.ellipse('fill',x,y,radius,radius*(.65+r:random()*.35)) end end
 G.setColor(1,1,1,1); G.setShader(shader); drawPart(5); drawPart(7); drawPart(8); if state.browFront==0 then drawPart(6) end; drawPart(3); drawPart(4); if state.browFront==1 then drawPart(6) end; drawPart(12); G.setShader();

 G.setCanvas(); G.pop()
end
local function scan()
 assets={}
 for i,c in ipairs(categories) do
  assets[i]={}
  local dir='assets/'..mode..'/'..c[2]
  local files=love.filesystem.getInfo(dir) and love.filesystem.getDirectoryItems(dir) or {}
  table.sort(files)
  for _,f in ipairs(files) do if f:lower():match('%.png$') then
   table.insert(assets[i],{path=dir..'/'..f,normalPath='generated/'..mode..'/'..c[2]..'/'..f})
  end end
 end
end
local function switchMode(target)
 if target==mode then return end
 modeStates[mode]={selected=copy(selected),colors=copy(colors),state=copy(state),zoom=zoom,panX=panX,panY=panY,rawPreview=rawPreview}
 for i=1,#categories do selected[i]=0 end
 releaseImages()
 mode=target; scan(); reset(true)
 local snapshot=modeStates[mode]
 if snapshot then
  selected,colors,state=copy(snapshot.selected),copy(snapshot.colors),copy(snapshot.state)
  zoom,panX,panY,rawPreview=snapshot.zoom,snapshot.panX,snapshot.panY,snapshot.rawPreview
 end
 if not full() then colorIndex=math.min(colorIndex,12) end
 scroll=0; hexEdit=nil; dirty=true
 status=#assets[1]==0 and 'Instale o pacote privado de artes na pasta do projeto.' or ''
end
local function setFolder(path)
 local ok,e=Export.check(path)
 if not ok then folderNotice='Nao foi possivel usar a pasta: '..tostring(e);return false end
 exportFolder=path;lastProject=nil
 love.filesystem.write('export-folder.txt',path)
 love.filesystem.write('last-export.txt','')
 folderDialog=false;love.keyboard.setTextInput(false)
 status='Pasta de saida: '..path;return true
end
local function openFolderDialog()
 folderBuffer=exportFolder or projectFolder or '';folderNotice='';folderDialog=true;hexEdit=nil;panning=false
 love.keyboard.setTextInput(true)
end
local function closeFolderDialog()
 folderDialog=false;love.keyboard.setTextInput(false)
end
local function save()
 if #assets[1]==0 then status='Instale primeiro o pacote de artes.';return end
 if not exportFolder then openFolderDialog();return end
 local lines={'mode='..mode,'format=15'}
 for _,line in ipairs(Paint.serialize(mode)) do lines[#lines+1]=line end
 for i,v in ipairs(selected) do lines[#lines+1]='part'..i..'='..v end
 for k,v in pairs(colors) do lines[#lines+1]=k..'='..v end
 for k,v in pairs(state) do lines[#lines+1]=k..'='..v end
 local data,encoded
 local ok,err=pcall(function()
  render();data=canvas:newImageData()
  data:mapPixel(function(x,y,r,g,b,a) if a>0 then return math.min(r/a,1),math.min(g/a,1),math.min(b/a,1),a end return 0,0,0,0 end)
  encoded=data:encode('png')
  local png,txt=Export.save(exportFolder,os.date('%Y%m%d_%H%M%S'),encoded:getString(),table.concat(lines,'\n'))
  if not png then error(txt or 'Falha ao gravar',0) end
  lastProject=txt;love.filesystem.write('last-export.txt',txt)
  status='Salvo: '..png
 end)
 if encoded then encoded:release() end;if data then data:release() end
 if not ok then status='Erro ao salvar: '..tostring(err)..' | Use Definir pasta.' end
end
local function loadLast() local s=lastProject and Export.read(lastProject) or love.filesystem.read('ultimo.txt'); if not s then status='Nenhum projeto salvo.';return end; local legacy=not s:match('^mode='); local target=s:match('^mode=([^\n]+)') or 'Retrato'; if target=='Retrato' or target=='corpo_inteiro' then switchMode(target) end; reset();for k,v in s:gmatch('([%w]+)=([^\n]+)') do local i=tonumber(k:match('^part(%d+)$')); if i and assets[i] then selected[i]=math.max(0,math.min(#assets[i],math.floor(tonumber(v) or 0))) elseif colors[k] and v:match('^%x%x%x%x%x%x$') then colors[k]=v elseif state[k]~=nil and tonumber(v) then state[k]=tonumber(v)
 elseif tonumber(v) then
  local c,id,suffix=k:match('^tex(%d+)p(%d+)(%a+)$');c,id=tonumber(c),tonumber(id)
  if c and c>=1 and c<=#categories and id and id>=1 and assets[c] and id<=#assets[c] then
   local n=tonumber(v)
   if suffix=='Texture' then state[k]=math.max(0,math.min(6,math.floor(n+.5)))
   elseif suffix=='Amount' or suffix=='Shadow' or suffix=='Rim' or suffix=='Line' then state[k]=math.max(0,math.min(1,n))
   elseif suffix=='Scale' then state[k]=math.max(.7,math.min(3,n)) end
  end
 end end; if not s:find('part3=',1,true) and selected[2]>0 then selected[3]=math.min(selected[2],#assets[3]) end; if #assets[1]>0 and selected[1]==0 then selected[1]=1 end;rawPreview=false; if not s:find('effectsEnabled=',1,true) then state.effectsEnabled=1 end; if not s:find('eyeStyleRight=',1,true) then state.eyeStyleRight=state.eyeStyle end; if legacy then if state.eyeStyle>=14 then state.eyeStyle=state.eyeStyle+8 end; if state.eyeStyleRight>=14 then state.eyeStyleRight=state.eyeStyleRight+8 end end; state.eyeStyle=math.max(0,math.min(38,math.floor(state.eyeStyle+.5))); state.eyeStyleRight=math.max(0,math.min(38,math.floor(state.eyeStyleRight+.5))); state.eyePupil=math.max(.15,math.min(.85,state.eyePupil)); state.eyeShine=math.max(0,math.min(1,state.eyeShine)); for _,k in ipairs({'clothTexture','skinTexture','hairTexture','clothAmount','skinAmount','hairAmount','textureScale','elevation'}) do
 local fallback=({clothTexture=0,skinTexture=0,hairTexture=0,clothAmount=.45,skinAmount=.35,hairAmount=.45,textureScale=1.5,elevation=38})[k]
 local v=s:match('\n'..k..'=([^\n]+)');state[k]=tonumber(v) or fallback
 end; for _,k in ipairs({'clothTexture','skinTexture','hairTexture'}) do state[k]=math.max(0,math.min(3,math.floor(state[k]+.5))) end
 for _,k in ipairs({'clothAmount','skinAmount','hairAmount'}) do state[k]=math.max(0,math.min(1,state[k])) end
 Paint.deserialize(mode,s,function(p,id)return paintEligible[p] and assets[p] and id>=1 and id<=#assets[p] end);state.cast=math.max(0,math.min(1,state.cast));state.textureScale=math.max(.7,math.min(3,state.textureScale));state.elevation=math.max(15,math.min(85,state.elevation));dirty=true;status=#assets[1]==0 and 'Pacote de artes deste modo nao instalado.' or 'Projeto restaurado.' end
local function randomColors()
 local label=OutfitPalette.apply(colors,love.math.random,mode)
 rawPreview=false;dirty=true;status='Paleta: '..label
end
local function randomize()
 colors.skin=SkinPalette.next(mode,love.math.random)
 for i=1,#categories do selected[i]=#assets[i]>0 and love.math.random(#assets[i]) or 0 end
 if love.math.random(2)==1 then selected[4]=0 else selected[2]=0;selected[3]=0 end
 if love.math.random(2)==1 then selected[9]=0 else selected[10]=0;selected[11]=0 end
 randomColors()
end
function love.load()
 projectFolder=love.filesystem.getSource and love.filesystem.getSource() or nil
 if projectFolder and projectFolder:lower():match('%.love$') then projectFolder=love.filesystem.getSourceBaseDirectory() end
 local configured=love.filesystem.read('export-folder.txt')
 exportFolder=Export.valid(configured) and configured or (Export.valid(projectFolder) and projectFolder or nil)
 local previous=love.filesystem.read('last-export.txt')
 lastProject=Export.valid(previous) and previous or nil
 G.setDefaultFilter('linear','linear'); font=G.newFont(15); G.setFont(font)
 scan()
 local d=love.image.newImageData(1,1); d:setPixel(0,0,.5,.5,1,1); flat=G.newImage(d);Paint.init(flat)
 shader=G.newShader('shaders/paint.glsl'); previewShader=G.newShader('shaders/paint.glsl'); canvas=G.newCanvas(2000,2000); reset()
 if #assets[1]==0 then status='Instale o pacote privado de artes na pasta do projeto.' end
end
-- Compact desktop controls: flat surfaces, restrained accent, no decorative cards.
local function button(x,y,w,h,text,fn,active,style)
 local mx,my=love.mouse.getPosition()
 local hover=mx>=x and mx<=x+w and my>=y and my<=y+h
 if style=='tab' then
  if active or hover then G.setColor(active and .20 or .17,active and .23 or .19,active and .26 or .21);G.rectangle('fill',x,y,w,h) end
  if active then G.setColor(.45,.72,.77);G.rectangle('fill',x,y+h-3,w,3) end
 elseif style=='primary' then
  G.setColor(hover and .26 or .19,hover and .49 or .40,hover and .54 or .45);G.rectangle('fill',x,y,w,h,2,2)
 else
  G.setColor(active and .22 or hover and .21 or .155,active and .32 or hover and .23 or .17,active and .35 or hover and .25 or .185)
  G.rectangle('fill',x,y,w,h,2,2)
  G.setColor(active and .46 or .27,active and .70 or .29,active and .73 or .31)
  G.rectangle('line',x+.5,y+.5,w-1,h-1,2,2)
 end
 G.setColor(.91,.93,.94);G.printf(text,x,y+(h-15)/2,w,'center')
 buttons[#buttons+1]={x,y,w,h,fn}
end
local function enableEffects()
 rawPreview=false;state.effectsEnabled=1;dirty=true
end
local function colorChanged(n)
 if n=='brow' then state.link=0
 elseif n=='irisRight' then state.hetero=1
 elseif n=='lineColor' then state.lineMode=1;enableEffects()
 elseif n=='shadowColor' then if state.power==0 and state.cel==0 and state.cast==0 then state.cel=.65 end;enableEffects()
 elseif n=='blushColor' then if state.blush==0 then state.blush=.65 end;enableEffects() end
 dirty=true
end
local function slider(x,y,w,label,key,min,max,step)
 local value=state[key]
 local suffix=(key=='angle' or key=='elevation') and string.format('%d graus',value) or step==1 and string.format('%d',value) or (min==0 and max==1 or min==-1 and max==1) and string.format('%d%%',math.floor(value*100+.5)) or string.format('%.2f',value)
 G.setColor(.89,.90,.96);G.print(label,x,y);G.setColor(.60,.76,.80);G.printf(suffix,x,y,w,'right')
 local t=math.max(0,math.min(1,(value-min)/(max-min)))
 G.setColor(.24,.27,.29);G.rectangle('fill',x,y+25,w,7,4,4)
 G.setColor(.34,.59,.65);G.rectangle('fill',x,y+25,w*t,7,4,4)
 G.setColor(.69,.85,.87);G.circle('fill',x+w*t,y+28.5,7)
 buttons[#buttons+1]={x,y+17,w,25,function(mx)
  local v=min+(max-min)*math.max(0,math.min(1,(mx-x)/w))
  state[key]=step and math.floor(v/step+.5)*step or v
  if key~='eyePupil' and key~='eyeShine' then
   enableEffects()
   if (key=='angle' or key=='volume' or key=='elevation') and state.power==0 then state.power=.65 end
   if key=='spread' and state.blush==0 then state.blush=.65 end
   if (key=='freckleOpacity' or key=='freckleSize') and state.freckles==0 then state.freckles=28 end
   if key=='lineTolerance' and state.lineMode==0 then state.lineMode=1 end
  else rawPreview=false;dirty=true end
 end,true}
end
local function eyeSection(x,y,label)
 G.setColor(.70,.78,.81);G.print(label,x,y)
 return y+25
end
local function irisCard(x,y,w,h,style)
 if y+h<panelTop or y>panelBottom then return end
 local mx,my=love.mouse.getPosition()
 local hover=mx>=x and mx<=x+w and my>=y and my<=y+h
 local active=(eyeColorTarget=='irisRight' and state.eyeStyleRight or state.eyeStyle)==style.id
 G.setColor(active and .24 or hover and .20 or .145,active and .18 or .16,active and .38 or .24)
 G.rectangle('fill',x,y,w,h,8,8)
 G.setColor(active and .75 or .33,active and .61 or .29,active and .98 or .43)
 G.rectangle('line',x+.5,y+.5,w-1,h-1,8,8)
 G.setColor(1,1,1)
 G.setShader(previewShader)
 previewShader:send('previewMode',2);previewShader:send('iris',rgb(not active and ninjaPalette[style.id] or colors[eyeColorTarget]))
 previewShader:send('eyeStyle',style.id);previewShader:send('eyeShine',state.eyeShine);previewShader:send('eyePupil',state.eyePupil)
 G.draw(flat,x+(w-44)/2,y+5,0,44,44)
 G.setShader()
 G.setColor(.95,.94,1);G.printf(style.name,x+1,y+50,w-2,'center')
 if active then G.setColor(.78,.66,1);G.circle('fill',x+w-8,y+8,3) end
 buttons[#buttons+1]={x,y,w,h,function()
  if ninjaPalette[style.id] and not active then colors[eyeColorTarget]=ninjaPalette[style.id] end
  if eyeColorTarget=='irisRight' then state.eyeStyleRight=style.id;state.hetero=1 else state.eyeStyle=style.id;if state.hetero==0 then state.eyeStyleRight=style.id end end;rawPreview=false;dirty=true
  -- The first shape has no iris. Reveal the style using an open-eye shape.
  if selected[5]<=1 and #assets[5]>=2 then selected[5]=math.min(4,#assets[5]);status='Formato com iris selecionado para visualizar o estilo.' end
 end}
end
-- Each thumbnail crops the actual artist-owned layer, not a substitute eye.
local function eyeThumbnail(a)
 if not eyeThumbs[a.path] then
  local x,y,w,h=740,735,610,220
  if full() then x,y,w,h=740,445,350,135 end
  local src=love.image.newImageData(a.path)
  local crop=love.image.newImageData(w,h)
  crop:paste(src,0,0,x,y,w,h)
  eyeThumbs[a.path]=G.newImage(crop)
  src:release();crop:release()
 end
 return eyeThumbs[a.path]
end
local function eyeShapeCard(x,y,w,h,i)
 if y+h<panelTop or y>panelBottom then return end
 local labels={'Fechados','Piscada 1','Piscada 2','Abertos','Alternativo'}
 local active=selected[5]==i
 button(x,y,w,h,'',function()selected[5]=i;dirty=true end,active)
 G.setColor(rgb(colors.skin));G.rectangle('fill',x+6,y+6,w-12,52,5,5)
 if i>0 then
  local img=eyeThumbnail(assets[5][i])
  local scale=math.min((w-20)/img:getWidth(),46/img:getHeight())
  G.setColor(1,1,1);G.draw(img,x+(w-img:getWidth()*scale)/2,y+32-img:getHeight()*scale/2,0,scale)
 else
  G.setColor(.35,.25,.26);G.printf('—',x,y+23,w,'center')
 end
 G.setColor(.95,.94,1);G.printf(i==0 and 'Sem olhos' or (labels[i] or 'Formato '..i),x+3,y+64,w-6,'center')
end
local function drawEyes(x,y)
 for j,p in ipairs({{'shape','Formato'},{'iris','Iris'},{'settings','Ajustes'}}) do
  local key=p[1];button(x+(j-1)*107,y,100,34,p[2],function()eyePage=key;scroll=0;hexEdit=nil end,eyePage==key)
 end
 y=y+46
 if eyePage=='shape' then
  y=eyeSection(x,y,'Escolha o desenho dos olhos')
  local n=#assets[5]
  if n==0 then G.setColor(.7,.72,.78);G.print('Nenhum arquivo de olhos instalado.',x,y);return y+28 end
  for i=0,n do eyeShapeCard(x+(i%2)*160,y+math.floor(i/2)*92,153,85,i) end
  y=y+math.ceil((n+1)/2)*92+8
  button(x,y,314,34,'Personalizar iris',function()eyePage='iris';scroll=0 end)
  return y+44
 end
 y=eyeSection(x,y,'Olho a editar')
 button(x,y,153,32,'Principal / ambos',function()eyeColorTarget='iris';hexEdit=nil end,eyeColorTarget=='iris')
 button(x+161,y,153,32,'Olho direito',function()eyeColorTarget='irisRight';state.hetero=1;hexEdit=nil;dirty=true end,eyeColorTarget=='irisRight')
 y=y+42
 if eyePage=='iris' then
 y=eyeSection(x,y,'Galeria de iris')
 for j,g in ipairs({{'classic','Classicos'},{'anime','Anime'},{'fantasy','Fantasia'},{'ninja','Ninja'}}) do
  local key=g[1];button(x+(j-1)*80,y,76,30,g[2],function()eyeGroup=key end,eyeGroup==key)
 end
 y=y+39
 local list={}
 for _,style in ipairs(irisStyles) do if eyeGroup=='all' or style.group==eyeGroup then list[#list+1]=style end end
 local columns=3;local cw=100;local ch=75;local gap=7
 for i,style in ipairs(list) do
  irisCard(x+((i-1)%columns)*(cw+gap),y+math.floor((i-1)/columns)*(ch+gap),cw,ch,style)
 end
 y=y+math.ceil(#list/columns)*(ch+gap)+6
 return y
 end
 y=eyeSection(x,y,'Cor dos olhos')
 local suggested=ninjaPalette
 local styleId=eyeColorTarget=='irisRight' and state.eyeStyleRight or state.eyeStyle
 if suggested[styleId] then
  button(x,y,314,31,'Usar cor sugerida',function()colors[eyeColorTarget]=suggested[styleId];hexEdit=nil;dirty=true end)
  y=y+38
 end
 button(x,y,153,33,'Esquerdo  #'..colors.iris,function()eyeColorTarget='iris';hexEdit='iris';hexBuffer='';love.keyboard.setTextInput(true) end,eyeColorTarget=='iris')
 button(x+161,y,153,33,'Direito  #'..colors.irisRight,function()eyeColorTarget='irisRight';state.hetero=1;hexEdit='irisRight';hexBuffer='';love.keyboard.setTextInput(true);dirty=true end,eyeColorTarget=='irisRight')
 y=y+38
 if hexEdit=='iris' or hexEdit=='irisRight' then
  G.setColor(.72,.84,.86);G.print('Digite HEX: '..hexBuffer..'_',x,y);y=y+24
 end
 local presets={'7B4D38','A96E39','78B5C7','68AA83','9669CB','CE445B','C8C9D9','283248'}
 for i,c in ipairs(presets) do
  local preset=c;local xx=x+(i-1)*39
  button(xx,y,35,30,'',function()colors[eyeColorTarget]=preset;if eyeColorTarget=='irisRight' then state.hetero=1 end;hexEdit=nil;dirty=true end,colors[eyeColorTarget]==c)
  G.setColor(rgb(c));G.rectangle('fill',xx+6,y+5,23,20,4,4)
 end
 y=y+39
 button(x,y,314,32,state.hetero==1 and 'Olhos independentes: SIM' or 'Olhos independentes: NAO',function()state.hetero=1-state.hetero;if state.hetero==0 then eyeColorTarget='iris' end;dirty=true end,state.hetero==1)
 y=y+41
 button(x,y,314,32,'Cor personalizada (seletor completo)',function()tab=2;scroll=0;colorIndex=eyeColorTarget=='irisRight' and 10 or 3;hexEdit=nil end)
 y=y+45
 y=eyeSection(x,y,'Pupila e reflexos')
 slider(x,y,310,'Tamanho da pupila','eyePupil',.15,.85);y=y+61
 slider(x,y,310,'Intensidade dos reflexos','eyeShine',0,1);y=y+61
 button(x,y,314,32,state.lineEyes==1 and 'Recolorir contorno: SIM' or 'Recolorir contorno: NAO',function()state.lineEyes=1-state.lineEyes;if state.lineEyes==1 and state.lineMode==0 then state.lineMode=1 end;enableEffects()end)
 y=y+44
 button(x,y,314,32,'Restaurar apenas os olhos',function()
  state.eyeStyle=2;state.eyeStyleRight=2;state.eyePupil=.48;state.eyeShine=.85;state.hetero=0;state.lineEyes=0
  colors.iris=defaults[3];colors.irisRight=defaults[10];eyeColorTarget='iris';hexEdit=nil;dirty=true
 end)
 return y+42
end
local function resetEffects()
 Paint.clearMode(mode);clearFinishes();state.cast=0;colors.shadowColor=defaults[#defaults]
 state.power=0;state.volume=.65;state.angle=315;state.gloss=0;state.cel=0;state.warmth=0
 state.blush=0;state.spread=.065;state.freckles=0;state.freckleOpacity=.55;state.freckleSize=1
 state.elevation=38;state.clothTexture=0;state.skinTexture=0;state.hairTexture=0;state.clothAmount=.45;state.skinAmount=.35;state.hairAmount=.45;state.textureScale=1.5;state.lineMode=0;state.lineTolerance=.10;state.lineEyes=0;state.lineMouth=0
 enableEffects()
end
local function lightPreset(which)
 state.angle=315;state.elevation=38;state.volume=.8;state.warmth=0
 if which=='flat' then state.power=0;state.gloss=0;state.cel=0;state.cast=0
 elseif which=='soft' then state.power=.65;state.gloss=.35;state.cel=0;state.cast=.40
 elseif which=='cartoon' then state.power=.75;state.gloss=.18;state.cel=.85;state.cast=.70
 else state.power=1;state.gloss=.58;state.cel=.45;state.cast=.85;state.angle=220 end
 enableEffects()
end
local function currentPaint(create)
 if paintEligible[paintPart] and (selected[paintPart] or 0)>0 then
  return Paint.get(mode,paintPart,selected[paintPart],paintChannel,create)
 end
end
local function paintPosition(x,y)
 if not view.scale or x<view.x or y<view.y or x>view.x+view.side or y>view.y+view.side then return end
 local a,b=(x-view.ox)/view.scale,(y-view.oy)/view.scale
 if a>=0 and a<=2000 and b>=0 and b<=2000 then return a,b end
end
local function paintSlider(x,y,label,value,min,max,set)
 G.setColor(.84,.84,.92);G.print(label..'  '..math.floor(value+.5),x,y)
 G.setColor(.24,.27,.29);G.rectangle('fill',x,y+25,310,7,4,4)
 local t=(value-min)/(max-min);G.setColor(.34,.59,.65);G.rectangle('fill',x,y+25,310*t,7,4,4)
 G.setColor(.69,.85,.87);G.circle('fill',x+310*t,y+28.5,7)
 buttons[#buttons+1]={x,y+17,310,25,function(mx)set(min+(max-min)*math.max(0,math.min(1,(mx-x)/310)));dirty=true end,true}
 return y+48
end
local function drawPaint(x,y)
 y=eyeSection(x,y,'Pintura manual 2D')
 local parts={}
 for i=1,#categories do if paintEligible[i] and selected[i]>0 then parts[#parts+1]=i end end
 if #parts==0 then G.printf('Escolha uma peca para pintar.',x,y,314,'left');return y+35 end
 if not currentPaint(false) and not (paintEligible[paintPart] and selected[paintPart]>0) then paintPart=parts[1] end
 for j,i in ipairs(parts) do
  local part=i
  button(x+((j-1)%2)*161,y+math.floor((j-1)/2)*35,153,30,categories[i][1],function()paintPart=part;hexEdit=nil end,paintPart==i)
 end
 y=y+math.ceil(#parts/2)*35+5
 local e=currentPaint(true)
 button(x,y,153,32,'Sombra manual',function()paintChannel=1;hexEdit=nil end,paintChannel==1)
 button(x+161,y,153,32,'Luz manual',function()paintChannel=2;hexEdit=nil end,paintChannel==2);y=y+37
 button(x,y,153,32,'Pincel',function()paintErase=false end,not paintErase)
 button(x+161,y,153,32,'Borracha',function()paintErase=true end,paintErase);y=y+38
 button(x,y,100,30,'Desfazer',function()if Paint.undo(e) then dirty=true end end)
 button(x+107,y,100,30,'Refazer',function()if Paint.redo(e) then dirty=true end end)
 button(x+214,y,100,30,'Limpar',function()if e.clearAsked then Paint.clear(e);e.clearAsked=nil;dirty=true;status='Pintura removida.' else e.clearAsked=true;status='Clique novamente em Limpar para confirmar.' end end);y=y+37
 G.setColor(.75,.76,.86);G.printf('Pinte sobre o avatar. Botao direito move a imagem.',x,y,314,'left');y=y+42
 y=paintSlider(x,y,'Tamanho (px)',paintSize,4,500,function(v)paintSize=v end)
 y=paintSlider(x,y,'Borda suave (%)',paintSoft*100,0,100,function(v)paintSoft=v/100 end)
 y=paintSlider(x,y,'Fluxo (%)',paintFlow*100,2,100,function(v)paintFlow=v/100 end)
 y=paintSlider(x,y,'Opacidade (%)',e.opacity*100,0,100,function(v)e.opacity=v/100;enableEffects() end)
 y=paintSlider(x,y,'Dissolver borda (%)',e.blur*100,0,100,function(v)e.blur=v/100;enableEffects() end)
 y=eyeSection(x,y,'Mesclagem da cor')
 for j,label in ipairs({'Normal','Multiplicar','Sobrepor','Luz suave','Tela','Adicionar'}) do
  local blend=j;button(x+((j-1)%2)*161,y+math.floor((j-1)/2)*35,153,30,label,function()e.blend=blend;enableEffects()end,e.blend==j)
 end
 y=y+110
 button(x,y,314,32,hexEdit=='manualPaint' and ('HEX: '..hexBuffer..'_') or ('Cor  #'..e.color..' (editar HEX)'),function()paintHex=e;hexEdit='manualPaint';hexBuffer='';love.keyboard.setTextInput(true)end)
 G.setColor(rgb(e.color));G.rectangle('fill',x+6,y+5,22,22,3,3);y=y+38
 for j,c in ipairs({'B997C6','B88D91','8F9DC0','BA936F','FFF1CC','FFFFFF'}) do
  local col=c;local xx=x+(j-1)*52;button(xx,y,48,30,'',function()e.color=col;enableEffects()end,e.color==c)
  G.setColor(rgb(c));G.rectangle('fill',xx+4,y+4,40,22,3,3)
 end
 return y+40
end
local function drawEffects(x,y)
 y=eyeSection(x,y,'Acabamento')
 button(x,y,153,34,'Com efeitos',function()enableEffects()end,state.effectsEnabled==1 and not rawPreview)
 button(x+161,y,153,34,'Sem efeitos',function()state.effectsEnabled=0;rawPreview=false;dirty=true end,state.effectsEnabled==0 and not rawPreview)
 y=y+43
 for j,g in ipairs({{'light','Luz'},{'skin','Pele'},{'lines','Contornos'},{'textures','Texturas'},{'paint','Pintar'},{'advanced','Opcoes'}}) do
  local key=g[1];local widths={40,40,70,65,50,50};local off=0
  for k=1,j-1 do off=off+widths[k]+3 end
  button(x+off,y,widths[j],30,g[2],function()effectGroup=key;scroll=0;hexEdit=nil end,effectGroup==key)
 end
 y=y+40
 if effectGroup=='paint' then return drawPaint(x,y)
 elseif effectGroup=='light' then
  y=eyeSection(x,y,'Sombras ilustradas 2D')
  local presets={{'flat','Plano'},{'soft','Suave'},{'cartoon','Cartoon'},{'drama','Dramatico'}}
  for j,v in ipairs(presets) do local key=v[1];button(x+((j-1)%2)*161,y+math.floor((j-1)/2)*37,153,32,v[2],function()lightPreset(key)end) end
  y=y+83
  slider(x,y,310,'Intensidade da luz','power',0,1);y=y+51
  slider(x,y,310,'Direcao da luz','angle',0,360,1);y=y+51
  slider(x,y,310,'Distancia da projecao','elevation',15,85,1);y=y+51
  slider(x,y,310,'Largura da sombra','volume',0,1);y=y+51
  slider(x,y,310,'Luz de recorte','gloss',0,1);y=y+51
  slider(x,y,310,'Sombra cartoon','cel',0,1);y=y+51
  slider(x,y,310,'Sombra entre camadas','cast',0,1);y=y+51
  button(x,y,314,32,'Cor da sombra  #'..colors.shadowColor,function()hexEdit='shadowColor';hexBuffer='';love.keyboard.setTextInput(true) end);G.setColor(rgb(colors.shadowColor));G.rectangle('fill',x+8,y+5,22,22,4,4);y=y+40
  if hexEdit=='shadowColor' then G.setColor(.72,.84,.86);G.print('Digite HEX: '..hexBuffer..'_',x,y);y=y+25 end
  for j,c in ipairs({'B0A0C6','9CAAC6','BA959F','C4AC91','9B9BAC','BDADC0'}) do
   local preset=c;local xx=x+(j-1)*52
   button(xx,y,48,30,'',function()colors.shadowColor=preset;colorChanged('shadowColor')end,colors.shadowColor==c)
   G.setColor(rgb(c));G.rectangle('fill',xx+5,y+5,38,20,3,3)
  end;y=y+39
  slider(x,y,310,'Temperatura: fria / quente','warmth',-1,1);y=y+51
 elseif effectGroup=='textures' then
  y=eyeSection(x,y,'Efeitos por camada')
  for j,p in ipairs({{'roupas','Roupas'},{'cabelos','Cabelos'},{'rosto','Rosto'},{'outros','Outros'}}) do
   local group=p[1];button(x+(j-1)*80,y,76,30,p[2],function()finishPanel=group;textureTarget=finishPanels[group][1][1] end,finishPanel==group)
  end
  y=y+38
  local groups=finishPanels[finishPanel]
  for j,t in ipairs(groups) do
   local key=t[1];local i=finishCategory[key];local count=#assets[i]
   local text=t[2]..(count==0 and ' (0)' or '')
   button(x+((j-1)%2)*161,y+math.floor((j-1)/2)*36,153,31,text,function()textureTarget=key end,textureTarget==key)
  end
  y=y+math.ceil(#groups/2)*36+7
  local category=finishCategory[textureTarget]
  if not category or #assets[category]==0 then
   G.setColor(.78,.81,.83);G.printf('Nenhuma arte desta categoria instalada.',x,y,314,'left');return y+45
  end
  if (selected[category] or 0)==0 then
   G.setColor(.78,.81,.83);G.printf('Esta camada esta desativada.',x,y,314,'left');y=y+40
   button(x,y,314,32,'Selecionar primeira peca',function()choose(category,1)end);return y+44
  end
  y=eyeSection(x,y,categories[category][1]..' / '..selected[category]..' de '..#assets[category])
  button(x,y,76,31,'Anterior',function()choose(category,-1)end)
  button(x+81,y,153,31,'Ir para Pecas',function()tab=1;scroll=0 end)
  button(x+239,y,75,31,'Proxima',function()choose(category,1)end);y=y+41
  local lineKey=finishKey(textureTarget,'Line')
  local lineOn=state.lineMode>0 and finishValue(textureTarget,'Line')>.5 and (category~=5 or state.lineEyes==1) and (category~=7 or state.lineMouth==1)
  button(x,y,314,32,lineOn and 'Contorno desta camada: SIM' or 'Contorno desta camada: NAO',function()
   state[lineKey]=lineOn and 0 or 1
   if state[lineKey]==1 then if state.lineMode==0 then state.lineMode=1 end;if category==5 then state.lineEyes=1 elseif category==7 then state.lineMouth=1 end end
   enableEffects()
  end);y=y+41
  if category>=5 and category<=8 then
   if category==5 then button(x,y,314,32,'Estilos de iris e reflexos',function()tab=3;eyePage='iris';scroll=0 end);y=y+40
   elseif category==6 then button(x,y,314,32,'Cor da sobrancelha',function()tab=2;scroll=0;colorIndex=4 end);y=y+40 end
   G.setColor(.78,.81,.83);G.printf('Preserva a expressao e as cores originais; ajuste o contorno desta camada.',x,y,314,'left');return y+50
  end
  local options=category==1 and {'Lisa','Grao fino','Poros suaves','Papel'} or category>=2 and category<=4 and {'Liso','Fios desenhados','Mechas curvas','Brilho anime'} or {'Lisa','Trama','Jeans','Malha','Cetim','Linho','Listras'}
  local key=finishKey(textureTarget,'Texture')
  for _,suffix in ipairs(finishNames) do local k=finishKey(textureTarget,suffix);if state[k]==nil then state[k]=finishValue(textureTarget,suffix) end end
  for j,label in ipairs(options) do
   local index=j-1;button(x+((j-1)%2)*161,y+math.floor((j-1)/2)*37,153,32,label,function()state[key]=index;enableEffects()end,state[key]==index)
  end
  y=y+math.ceil(#options/2)*37+9
  slider(x,y,310,'Intensidade da textura',finishKey(textureTarget,'Amount'),0,1);y=y+51
  slider(x,y,310,'Escala desta peca',finishKey(textureTarget,'Scale'),.7,3);y=y+51
  slider(x,y,310,'Sombra desta peca',finishKey(textureTarget,'Shadow'),0,1);y=y+51
  slider(x,y,310,'Luz desta peca',finishKey(textureTarget,'Rim'),0,1);y=y+51
  button(x,y,314,32,'Remover todas as texturas',function()for k in pairs(state) do if k:match('Texture$') then state[k]=0 end end;enableEffects()end);y=y+43
 elseif effectGroup=='skin' then
  y=eyeSection(x,y,'Rubor')
  slider(x,y,310,'Intensidade','blush',0,1);y=y+51
  slider(x,y,310,'Dispersao','spread',.02,.15);y=y+51
  button(x,y,314,32,'Cor do rubor  #'..colors.blushColor,function()tab=2;scroll=0;colorIndex=9;if state.blush==0 then state.blush=.65 end;enableEffects()end)
  G.setColor(rgb(colors.blushColor));G.rectangle('fill',x+9,y+6,20,20,4,4);y=y+43
  y=eyeSection(x,y,'Sardas')
  slider(x,y,310,'Quantidade','freckles',0,100,1);y=y+51
  slider(x,y,310,'Opacidade','freckleOpacity',0,1);y=y+51
  slider(x,y,310,'Tamanho','freckleSize',.3,2);y=y+51
  button(x,y,314,32,'Sortear distribuicao',function()state.seed=state.seed+1;if state.freckles==0 then state.freckles=28 end;enableEffects()end);y=y+43
 elseif effectGroup=='lines' then
  y=eyeSection(x,y,'Estilo de contorno')
  for j,name in ipairs({'Original','Cor unica','Cor da peca'}) do
   local index=j-1;button(x+(j-1)*107,y,100,32,name,function()state.lineMode=index;enableEffects()end,state.lineMode==index)
  end
  y=y+44
  slider(x,y,310,'Tolerancia','lineTolerance',.02,.24);y=y+51
  button(x,y,314,32,'Cor do contorno  #'..colors.lineColor,function()hexEdit='lineColor';hexBuffer='';love.keyboard.setTextInput(true)end)
  G.setColor(rgb(colors.lineColor));G.rectangle('fill',x+9,y+6,20,20,4,4);y=y+39
  if hexEdit=='lineColor' then G.setColor(.72,.84,.86);G.print('Digite HEX: '..hexBuffer..'_',x,y);y=y+25 end
  for i,c in ipairs({'16141C','352333','70343F','533F78','26445C','176A50','E5C9AF','FFFFFF'}) do
   local preset=c;local xx=x+(i-1)*39
   button(xx,y,35,30,'',function() colors.lineColor=preset;colorChanged('lineColor');hexEdit=nil end,colors.lineColor==c and state.lineMode==1)
   G.setColor(rgb(c));G.rectangle('fill',xx+5,y+5,25,20,4,4)
  end
  y=y+39
  button(x,y,314,32,'Seletor de cor completo',function()tab=2;scroll=0;colorIndex=11;hexEdit=nil end);y=y+42
  button(x,y,314,32,state.lineEyes==1 and 'Incluir olhos: SIM' or 'Incluir olhos: NAO',function()state.lineEyes=1-state.lineEyes;enableEffects()end,state.lineEyes==1);y=y+43
  button(x,y,314,32,state.lineMouth==1 and 'Incluir boca: SIM' or 'Incluir boca: NAO',function()state.lineMouth=1-state.lineMouth;enableEffects()end,state.lineMouth==1);y=y+43
 else
  y=eyeSection(x,y,'Visualizacao')
  button(x,y,314,34,rawPreview and 'PNG original: ATIVO' or 'Ver PNG original',function()rawPreview=not rawPreview;dirty=true end,rawPreview);y=y+44
  G.setColor(.73,.75,.82);G.printf('Mostra as cores marcadoras sem personalizacao. Use Com efeitos para voltar.',x,y,314,'left');y=y+52
  button(x,y,314,34,'Restaurar somente os efeitos',resetEffects);y=y+44
 end
 return y
end
local function drawFolderDialog(w,h)
 buttons={};panelHeaderCount=0
 G.setColor(0,0,0,.75);G.rectangle('fill',0,0,w,h)
 local width=math.min(700,w-50);local x=(w-width)/2;local y=(h-300)/2
 G.setColor(.14,.16,.22);G.rectangle('fill',x,y,width,300,12,12)
 G.setColor(.93,.92,1);G.print('Pasta de exportacao (PNG e projeto TXT)',x+20,y+20)
 G.setColor(.70,.72,.83);G.printf('Escolha uma pasta existente ou cole o caminho completo. As imagens nao vao para a pasta interna do sistema.',x+20,y+51,width-40,'left')
 G.setColor(.08,.09,.13);G.rectangle('fill',x+20,y+104,width-40,42,5,5)
 G.setScissor(x+26,y+104,width-52,42);G.setColor(1,1,1)
 local value=folderBuffer..'|';local offset=math.max(0,font:getWidth(value)-(width-58))
 G.print(value,x+28-offset,y+116);G.setScissor()
 local bw=(width-48)/2
 button(x+20,y+158,bw,34,'Escolher pasta',function()local path,e=Export.choose();if path then folderBuffer=path;folderNotice='' else folderNotice=e end end)
 button(x+28+bw,y+158,bw,34,'Usar pasta do projeto',function()if projectFolder then folderBuffer=projectFolder end end)
 button(x+20,y+204,bw,34,'Confirmar pasta',function()setFolder(folderBuffer)end,true)
 button(x+28+bw,y+204,bw,34,'Cancelar',closeFolderDialog)
 G.setColor(.9,.76,.72);G.printf(folderNotice or '',x+20,y+251,width-40,'left')
end
function love.draw() render(); buttons={}; local w,h=G.getDimensions(); G.clear(.105,.115,.125); local panel=350; local side=math.min(w-panel-42,h-188); local px=(w-panel-side)/2; local py=100; view={x=px,y=py,side=side,ox=px+side*(1-zoom)/2+panX,oy=py+side*(1-zoom)/2+panY,scale=side*zoom/2000}; G.setColor(.145,.155,.165);G.rectangle('fill',w-panel,0,panel,h);G.setColor(.25,.27,.29);G.rectangle('fill',w-panel,0,1,h);G.setColor(.31,.34,.36);G.rectangle('line',px-1,py-1,side+2,side+2); G.setColor(.18,.19,.20); G.rectangle('fill',px,py,side,side); local tile=20; for y=0,math.ceil(side/tile)-1 do for x=0,math.ceil(side/tile)-1 do if (x+y)%2==0 then G.setColor(.23,.24,.25); G.rectangle('fill',px+x*tile,py+y*tile,math.min(tile,side-x*tile),math.min(tile,side-y*tile)) end end end; G.setColor(1,1,1); G.setBlendMode('alpha','premultiplied'); G.setScissor(px,py,side,side); G.draw(canvas,px+side*(1-zoom)/2+panX,py+side*(1-zoom)/2+panY,0,side*zoom/2000); G.setScissor(); G.setBlendMode('alpha','alphamultiply'); if tab==4 and effectGroup=='paint' and not folderDialog and love.mouse.getPosition then
 local mx,my=love.mouse.getPosition();if paintPosition(mx,my) then G.setScissor(px,py,side,side);G.setColor(.08,.08,.1,.85);G.circle('line',mx,my,paintSize*view.scale/2+1);G.setColor(1,1,1,.9);G.circle('line',mx,my,paintSize*view.scale/2);G.setScissor() end
 end;G.setColor(.91,.93,.94);G.print('Avatar Studio',20,17);G.setColor(.55,.60,.70);G.print('1.6',20,38); button(250,15,110,34,'Retrato',function()switchMode('Retrato')end,not full(),'tab'); button(364,15,130,34,'Corpo inteiro',function()switchMode('corpo_inteiro')end,full(),'tab'); local x=w-panel+12; button(x,15,76,34,'Pecas',function()tab=1;scroll=0;hexEdit=nil end,tab==1,'tab');button(x+81,15,76,34,'Cores',function()tab=2;scroll=0;hexEdit=nil end,tab==2,'tab');button(x+162,15,76,34,'Olhos',function()tab=3;scroll=0;hexEdit=nil end,tab==3,'tab');button(x+243,15,76,34,'Efeitos',function()tab=4;scroll=0;hexEdit=nil end,tab==4,'tab'); panelHeaderCount=#buttons; local y=65-scroll; panelTop=55;panelBottom=h-85; G.setScissor(x,panelTop,330,panelBottom-panelTop);
 if tab==1 then for i,c in ipairs(categories) do if full() or i<13 or #assets[i]>0 then if i%2==0 then G.setColor(.165,.175,.185);G.rectangle('fill',x-3,y-7,320,39) end;G.setColor(.89,.91,.92); G.print(c[1],x,y); button(x+160,y-4,35,30,'<',function()choose(i,-1)end); button(x+199,y-4,76,30,selected[i]..' / '..#assets[i],function()choose(i,1)end);button(x+279,y-4,35,30,'>',function()choose(i,1)end); y=y+43 end end; button(x,y,314,32,state.browFront==1 and 'Sobrancelha sobre cabelo' or 'Sobrancelha sob cabelo',function()state.browFront=1-state.browFront;dirty=true end); y=y+44; button(x,y,314,32,state.backgroundOn==1 and 'Fundo: cor solida' or 'Fundo: transparente',function()state.backgroundOn=1-state.backgroundOn;dirty=true end);y=y+44
 elseif tab==2 then
 local groups={
  {'Rosto',{1,3,4,9,10}},
  {'Cabelo',{2,8,13,14}},
  {'Roupa',{5,6,7,15,20,21,22,23,24,25}},
  {'Pés',{16,17,18,19}},
  {'Geral',{11,12,26}}
 }
 local available=full() and #names or 12
 local groupIndex=1
 for j,g in ipairs(groups) do for _,i in ipairs(g[2]) do if i==colorIndex then groupIndex=j end end end
 local activeGroups={}
 for j,g in ipairs(groups) do if g[2][1]<=available then activeGroups[#activeGroups+1]=j end end
 local groupWidth=math.floor((314-(#activeGroups-1)*4)/#activeGroups)
 for k,j in ipairs(activeGroups) do
  local g=groups[j];button(x+(k-1)*(groupWidth+4),y,groupWidth,30,g[1],function()colorIndex=g[2][1];scroll=0;hexEdit=nil end,groupIndex==j,'tab')
 end
 y=y+37
 button(x,y,314,30,'Sortear cores (manter pele e peças)',randomColors);y=y+37
 local indices={}
 for _,i in ipairs(groups[groupIndex][2]) do if i<=available then indices[#indices+1]=i end end
 for j,i in ipairs(indices) do
  local n=names[i];local xx=x+((j-1)%2)*159;local yy=y+math.floor((j-1)/2)*34
  button(xx,yy,155,30,'',function()colorIndex=i;hexEdit=nil;if n=='background' then state.backgroundOn=1;dirty=true end end,colorIndex==i)
  G.setColor(rgb(colors[n]));G.rectangle('fill',xx+6,yy+6,18,18,2,2)
  G.setColor(.91,.93,.94);G.printf(labels[i],xx+31,yy+7,120,'left')
 end
 y=y+math.ceil(#indices/2)*34+9
 local n=names[colorIndex]
 G.setColor(.78,.83,.85);G.print(labels[colorIndex],x,y);G.printf('#'..colors[n],x,y,314,'right');y=y+24;
 hsv=toHSV(rgb(colors[n])); local sx,sy=x,y; local sw,sh=314,145;
 for j=0,24 do for i=0,39 do G.setColor(rgb(fromHSV(hsv[1],i/39,1-j/24)));G.rectangle('fill',sx+i*sw/40,sy+j*sh/25,sw/40+1,sh/25+1) end end
 local function change(h,s,v) colors[n]=fromHSV(h,s,v); colorChanged(n) end
 G.setColor(1,1,1);G.circle('line',sx+hsv[2]*sw,sy+(1-hsv[3])*sh,6); buttons[#buttons+1]={sx,sy,sw,sh,function(mx,my)change(hsv[1],math.max(0,math.min(1,(mx-sx)/sw)),1-math.max(0,math.min(1,(my-sy)/sh)))end,true};
 for i=0,59 do G.setColor(rgb(fromHSV(i/60,1,1)));G.rectangle('fill',sx+i*sw/60,sy+155,sw/60+1,18) end; G.setColor(1,1,1);G.rectangle('line',sx+hsv[1]*sw-3,sy+153,6,22);buttons[#buttons+1]={sx,sy+150,sw,28,function(mx)change(math.max(0,math.min(.9999,(mx-sx)/sw)),math.max(.35,hsv[2]),math.max(.45,hsv[3]))end,true};
 y=sy+185
 local swatches=n=='skin' and SkinPalette.colors or {'F2C6A8','A66D4D','654335','EAC6D7','BBA2D8','609AB0','FFFFFF','222222'}
 local columns=n=='skin' and 9 or 8
 local step=n=='skin' and 35 or 38
 if n=='skin' then G.setColor(.70,.78,.81);G.print('Tons de pele',x,y);y=y+23 end
 for i,c in ipairs(swatches) do
  local xx=x+((i-1)%columns)*step;local yy=y+math.floor((i-1)/columns)*34
  button(xx,yy,step-4,30,'',function()colors[n]=c;colorChanged(n) end,colors[n]==c)
  G.setColor(rgb(c));G.rectangle('fill',xx+4,yy+4,step-12,22,3)
 end
 y=y+math.ceil(#swatches/columns)*34+4;button(x,y,314,32,hexEdit==n and ('>'..hexBuffer) or ('#'..colors[n]..'  (editar HEX)'),function()hexEdit=n;hexBuffer='';love.keyboard.setTextInput(true)end);y=y+40; if n=='background' then button(x,y,314,32,state.backgroundOn==1 and 'Fundo solido: ATIVO' or 'Fundo transparente',function()state.backgroundOn=1-state.backgroundOn;dirty=true end,state.backgroundOn==1) elseif n=='brow' or n=='hair' then button(x,y,314,32,state.link==1 and 'Sobrancelha segue cabelo: SIM' or 'Sobrancelha segue cabelo: NAO',function()state.link=1-state.link;dirty=true end) end; y=y+44

 elseif tab==3 then y=drawEyes(x,y)
 else y=drawEffects(x,y) end
 maxScroll=math.max(0,y+scroll+12-panelBottom); scroll=math.min(scroll,maxScroll); G.setScissor()
 if maxScroll>0 then
  local hh=panelBottom-panelTop;local thumb=math.max(28,hh*hh/(hh+maxScroll))
  G.setColor(.19,.21,.23);G.rectangle('fill',w-7,panelTop,4,hh)
  G.setColor(.43,.52,.56);G.rectangle('fill',w-7,panelTop+(hh-thumb)*scroll/maxScroll,4,thumb)
 end
 G.setColor(.12,.13,.14);G.rectangle('fill',0,h-83,w,83);G.setColor(.25,.28,.30);G.rectangle('fill',0,h-83,w,1)
 button(px,py-38,42,30,'-',function()zoom=math.max(.5,zoom-.25)end);button(px+46,py-38,92,30,math.floor(zoom*100)..'%',function()zoom=1;panX=0;panY=0 end);button(px+142,py-38,42,30,'+',function()zoom=math.min(4,zoom+.25)end); button(px+190,py-38,110,30,state.backgroundOn==1 and 'Fundo solido' or 'Sem fundo',function()tab=2;scroll=0;colorIndex=12;state.backgroundOn=1;dirty=true end,state.backgroundOn==1); local by=h-48; button(15,by,120,34,'Aleatorio',randomize);button(142,by,100,34,'Reiniciar',reset);button(249,by,130,34,'Salvar PNG',save,false,'primary');button(386,by,130,34,'Restaurar',loadLast);button(523,by,140,34,'Abrir pasta',function()if exportFolder then love.system.openURL(Export.url(exportFolder)) else openFolderDialog() end end);button(670,by,140,34,'Definir pasta',openFolderDialog)
 G.setColor(.85,.85,.9);G.printf(status~='' and status or ('Saida: '..(exportFolder or 'escolha uma pasta')),15,h-76,w-30,'left')
 if folderDialog then drawFolderDialog(w,h) end
end
local drag
function love.mousepressed(x,y,b) if folderDialog then if b==1 then for _,a in ipairs(buttons) do if x>=a[1] and x<=a[1]+a[3] and y>=a[2] and y<=a[2]+a[4] then a[5](x,y);return end end end;return end; if b==2 and x<G.getWidth()-350 then panning=true;return end; if b~=1 then return end; for i=#buttons,1,-1 do local a=buttons[i]; if (a[1]<G.getWidth()-350 or i<=panelHeaderCount or y>=panelTop and y<=panelBottom) and x>=a[1] and x<=a[1]+a[3] and y>=a[2] and y<=a[2]+a[4] then a[5](x,y); if a[6] then drag=a[5] end;return end end
 if tab==4 and effectGroup=='paint' then
  local a,c=paintPosition(x,y);local e=currentPaint(true)
  if a and e then if Paint.start(e,a,c,paintSize,paintSoft,paintFlow,paintErase) then painting=e;e.clearAsked=nil;enableEffects() else status='Limite de tracos atingido. Desfaca ou limpe uma pintura.' end end
 end
end
function love.mousemoved(x,y,dx,dy) if panning then panX=panX+dx;panY=panY+dy elseif drag then drag(x,y) elseif painting then local a,b=paintPosition(x,y);if not a then painting=nil elseif Paint.add(painting,a,b) then dirty=true end end end
function love.mousereleased(x,y,b) if b==2 then panning=false else drag=nil;painting=nil end end
function love.wheelmoved(x,y) if folderDialog then return end; local mx=love.mouse.getX(); if mx<G.getWidth()-350 then zoom=math.max(.5,math.min(4,zoom+y*.15)) else scroll=math.max(0,math.min(maxScroll,scroll-y*35)) end end
function love.textinput(t) if folderDialog then if not t:find('[%z\r\n]') then folderBuffer=folderBuffer..t end;return end;if hexEdit and t:match('^%x+$') then local v=(hexBuffer..t:upper()):sub(1,6); hexBuffer=v;if #v==6 then if hexEdit=='manualPaint' and paintHex then paintHex.color=v;enableEffects() else colors[hexEdit]=v;colorChanged(hexEdit) end;hexEdit=nil end end end
function love.keypressed(k) if folderDialog then
 if k=='escape' then closeFolderDialog()
 elseif k=='return' or k=='kpenter' then setFolder(folderBuffer)
 elseif k=='backspace' then folderBuffer=folderBuffer:gsub('[%z\1-\127\194-\244][\128-\191]*$','')
 elseif k=='a' and love.keyboard.isDown('lctrl','rctrl') then folderBuffer=''
 elseif k=='v' and love.keyboard.isDown('lctrl','rctrl') then local value=love.system.getClipboardText() or '';folderBuffer=folderBuffer..value:gsub('[%z\r\n]','') end
 return end;if hexEdit then if k=='backspace' then hexBuffer=hexBuffer:sub(1,-2) elseif k=='escape' then hexEdit=nil;dirty=true end elseif love.keyboard.isDown('lctrl','rctrl') then
 if k=='s' then save()
 elseif tab==4 and effectGroup=='paint' then
  local e=currentPaint(false)
  if k=='z' then if Paint.undo(e) then dirty=true end elseif k=='y' then if Paint.redo(e) then dirty=true end end
 end
 end end
