@echo off
cd /d "%~dp0"
python -B -u scene.py --wait --uhd --passes 16
pause
