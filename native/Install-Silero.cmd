@echo off
setlocal
cd /d "%~dp0"
echo Silero v4 RU. Check model license before use.
echo Installing optional speech in your local profile. No system Python required.
"services\voice\python.exe" -I "services\install-silero.py"
if errorlevel 1 goto fail
echo Installed. Refresh the voice library in Studio.
if not defined CI pause
exit /b 0
:fail
echo Installation failed. Close Studio, check your connection and retry.
if not defined CI pause
exit /b 1
