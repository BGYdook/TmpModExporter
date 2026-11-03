@echo off
setlocal
set "ROOT=%~dp0"
set "OUT=%ROOT%dist"
set "OBJ=%ROOT%build"
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"

if not exist "%VSWHERE%" (
  echo [ERROR] Visual Studio Installer was not found.
  echo Install Visual Studio Build Tools with the C++ desktop workload.
  exit /b 1
)

for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS (
  echo [ERROR] MSVC C++ tools were not found.
  exit /b 1
)

if not exist "%OUT%" mkdir "%OUT%"
if not exist "%OBJ%" mkdir "%OBJ%"
pushd "%ROOT%"
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 (popd & exit /b 1)

rc.exe /nologo /i "%ROOT%native" /fo "%OBJ%\resources.res" "%ROOT%native\resources.rc"
if errorlevel 1 (popd & exit /b 1)

echo Building TmpModExporter...
cl.exe /nologo /std:c++20 /EHsc /utf-8 /W4 /permissive- /O1 /MT /GL ^
  /D_WIN32_WINNT=0x0A00 /Fo"%OBJ%\main.obj" /Fe:"%OUT%\TmpModExporter.exe" "%ROOT%native\main.cpp" ^
  /link "%OBJ%\resources.res" /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /MANIFESTINPUT:"%ROOT%native\TmpModExporter.exe.manifest" user32.lib gdi32.lib gdiplus.lib /LTCG /OPT:REF /OPT:ICF
if errorlevel 1 (popd & exit /b 1)

echo.
echo Build complete: %OUT%\TmpModExporter.exe
for %%F in ("%OUT%\TmpModExporter.exe") do echo File size: %%~zF bytes
popd
exit /b 0
