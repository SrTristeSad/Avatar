local P=require('outfit_palette')
math.randomseed(42)
local seen={}
for i=1,1200 do
 local c={skin='35211C',background='FFFFFF',blushColor='AD434C',lineColor='112233',shadowColor='7B546A'}
 local name,id=P.apply(c,math.random,'Retrato')
 assert(name and id~=seen.last)
 seen.last=id;seen[id]=true
 local t=P.themes[id]
 local family={}
 for j=2,5 do family[t[j]]=true end
 for _,key in ipairs({'primary','secondary','third','upperPrimary','upperSecondary','upperThird','lowerPrimary','lowerSecondary','lowerThird','shoePrimary','shoeSecondary','shoeThird','shoeDetail','hairExtra','hairExtra2','accessory'}) do
  assert(family[c[key]],key..' not in chosen palette')
 end
 assert(c.primary~=c.secondary and c.shoePrimary==c.lowerPrimary)
 assert(c.primary==c.upperPrimary and c.secondary==c.upperSecondary)
 assert(c.clothWhite=='F5F2EB' and c.skin=='35211C' and c.background=='FFFFFF' and c.lineColor=='112233' and c.blushColor=='AD434C' and c.shadowColor=='7B546A')
 for _,key in ipairs({'hair','brow','iris','irisRight'}) do assert(c[key]:match('^%x%x%x%x%x%x$')) end
end
for i=1,#P.themes do assert(seen[i]) end
print('PASS: 1200 coordinated outfits, all 16 families and color roles, untouched skin and editor settings')
