@echo off
setlocal
cd /d "%~dp0"
where cmake >nul 2>&1
if errorlevel 1 (
  echo Instale CMake e as ferramentas C++ do Visual Studio 2022.
  exit /b 1
)
if not defined VCPKG_ROOT (
  if defined VCPKG_INSTALLATION_ROOT set "VCPKG_ROOT=%VCPKG_INSTALLATION_ROOT%"
)
if not defined VCPKG_ROOT (
  echo Defina VCPKG_ROOT com o caminho da sua instalacao do vcpkg.
  exit /b 1
)
if not exist "%VCPKG_ROOT%\vcpkg.exe" (
  echo Executavel vcpkg nao encontrado em VCPKG_ROOT.
  exit /b 1
)
"%VCPKG_ROOT%\vcpkg.exe" install libpng:x64-windows-static
if errorlevel 1 exit /b 1
cmake -S . -B build-native -A x64 "-DCMAKE_TOOLCHAIN_FILE=%VCPKG_ROOT%/scripts/buildsystems/vcpkg.cmake" -DVCPKG_TARGET_TRIPLET=x64-windows-static -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded
if errorlevel 1 exit /b 1
cmake --build build-native --config Release --parallel
if errorlevel 1 exit /b 1
ctest --test-dir build-native -C Release --output-on-failure
if errorlevel 1 exit /b 1
echo.
echo Editor: build-native\Release\avatar_studio.exe
endlocal
