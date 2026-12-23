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
cl %COMMON% /std:c++17 /EHsc /LD /I%VH%\sdk\inc /Fobuild\ /Fe:build\ZombieMode.asi src\zombie.cpp src\net.cpp ^
  /link build\ViceHook.lib user32.lib winmm.lib ole32.lib xaudio2.lib ws2_32.lib winhttp.lib || exit /b 1

echo === nettest.exe (test du reseau hors du jeu) ===
cl %COMMON% /std:c++17 /EHsc /Fobuild\ /Fe:build\nettest.exe tools\nettest.cpp src\net.cpp || exit /b 1

echo === rulestest.exe (test des regles d'apparition hors du jeu) ===
cl %COMMON% /std:c++17 /EHsc /Fobuild\ /Fe:build\rulestest.exe tools\rulestest.cpp || exit /b 1

echo === introtest.exe (test de la camera d'introduction hors du jeu) ===
cl %COMMON% /std:c++17 /EHsc /Fobuild\ /Fe:build\introtest.exe tools\introtest.cpp || exit /b 1

echo === menutest.exe (images du menu F4 hors du jeu : build\menutest.exe dossier) ===
if not exist build\mt mkdir build\mt
cl %COMMON% /W1 /std:c++17 /EHsc /I%VH%\sdk\inc /Fobuild\mt\ /Fe:build\menutest.exe tools\menutest.cpp src\net.cpp ^
  /link user32.lib gdi32.lib ole32.lib winmm.lib xaudio2.lib ws2_32.lib winhttp.lib || exit /b 1
echo === uibake.exe (images de l'interface : build\uibake.exe assets\ui) ===
if not exist build\ub mkdir build\ub
cl %COMMON% /W3 /std:c++17 /EHsc /Fobuild\ub\ /Fe:build\uibake.exe tools\uibake.cpp || exit /b 1
echo OK
