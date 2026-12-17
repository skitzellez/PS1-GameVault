@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul
cd /d %~dp0
msbuild duckstation.sln -t:duckstation-uwp -m -p:Platform=x64;Configuration=ReleaseUWP;WindowsTargetPlatformVersion=10.0.26100.0 -v:m -nologo
