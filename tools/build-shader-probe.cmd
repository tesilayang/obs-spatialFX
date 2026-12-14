@echo off
call shared\toolchain\msvc\setup_x64.bat
cl /nologo /utf-8 /EHsc /std:c++17 /Ishared\toolchain\third_party\obs-studio-32.0.0\libobs /Ibuild\generated tools\shader_probe.cpp /Fe:build\shader-probe.exe /Fo:build\shader-probe.obj /link shared\toolchain\sdk\obs.lib
