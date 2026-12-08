@echo off
setlocal
cd /d "%~dp0.."
for /f "usebackq tokens=*" %%I in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%I"
call "%VSROOT%\VC\Auxiliary\Build\vcvars32.bat" >nul || exit /b 1
if not exist bin mkdir bin
set "OUTDIR=bin"
set "COMPILE_FLAGS=/O2"
set "LINK_FLAGS="
if /I "%~1"=="contact-trial" (
  set "OUTDIR=contact-trial"
  set "COMPILE_FLAGS=/O2 /DAC2VR_CONTACT_TRIAL"
)
if /I "%~1"=="stereo-trial" (
  set "OUTDIR=stereo-trial"
  set "COMPILE_FLAGS=/O2 /DAC2VR_CONTACT_TRIAL"
)
if /I "%~1"=="symbols" (
  set "OUTDIR=debug-symbols"
  set "COMPILE_FLAGS=/Od /Ob0 /Oy- /Z7"
  set "LINK_FLAGS=/DEBUG:FULL /INCREMENTAL:NO /OPT:NOREF /OPT:NOICF /PDB:AC2VR.pdb"
)
if not exist "%OUTDIR%" mkdir "%OUTDIR%"
pushd "%OUTDIR%" || exit /b 1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File ..\scripts\pack-avatar.ps1 || exit /b 1
rc /nologo /i "..\bin" /fo ezio.res ..\src\calibration.rc || exit /b 1
fxc /nologo /T vs_4_0 /E vertex /Vn displayVertex /Fh display_vs.h ..\src\display.hlsl || exit /b 1
fxc /nologo /T ps_4_0 /E display /Vn plainDisplay /Fh display_ps.h ..\src\display.hlsl || exit /b 1
fxc /nologo /T ps_4_0 /E display /D ENCODE_BY_RTV /Vn encodedDisplay /Fh display_srgb.h ..\src\display.hlsl || exit /b 1
set "XR_HEADERS=..\tools\XR_SIM_XR_Tape\third_party\xr-sim\third_party\openxr\include"
if defined OPENXR_INCLUDE set "XR_HEADERS=%OPENXR_INCLUDE%"
cl /I. /nologo %COMPILE_FLAGS% /EHsc /std:c++17 /MT /LD /I"..\src" /I"%XR_HEADERS%" ..\src\render.cpp ..\src\xr.cpp ..\src\core\shaderinfo.cpp ezio.res /link %LINK_FLAGS% /DEF:"..\src\d3d9.def" /OUT:d3d9.dll dxgi.lib d3d11.lib user32.lib winmm.lib
exit /b %errorlevel%
