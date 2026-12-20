-- Run with an existing empty directory: texlua tests/export_check.lua "/tmp/Avatar export"
local E=require('export')
local dir=assert(arg[1],'Informe uma pasta de teste vazia')
assert(E.valid(dir))
assert(E.check(dir))
assert(not E.valid('relative/path'))
assert(not E.valid(dir..'\ninvalid'))
local png='\137PNG\r\n\26\n\0\255'
local project='mode=Retrato\npart2=1\npart3=2'
local p1,t1=assert(E.save(dir,'TEST',png,project))
local p2,t2=assert(E.save(dir,'TEST',png,project))
assert(p1~=p2 and t1~=t2)
assert(E.read(p1)==png and E.read(t1)==project)
assert(E.read(p2)==png and E.read(t2)==project)
assert(not E.save(E.join(dir,'not-a-directory'),'TEST',png,project))
assert(E.url(dir):find('file:',1,true))
for _,p in ipairs({p1,t1,p2,t2}) do E.remove(p) end
print('PASS: external path with spaces, PNG/TXT bytes, collision avoidance, invalid folder and file URL')
