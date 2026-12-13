@echo off

rem Remove the optional Virtual Display Driver if the Aurora installer created it
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0vdd-setup.ps1" -Action uninstall
exit /b %ERRORLEVEL%
