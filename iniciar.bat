@echo off
cd /d "%~dp0"
if exist "%ProgramFiles%\LOVE\love.exe" ("%ProgramFiles%\LOVE\love.exe" "%CD%" & exit /b)
if exist "%ProgramFiles(x86)%\LOVE\love.exe" ("%ProgramFiles(x86)%\LOVE\love.exe" "%CD%" & exit /b)
where love.exe >nul 2>nul && (love.exe "%CD%" & exit /b)
echo Instale LOVE 11.5 em https://love2d.org/
pause
