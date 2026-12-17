@echo off
rem GV: build the Xbox (UWP) app. Libraries: run scripts\deps\build-deps-gv.bat once first.
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul
cd /d %~dp0
rem Stage resources and dependency DLLs next to the project so they go into the package.
robocopy "data\resources" "src\duckstation-uwp\resources" /MIR /NFL /NDL /NJH /NJS /NP >nul
rem Free PS1 BIOS (PCSX-Redux OpenBIOS, MIT) and its licence.
copy /Y "src\duckstation-uwp\gv\openbios.bin" "src\duckstation-uwp\resources\" >nul
copy /Y "src\duckstation-uwp\gv\openbios-LICENSE.txt" "src\duckstation-uwp\resources\" >nul
rem Game Vault logo for "Return to Game Vault" in the pause menu.
copy /Y "src\duckstation-uwp\gv\gamevault-logo.png" "src\duckstation-uwp\resources\fullscreenui\" >nul
for %%F in (cpuinfo freetype harfbuzz jpeg62 libpng16 libsharpyuv libwebp shaderc_shared soundtouch spirv-cross-c-shared zlib1 zstd) do copy /Y "dep\msvc\deps-x64\bin\%%F.dll" "src\duckstation-uwp\" >nul
rem The libraries above are desktop builds: ship Microsoft's C++ runtime with them (app-local, VC++ redist licence).
for /d %%R in ("%VCToolsRedistDir%x64\Microsoft.VC143.CRT") do for %%F in (vcruntime140.dll vcruntime140_1.dll msvcp140.dll) do copy /Y "%%~R\%%F" "src\duckstation-uwp\" >nul
msbuild src\duckstation-uwp\duckstation-uwp.vcxproj -m -p:Platform=x64;Configuration=ReleaseUWP;SolutionDir=%~dp0;WindowsTargetPlatformVersion=10.0.26100.0;AppxBundle=Never;UapAppxPackageBuildMode=SideloadOnly -v:m -nologo
