-- A shuffled bag gives each of six skin-tone ranges equal opportunity.
-- A new palette is only drawn after all six ranges have appeared.
local M={}
M.groups={
 {'FBE5D5','F3D3BD','F2C6A8'}, -- light
 {'E8BC99','DCAE8C','D69E78'},
 {'C58F69','B77D58','AD7656'},
 {'99603F','8D573E','805039'},
 {'75442F','693C2E','593529'},
 {'4C2C24','40251E','35211C'}, -- deep
}
M.colors={}
for _,group in ipairs(M.groups) do
 for _,color in ipairs(group) do M.colors[#M.colors+1]=color end
end
local bags={}
function M.next(mode,rng)
 local b=bags[mode]
 if not b then b={remaining={},last=nil};bags[mode]=b end
 if #b.remaining==0 then
  for i=1,#M.groups do b.remaining[i]=i end
  for i=#b.remaining,2,-1 do
   local j=rng(i);b.remaining[i],b.remaining[j]=b.remaining[j],b.remaining[i]
  end
  -- Avoid adjacent repetition at the boundary of two shuffled bags.
  if b.remaining[#b.remaining]==b.last then
   b.remaining[1],b.remaining[#b.remaining]=b.remaining[#b.remaining],b.remaining[1]
  end
 end
 local group=table.remove(b.remaining)
 b.last=group
 local palette=M.groups[group]
 return palette[rng(#palette)],group
end
return M
