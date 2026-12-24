@echo off
cd /d "%~dp0"
echo Nur angedockt testen. DXR-Standbild mit aktuellem HUD fuer maximal 12 Sekunden. ESC beendet die Vorschau.
python -B -u scene.py --wait --uhd --native --passes 12
pause
