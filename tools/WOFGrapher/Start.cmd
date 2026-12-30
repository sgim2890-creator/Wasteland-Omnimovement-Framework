@echo off
cd /d "%~dp0"
py -3 -B build_local.py --gui
if errorlevel 1 pause
