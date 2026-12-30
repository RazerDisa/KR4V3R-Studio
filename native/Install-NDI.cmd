@echo off
setlocal
cd /d "%~dp0"
echo KR4V3R Studio - optional DistroAV 6.2.2 receiver
echo Close Studio first. Install the NDI Runtime 6.3+ from ndi.video separately.
echo The portable plugin will be downloaded from the DistroAV GitHub release.
if not defined CI pause
powershell.exe -NoProfile -Command "$ErrorActionPreference='Stop'; if (Get-Process obs64,KR4V3R-Studio -ErrorAction SilentlyContinue) {throw 'Close Studio and OBS first'}; $dir=Join-Path $env:TEMP ([guid]::NewGuid().ToString()); [IO.Directory]::CreateDirectory($dir) | Out-Null; try { $zip=Join-Path $dir 'plugin.zip'; $extract=Join-Path $dir 'out'; [Net.ServicePointManager]::SecurityProtocol=[Net.SecurityProtocolType]::Tls12; (New-Object Net.WebClient).DownloadFile('https://github.com/DistroAV/DistroAV/releases/download/6.2.2/distroav-6.2.2-windows-x64-portable.zip',$zip); $sum=[BitConverter]::ToString([Security.Cryptography.SHA256]::Create().ComputeHash([IO.File]::ReadAllBytes($zip))).Replace('-',''); if($sum -ne 'fae95a46683c7326c14dcc1d8c2782e4f0b510db99e0ea423e6a07142c3ceb6b'){throw 'Invalid plugin digest'}; [Reflection.Assembly]::LoadWithPartialName('System.IO.Compression.FileSystem')|Out-Null; [IO.Compression.ZipFile]::ExtractToDirectory($zip,$extract); $dll='obs-plugins\64bit\distroav.dll'; $data='data\obs-plugins\distroav'; if ((Test-Path $dll) -or (Test-Path $data)) {throw 'DistroAV already present. No files replaced.'}; if(!(Test-Path (Join-Path $extract $dll)) -or !(Test-Path (Join-Path $extract ($data+'\locale\en-US.ini')))){throw 'Invalid archive layout'}; New-Item -ItemType Directory -Force data\obs-plugins,obs-plugins\64bit|Out-Null; Copy-Item (Join-Path $extract $data) $data -Recurse; Copy-Item (Join-Path $extract $dll) $dll; Write-Host 'DistroAV installed. Restart Studio.' } finally {Remove-Item $dir -Recurse -Force}"
if errorlevel 1 goto failed
if not defined CI pause
exit /b 0
:failed
if not defined CI pause
exit /b 1
