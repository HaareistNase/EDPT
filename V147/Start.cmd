@echo off
cd /d "%~dp0"
python -B -u scene.py --large --interactive --passes 24 %*
if errorlevel 1 pause
