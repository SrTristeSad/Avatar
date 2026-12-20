-- Non-destructive, per-piece 2D painting. Store editable strokes in project TXT.
local M={entries={},tick=0,size=1024,maxPoints=12000,maxStrokes=600}
local G=love.graphics
local function clamp(n,a,b)return math.max(a,math.min(b,n))end
local function key(mode,part,id,channel)return mode..':'..part..':'..id..':'..channel end
local function discard(e)if e.canvas then e.canvas:release();e.canvas=nil end end
function M.init(flat)
 M.flat=flat
 M.brush=G.newShader([[
 extern float feather;
 vec4 effect(vec4 color, Image tex, vec2 uv, vec2 screen) {
  float d=length((uv-.5)*2.0);
  float a=1.0-smoothstep(1.0-max(.015,feather),1.0,d);
  return vec4(color.rgb,color.a*a);
 }]])
end
function M.get(mode,part,id,channel,create)
 local k=key(mode,part,id,channel)
 local e=M.entries[k]
 if not e and create then
  e={mode=mode,part=part,id=id,channel=channel,color=channel==1 and 'B997C6' or 'FFF1CC',
    blend=channel==1 and 2 or 5,opacity=.75,blur=.15,strokes={},redo={},points=0}
  M.entries[k]=e
 end
 return e
end
local function cache(e)
 M.tick=M.tick+1;e.used=M.tick
 if e.canvas then return false end
 local count,oldest=0,nil
 for _,v in pairs(M.entries) do if v.canvas then count=count+1;if not oldest or v.used<oldest.used then oldest=v end end end
 if count>=20 and oldest then discard(oldest) end
 e.canvas=G.newCanvas(M.size,M.size);e.canvas:setFilter('linear','linear')
 return true
end
local function context(e,clear,fn)
 local prior=G.getCanvas and G.getCanvas();G.push('all');G.setCanvas(e.canvas);G.origin();G.setScissor();G.setBlendMode('alpha','alphamultiply')
 if clear then G.clear(0,0,0,1) end
 G.setShader(M.brush);fn();G.setCanvas();G.pop();if prior then G.setCanvas(prior) else G.setCanvas() end
end
local function stamp(s,x,y)
 local r=s.size*M.size/2000*.5
 local v=s.erase and 0 or 1
 G.setColor(v,v,v,s.flow);M.brush:send('feather',s.soft)
 G.draw(M.flat,x*M.size/2000-r,y*M.size/2000-r,0,2*r,2*r)
end
local function segment(s,a,b)
 local dx,dy=b[1]-a[1],b[2]-a[2]
 local dist=math.sqrt(dx*dx+dy*dy)
 local steps=math.max(1,math.ceil(dist/math.max(2,s.size*.20)))
 for i=1,steps do stamp(s,a[1]+dx*i/steps,a[2]+dy*i/steps) end
end
local function replay(e)
 context(e,true,function()
  for _,s in ipairs(e.strokes) do
   local prev=s.points[1];if prev then stamp(s,prev[1],prev[2]);for i=2,#s.points do segment(s,prev,s.points[i]);prev=s.points[i] end end
  end
 end)
end
function M.mask(e)
 if not e or #e.strokes==0 then return nil end
 if cache(e) then replay(e) end
 return e.canvas
end
local function totals(mode)
 local points,strokes=0,0
 for _,e in pairs(M.entries) do if e.mode==mode then points=points+e.points;strokes=strokes+#e.strokes end end
 return points,strokes
