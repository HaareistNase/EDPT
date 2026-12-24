@echo off
cd /d "%~dp0"
python -B -u scene.py --uhd --passes 16 --show
if errorlevel 1 pause
