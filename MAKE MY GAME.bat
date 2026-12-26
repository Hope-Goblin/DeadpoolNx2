@echo off
rem Deadpool for the Switch 2, from your own Xbox 360 copy, with Docker Desktop. Drag the game folder onto this file.
rem   set JOBS=1    first, in a Command Prompt: less memory
setlocal
title Deadpool for the Switch 2
cd /d "%~dp0"
set "GAME=%~f1"
if "%~1"=="" goto how
if not exist "%GAME%\default.xex" goto how
set "SHADERS="
if exist "deadpool-nx-v1.0.3.zip" set "SHADERS=deadpool-nx-v1.0.3.zip"
if not defined SHADERS goto noshaders
docker info >nul 2>&1 || goto nodocker
if "%JOBS%"=="" set JOBS=2
if not exist out mkdir out
echo === The tools (the first time is slow)
docker build -t deadpool-sw2 switch2/docker || goto failed
echo === The game (the first time takes hours)
docker run --rm -e JOBS=%JOBS% -e "SHADERS=%SHADERS%" -v deadpool-nx2-work:/port -v "%cd%:/source:ro" -v "%GAME%:/game:ro" -v "%cd%\out:/result" deadpool-sw2 bash /source/make-my-game.sh || goto failed
echo.
echo DONE. Copy the two folders in out\sd to the root of the SD card,
echo and your game folder into deadpool-game on the card. START HERE.txt has the rest.
start "" "%cd%\out\sd"
goto end
:how
echo Drag your game folder onto MAKE MY GAME.bat. It is the folder that has default.xex and TransGame in it.
echo With an .iso, unpack it first: extract-xiso -x Deadpool.iso
goto end
:noshaders
echo The shaders are missing. Download deadpool-nx-v1.0.3.zip, not a newer version, from BanhMi93P's page and put it in this
echo folder, still zipped:
echo   https://github.com/BanhMi93P/deadpool-nx/releases/tag/v1.0.3
goto end
:nodocker
echo Docker Desktop is not running. Install it from https://www.docker.com/products/docker-desktop/ , open it, wait until
echo it says "Engine running", and try again.
goto end
:failed
echo.
echo It did not finish. The lines above say why. What was done is kept: you can simply try again.
echo If it says "Killed", there is too little memory: in a Command Prompt here, type  set JOBS=1  and start it from there.
:end
echo.
pause
