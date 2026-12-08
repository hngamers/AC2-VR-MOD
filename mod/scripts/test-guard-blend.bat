@echo off
setlocal
cd /d "%~dp0.."
for /f "usebackq tokens=*" %%I in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%I"
call "%VSROOT%\VC\Auxiliary\Build\vcvars32.bat" >nul || exit /b 1
if not exist bin mkdir bin
cl /nologo /EHsc /std:c++17 /Fo:bin\test-guard-blend.obj /Fe:bin\test-guard-blend.exe scripts\test-guard-blend.cpp || exit /b 1
bin\test-guard-blend.exe
