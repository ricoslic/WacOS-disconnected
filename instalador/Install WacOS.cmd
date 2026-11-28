@echo off
rem WacOS-disconnected: one-time download of the SF Pro / SF Mono fonts (Apples website) and the macOS alert sounds,
rem then the normal WacOS installer (WacOSSetup.exe), which installs them together with WacOS. No cursor download.
cd /d "%~dp0"
echo Downloading the SF Pro and SF Mono fonts from Apple and the macOS alert sounds (one time only)...
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\baixar-apple.ps1" -Fontes "%~dp0fontes" -Sons "%~dp0sons\mac"
echo.
echo Opening the WacOS installer...
start "" "%~dp0WacOSSetup.exe"
