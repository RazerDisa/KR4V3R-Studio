@echo off
setlocal
cd /d "%~dp0"
echo Silero v4 RU. Check model license before use.
echo Installing optional speech in your local profile. No system Python required.
if exist "services\voice\python.exe" goto ready
if not defined CI goto fail
if not exist "install-silero.py" goto fail
mkdir services\voice
mkdir services\panel\lib\tts
copy /Y install-silero.py services\ >nul || goto fail
copy /Y silero-worker.py services\panel\lib\tts\ >nul || goto fail
curl.exe -fsSL --retry 3 https://www.python.org/ftp/python/3.12.10/python-3.12.10-embed-amd64.zip -o services\python.zip || goto fail
powershell.exe -NoProfile -Command "$ErrorActionPreference='Stop'; if ((Get-FileHash services\python.zip).Hash -ne '4ACBED6DD1C744B0376E3B1CF57CE906F9DC9E95E68824584C8099A63025A3C3') {exit 1}; Expand-Archive services\python.zip -DestinationPath services\voice" || goto fail
:ready
"services\voice\python.exe" -I "services\install-silero.py"
if errorlevel 1 goto fail
echo Installed. Refresh the voice library in Studio.
if not defined CI pause
exit /b 0
:fail
echo Installation failed. Close Studio, check your connection and retry.
if not defined CI pause
exit /b 1
