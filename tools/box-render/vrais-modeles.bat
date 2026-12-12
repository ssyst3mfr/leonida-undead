@echo off
rem Double-clic : rend les vrais modeles des armes de la boite mystere depuis ton jeu (voir vrais-modeles.ps1).
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0vrais-modeles.ps1" %*
pause
