-- External export folders. Only the selected path is stored in LÖVE's settings.
-- Windows uses UTF-16 Win32 paths to support accents in folder names.
local M={}
local windows=package.config:sub(1,1)=='\\'
local win
if windows then
 local ok,ffi=pcall(require,'ffi')
 if ok then
  ffi.cdef[[
   int __stdcall MultiByteToWideChar(unsigned int, unsigned long, const char*, int, unsigned short*, int);
   void* __stdcall CreateFileW(const unsigned short*, unsigned long, unsigned long, void*, unsigned long, unsigned long, void*);
   int __stdcall WriteFile(void*, const void*, unsigned long, unsigned long*, void*);
   int __stdcall ReadFile(void*, void*, unsigned long, unsigned long*, void*);
   int __stdcall CloseHandle(void*);
   int __stdcall DeleteFileW(const unsigned short*);
   unsigned long __stdcall GetFileAttributesW(const unsigned short*);
  ]]
  local k=ffi.load('kernel32')
  local function wide(s)
   s=s:gsub('/','\\')
   local n=k.MultiByteToWideChar(65001,0,s,#s,nil,0)
   if n<=0 then return nil end
   local w=ffi.new('unsigned short[?]',n+1)
   if k.MultiByteToWideChar(65001,0,s,#s,w,n)~=n then return nil end
   return w
  end
  local invalid=ffi.cast('void*',-1)
  win={
   exists=function(path) local w=wide(path);return w~=nil and tonumber(k.GetFileAttributesW(w))~=4294967295 end,
   write=function(path,data)
    local w=wide(path);if not w then return nil,'Caminho invalido' end
    local h=k.CreateFileW(w,0x40000000,0,nil,2,0x80,nil)
    if h==invalid then return nil,'Nao foi possivel criar o arquivo' end
    local n=ffi.new('unsigned long[1]');local success=k.WriteFile(h,data,#data,n,nil)~=0 and tonumber(n[0])==#data
    local closed=k.CloseHandle(h)~=0
    if not success or not closed then return nil,'Falha na gravacao' end;return true
   end,
   read=function(path)
    local w=wide(path);if not w then return nil end
    local h=k.CreateFileW(w,0x80000000,1,nil,3,0x80,nil)
    if h==invalid then return nil end
    local n=ffi.new('unsigned long[1]');local buf=ffi.new('char[8192]');local chunks={};local total=0
    while true do
     if k.ReadFile(h,buf,8192,n,nil)==0 then k.CloseHandle(h);return nil end
     if n[0]==0 then break end
     total=total+tonumber(n[0]);if total>1024*1024 then k.CloseHandle(h);return nil end
     chunks[#chunks+1]=ffi.string(buf,n[0])
    end
    k.CloseHandle(h);return table.concat(chunks)
   end,
   remove=function(path)local w=wide(path);if w then k.DeleteFileW(w) end end
  }
 end
end
function M.join(dir,name)
 return dir:gsub('[/\\]+$','')..(windows and '\\' or '/')..name
end
function M.valid(dir)
 if type(dir)~='string' or dir=='' or dir:find('[%z\r\n]') then return false end
 return windows and (dir:match('^%a:[/\\]')~=nil or dir:match('^[/\\][/\\]')~=nil) or not windows and dir:sub(1,1)=='/'
end
function M.exists(path)
 if win then return win.exists(path) end
 local f=io.open(path,'rb');if f then f:close();return true end;return false
end
function M.write(path,data)
 if win then return win.write(path,data) end
 local f,err=io.open(path,'wb');if not f then return nil,err end
 local ok,e=f:write(data);local closed,ce=f:close()
 if not ok or not closed then return nil,e or ce end;return true
end
function M.read(path)
 if win then return win.read(path) end
 local f=io.open(path,'rb');if not f then return nil end
 local data=f:read(1024*1024+1);f:close()
 if data and #data<=1024*1024 then return data end
end
function M.remove(path) if win then win.remove(path) else os.remove(path) end end
function M.check(dir)
 if not M.valid(dir) then return nil,'Informe um caminho absoluto de uma pasta existente.' end
 local probe=M.join(dir,'.avatarstudio-'..os.time()..'-'..math.random(100000,999999)..'.tmp')
 if M.exists(probe) then return nil,'Tente novamente.' end
 local ok,e=M.write(probe,'Avatar Studio');if not ok then return nil,e end
 M.remove(probe);return true
end
function M.choose()
 if not windows then return nil,'Digite o caminho ou cole a pasta de destino.' end
 -- Fixed command; the destination is never passed to a shell.
 local command='powershell.exe -NoProfile -STA -Command "Add-Type -AssemblyName System.Windows.Forms; [Console]::OutputEncoding = [System.Text.UTF8Encoding]::new($false); $d=New-Object System.Windows.Forms.FolderBrowserDialog; $d.Description=\'Pasta de exportacao do Avatar Studio\'; if ($d.ShowDialog() -eq [System.Windows.Forms.DialogResult]::OK) {[Console]::WriteLine($d.SelectedPath)}; $d.Dispose()"'
 local ok,p=pcall(io.popen,command,'r')
 if not ok or not p then return nil,'Seletor indisponivel; digite o caminho.' end
 local path=p:read('*a');p:close()
 path=path and path:gsub('^\239\187\191',''):gsub('[\r\n]+$','')
 if M.valid(path) then return path end
 return nil,'Selecao cancelada. Voce pode digitar o caminho.'
end
function M.url(dir)
 local path=dir:gsub('\\','/')
 local encoded=path:gsub('[^%w%-%._~/:]',function(c)return string.format('%%%02X',c:byte())end)
 return (encoded:sub(1,2)=='//' and 'file:' or encoded:sub(1,1)=='/' and 'file://' or 'file:///')..encoded
end
function M.save(dir,stamp,png,project)
 if not M.valid(dir) then return nil,'Pasta de destino invalida.' end
 local base='avatar_'..stamp;local n=0
 while M.exists(M.join(dir,base..'.png')) or M.exists(M.join(dir,base..'.txt')) do n=n+1;base='avatar_'..stamp..'_'..n end
 local pngPath,txtPath=M.join(dir,base..'.png'),M.join(dir,base..'.txt')
 local ok,e=M.write(pngPath,png)
 if not ok then M.remove(pngPath);return nil,e end
 ok,e=M.write(txtPath,project)
 if not ok then M.remove(txtPath);M.remove(pngPath);return nil,e end
 return pngPath,txtPath
end
return M
