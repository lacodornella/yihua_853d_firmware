@echo off
rem Monitor serie en directe. Doble clic, o: monitor.cmd COM5
title Monitor Yihua 853D
where python >nul 2>nul || (echo No trobo Python. & pause & exit /b 1)
set "PORT=%~1"
if "%PORT%"=="" set "PORT=COM4"
python -B "%~dp0tools\monitor_viu.py" %PORT%
pause
