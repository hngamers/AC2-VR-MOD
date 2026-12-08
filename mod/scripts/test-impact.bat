@echo off
setlocal
cd /d "%~dp0.."
for /f "usebackq tokens=*" %%I in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%I"
call "%VSROOT%\VC\Auxiliary\Build\vcvars32.bat" >nul || exit /b 1
if not exist bin mkdir bin
cl /nologo /EHsc /std:c++17 /Fo:bin\test-impact.obj /Fe:bin\test-impact.exe scripts\test-impact.cpp || exit /b 1
bin\test-impact.exe
