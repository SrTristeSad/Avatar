local P=require('skin_palette')
math.randomseed(71)
assert(#P.colors==18)
local seen,prev={},{}
for k=1,600 do
 for _,mode in ipairs({'Retrato','corpo_inteiro'}) do
  local c,g=P.next(mode,math.random)
  assert(c:match('^%x%x%x%x%x%x$'))
  assert(g~=prev[mode])
  prev[mode]=g
  seen[mode]=seen[mode] or {}
  assert(not seen[mode][g],mode..' duplicate group within six')
  seen[mode][g]=true
  if k%6==0 then
   for i=1,6 do assert(seen[mode][i]) end
   seen[mode]={}
  end
 end
end
print('PASS: 1200 draws, all six ranges per six draws, no adjacent repeated range, independent catalogues')
