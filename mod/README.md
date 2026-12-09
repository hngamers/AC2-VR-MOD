# Building the AC2 VR renderer

Use Windows, Visual Studio with x86 C++ tools, the Windows SDK including fxc, and Khronos OpenXR headers. Set OPENXR_INCLUDE to the absolute include directory containing openxr/openxr.h.

From this folder in Command Prompt, run `scripts\build.bat stereo-trial`. Back up the extracted V.2.1 Hotfix mod folder. With the game closed, replace its bin/d3d9.dll with stereo-trial/d3d9.dll. Keep the release runtime, configuration and art files together. The source archive alone is not a playable installation.
