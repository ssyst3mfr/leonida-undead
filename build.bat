@echo off
rem Compile ZombieMode.asi et les outils de test dans build\. Le mod tourne sur le ViceHook officiel (voir tools\make_release.py).
setlocal
set "VS="
for %%P in ("%ProgramFiles(x86)%" "%ProgramFiles%") do for %%E in (BuildTools Community Professional Enterprise) do (
  if not defined VS if exist "%%~P\Microsoft Visual Studio\2022\%%E\VC\Auxiliary\Build\vcvars64.bat" set "VS=%%~P\Microsoft Visual Studio\2022\%%E"
)
if not defined VS echo Visual Studio 2022 (C++) not found & exit /b 1
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
if not exist build mkdir build
set VH=third_party\vicehook
set COMMON=/nologo /O2 /MT /DNOMINMAX /DWIN32_LEAN_AND_MEAN /utf-8 /W3

echo === ViceHook.lib (liens vers le ViceHook du joueur) ===
lib /nologo /machine:x64 /def:%VH%\ViceHook.def /out:build\ViceHook.lib || exit /b 1

echo === ZombieMode.asi ===
cl %COMMON% /std:c++17 /EHsc /LD /I%VH%\sdk\inc /Fobuild\ /Fe:build\ZombieMode.asi src\zombie.cpp src\net.cpp ^
  /link build\ViceHook.lib user32.lib shell32.lib winmm.lib ole32.lib xaudio2.lib ws2_32.lib winhttp.lib || exit /b 1

echo === nettest.exe (test du reseau hors du jeu) ===
cl %COMMON% /std:c++17 /EHsc /Fobuild\ /Fe:build\nettest.exe tools\nettest.cpp src\net.cpp || exit /b 1

echo === rulestest.exe (test des regles d'apparition hors du jeu) ===
cl %COMMON% /std:c++17 /EHsc /Fobuild\ /Fe:build\rulestest.exe tools\rulestest.cpp || exit /b 1

echo === synctest.exe (test de la synchro de la coop hors du jeu) ===
cl %COMMON% /std:c++17 /EHsc /Fobuild\ /Fe:build\synctest.exe tools\synctest.cpp || exit /b 1

echo === introtest.exe (test de la camera d'introduction hors du jeu) ===
cl %COMMON% /std:c++17 /EHsc /Fobuild\ /Fe:build\introtest.exe tools\introtest.cpp || exit /b 1

echo === box3dlogictest.exe (boite mystere 3D : deroulement, hors du jeu) ===
cl %COMMON% /std:c++17 /EHsc /Fobuild\ /Fe:build\box3dlogictest.exe tools\box3dlogictest.cpp || exit /b 1

echo === box3dgeomtest.exe (boite mystere 3D : geometrie, hors du jeu) ===
cl %COMMON% /std:c++17 /EHsc /Fobuild\ /Fe:build\box3dgeomtest.exe tools\box3dgeomtest.cpp || exit /b 1

echo === box3dnettest.exe (boite mystere 3D : messages de coop, hors du jeu) ===
cl %COMMON% /std:c++17 /EHsc /Fobuild\ /Fe:build\box3dnettest.exe tools\box3dnettest.cpp || exit /b 1

echo === menutest.exe (images du menu F4 hors du jeu : build\menutest.exe dossier) ===
if not exist build\mt mkdir build\mt
cl %COMMON% /W1 /std:c++17 /EHsc /I%VH%\sdk\inc /Fobuild\mt\ /Fe:build\menutest.exe tools\menutest.cpp src\net.cpp ^
  /link user32.lib shell32.lib gdi32.lib ole32.lib winmm.lib xaudio2.lib ws2_32.lib winhttp.lib || exit /b 1
echo === box3dgametest.exe (boite mystere 3D : le vrai code du mod avec un faux jeu) ===
if not exist build\gt mkdir build\gt
cl %COMMON% /W1 /std:c++17 /EHsc /I%VH%\sdk\inc /Fobuild\gt\ /Fe:build\box3dgametest.exe tools\box3dgametest.cpp src\net.cpp ^
  /link user32.lib shell32.lib gdi32.lib ole32.lib winmm.lib xaudio2.lib ws2_32.lib winhttp.lib || exit /b 1
echo === uibake.exe (images de l'interface : build\uibake.exe assets\ui) ===
if not exist build\ub mkdir build\ub
cl %COMMON% /W3 /std:c++17 /EHsc /Fobuild\ub\ /Fe:build\uibake.exe tools\uibake.cpp || exit /b 1
echo OK