end
function M.start(e,x,y,size,soft,flow,erase)
 local points,strokes=totals(e.mode)
 if points>=M.maxPoints or strokes>=M.maxStrokes then return false end
 local s={size=clamp(size,4,500),soft=clamp(soft,0,1),flow=clamp(flow,.02,1),erase=erase,points={{math.floor(x+.5),math.floor(y+.5)}}}
 local fresh=cache(e)
 if fresh then replay(e) end
 e.strokes[#e.strokes+1]=s;e.points=e.points+1;e.redo={}
 context(e,false,function()stamp(s,x,y)end)
 return true
end
function M.add(e,x,y)
 local points=totals(e.mode);if points>=M.maxPoints then return false end
 local s=e.strokes[#e.strokes];if not s then return false end
 local b={math.floor(x+.5),math.floor(y+.5)};local a=s.points[#s.points]
 if (b[1]-a[1])^2+(b[2]-a[2])^2<4 then return false end
 local fresh=cache(e);if fresh then replay(e) end
 s.points[#s.points+1]=b;e.points=e.points+1
 context(e,false,function()segment(s,a,b)end);return true
end
function M.undo(e)
 if not e or #e.strokes==0 then return false end
 local s=table.remove(e.strokes);e.redo[#e.redo+1]=s;e.points=e.points-#s.points
 if e.canvas then replay(e)end;return true
end
function M.redo(e)
 if not e or #e.redo==0 then return false end
 local s=e.redo[#e.redo];local points,strokes=totals(e.mode)
 if points+#s.points>M.maxPoints or strokes>=M.maxStrokes then return false end
 table.remove(e.redo);e.strokes[#e.strokes+1]=s;e.points=e.points+#s.points
 if e.canvas then replay(e)end;return true
end
function M.clear(e) if e then discard(e);e.strokes={};e.redo={};e.points=0 end end
function M.clearMode(mode)
 for k,e in pairs(M.entries) do if e.mode==mode then discard(e);M.entries[k]=nil end end
end
function M.serialize(mode)
 local lines={}
 for _,e in pairs(M.entries) do if e.mode==mode then
  local prefix='paint'..e.part..'p'..e.id..'c'..e.channel
  lines[#lines+1]=string.format('%s=%s,%d,%.3f,%.3f',prefix,e.color,e.blend,e.opacity,e.blur)
  for i,s in ipairs(e.strokes) do
   local b={string.format('%.2f,%.3f,%.3f,%d',s.size,s.soft,s.flow,s.erase and 1 or 0)}
   for _,p in ipairs(s.points) do b[#b+1]=p[1]..','..p[2] end
   lines[#lines+1]=prefix..'s'..i..'='..table.concat(b,';')
  end
 end end
 table.sort(lines);return lines
end
function M.deserialize(mode,text,valid)
 M.clearMode(mode)
 local pending={}
 local total,strokes=0,0
 for k,v in text:gmatch('([^\r\n=]+)=([^\r\n]+)') do
  local p,id,c=k:match('^paint(%d+)p(%d+)c(%d+)$')
  if p then
   p,id,c=tonumber(p),tonumber(id),tonumber(c)
   local col,b,o,bl=v:match('^(%x%x%x%x%x%x),(%d+),([%d.]+),([%d.]+)$')
   if valid(p,id) and (c==1 or c==2) and col and tonumber(o) and tonumber(bl) then
    local e=M.get(mode,p,id,c,true);e.color=col;e.blend=clamp(tonumber(b),1,6);e.opacity=clamp(tonumber(o),0,1);e.blur=clamp(tonumber(bl),0,1)
   end
  else
   local p2,id2,c2,idx=k:match('^paint(%d+)p(%d+)c(%d+)s(%d+)$')
   if p2 then
    p2,id2,c2,idx=tonumber(p2),tonumber(id2),tonumber(c2),tonumber(idx)
    if valid(p2,id2) and (c2==1 or c2==2) and idx<=M.maxStrokes then
     local sz,soft,flow,erase,pts=v:match('^([%d.]+),([%d.]+),([%d.]+),([01]);(.+)$')
     if tonumber(sz) and tonumber(soft) and tonumber(flow) and strokes<M.maxStrokes then
      local s={size=clamp(tonumber(sz),4,500),soft=clamp(tonumber(soft),0,1),flow=clamp(tonumber(flow),.02,1),erase=erase=='1',points={}}
      for x,y in pts:gmatch('(%d+),(%d+)') do
       if total>=M.maxPoints then break end
       x,y=tonumber(x),tonumber(y)
       if x<=2000 and y<=2000 then s.points[#s.points+1]={x,y};total=total+1 end
      end
      if #s.points>0 then
       local e=M.get(mode,p2,id2,c2,true);pending[#pending+1]={e=e,i=idx,s=s};strokes=strokes+1
      end
     end
    end
   end
  end
 end
 table.sort(pending,function(a,b)return a.i<b.i end)
 for _,v in ipairs(pending) do v.e.strokes[#v.e.strokes+1]=v.s;v.e.points=v.e.points+#v.s.points end
end
return M
