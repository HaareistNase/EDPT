@echo off
setlocal
cd /d "%~dp0"
title EDPT V20.2 UHD DLSS Quality - Live DXR
python -B -u sync.py %*
if errorlevel 1 (
 echo Fehler beim Live-Start. Details siehe Konsole und Fehler.log.
 pause
 exit /b 1
)
