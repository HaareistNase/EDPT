@echo off
setlocal
set EDPT_WORLD_PASSES=2
call "%~dp0Start.cmd" --dlss rr %*
