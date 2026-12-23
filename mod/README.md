# Building the AC2 VR renderer

Use Windows, Visual Studio with x86 C++ tools, the Windows SDK including fxc, and Khronos OpenXR headers. Set OPENXR_INCLUDE to the absolute include directory containing openxr/openxr.h.

From this folder in Command Prompt, run `scripts\build.bat`. Back up the extracted v3.1 mod folder. With the game closed, copy the newly built bin/d3d9.dll into the installed AC2 VR/bin folder. Keep the release runtime, configuration and art files together. The source archive alone is not a playable installation.
