@echo off
rem Compile ViceHook.dll (branche larp-support, MIT) et ZombieMode.asi dans build\
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
if not exist build mkdir build
set VH=third_party\vicehook
set MH=third_party\minhook
set COMMON=/nologo /O2 /MT /DNOMINMAX /DWIN32_LEAN_AND_MEAN /utf-8 /W3

echo === ViceHook.dll ===
cl %COMMON% /std:c++17 /EHa /LD /I%MH%\include /Fobuild\ /Fe:build\ViceHook.dll ^
  %VH%\src\core.cpp %VH%\src\overlay.cpp %VH%\src\console.cpp %VH%\src\trace.cpp %VH%\src\input.cpp %VH%\src\spawn.cpp ^
  %MH%\src\buffer.c %MH%\src\hook.c %MH%\src\trampoline.c %MH%\src\hde\hde64.c ^
  /link psapi.lib user32.lib gdi32.lib ole32.lib || exit /b 1

echo === ZombieMode.asi ===
cl %COMMON% /std:c++17 /EHsc /LD /I%VH%\sdk\inc /Fobuild\ /Fe:build\ZombieMode.asi src\zombie.cpp ^
  /link build\ViceHook.lib user32.lib winmm.lib ole32.lib xaudio2.lib || exit /b 1
echo OK
