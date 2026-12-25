@echo off
setlocal
set EDPT_FULL182=1
set EDPT_WORLD_PASSES=1
call "%~dp0Start.cmd" --dlss rr %*
