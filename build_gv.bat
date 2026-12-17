@echo off
rem GV: build the Xbox (UWP) app. Libraries: run scripts\deps\build-deps-gv.bat once first.
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul
cd /d %~dp0
msbuild src\duckstation-uwp\duckstation-uwp.vcxproj -m -p:Platform=x64;Configuration=ReleaseUWP;SolutionDir=%~dp0;WindowsTargetPlatformVersion=10.0.26100.0;AppxBundle=Never;UapAppxPackageBuildMode=SideloadOnly -v:m -nologo
