@echo off
setlocal
set EDPT_WORLD_PASSES=1
call "%~dp0Start.cmd" --dlss rr --depth 2 %*
