@echo off
setlocal
set "DIR=%LOCALAPPDATA%\KR4V3R-Silero"
echo Optional Silero v4 RU. Check model license before use.
echo Requires Python 3.12 x64. Downloads PyTorch CPU and Silero.
if not defined CI pause
py -3.12 -m venv "%DIR%" || goto fail
"%DIR%\Scripts\python.exe" -I -m pip install torch==2.8.0 --index-url https://download.pytorch.org/whl/cpu || goto fail
"%DIR%\Scripts\python.exe" -I -m pip install numpy==2.2.6 omegaconf==2.3.0 || goto fail
curl.exe --fail --retry 2 https://models.silero.ai/models/tts/ru/v4_ru.pt -o "%DIR%\voice.tmp" || goto fail
"%DIR%\Scripts\python.exe" -I -c "import os,hashlib,pathlib,sys;sys.exit(hashlib.sha256((pathlib.Path(os.environ['DIR'])/'voice.tmp').read_bytes()).hexdigest()!='896ab96347d5bd781ab97959d4fd6885620e5aab52405d3445626eb7c1414b00')" || goto fail
move /Y "%DIR%\voice.tmp" "%DIR%\v4_ru.pt" >nul || goto fail
echo Installed. Open TTS in Studio and add Silero.
if not defined CI pause
exit /b 0
:fail
echo Installation failed. Check Python 3.12 and internet access.
if not defined CI pause
exit /b 1
