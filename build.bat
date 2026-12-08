@echo off
setlocal
cd /d "%~dp0"

rem ---- 1) locate Visual Studio C++ toolchain (VS2022 or newer) ----
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VCVARS="
if exist "%VSWHERE%" (
  for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
    if exist "%%i\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=%%i\VC\Auxiliary\Build\vcvars64.bat"
  )
)
if not defined VCVARS (
  echo [ERROR] Visual Studio C++ toolchain not found. Install VS 2022+ with "Desktop development with C++".
  exit /b 1
)
echo [1/3] vcvars: %VCVARS%
call "%VCVARS%" >nul
if errorlevel 1 exit /b 1

rem ---- 2) Qt dir: arg 1 > env QTDIR > default D:/Qt/6.8.3/msvc2022_64 ----
set "QT_DIR=%~1"
if not defined QT_DIR set "QT_DIR=%QTDIR%"
if not defined QT_DIR set "QT_DIR=D:/Qt/6.8.3/msvc2022_64"
if not exist "%QT_DIR%\lib\cmake\Qt6\Qt6Config.cmake" (
  echo [ERROR] Qt not found at: %QT_DIR%
  echo         usage: build.bat D:/Qt/6.8.3/msvc2022_64   or set QTDIR=...
  exit /b 1
)
echo [2/3] Qt: %QT_DIR%

rem vcvars64 may truncate PATH at 8191 chars; make sure VS bundled ninja is on it
set "PATH=%VCToolsInstallDir%..\..\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%PATH%"

echo [3/3] configure + build
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="%QT_DIR%"
if errorlevel 1 exit /b 1
cmake --build build
if errorlevel 1 exit /b 1
echo Done: build\VoiceTranslate.exe
endlocal
