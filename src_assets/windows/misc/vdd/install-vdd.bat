@echo off

rem Install the optional Virtual Display Driver bundled with Aurora
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0vdd-setup.ps1" -Action install
exit /b %ERRORLEVEL%
