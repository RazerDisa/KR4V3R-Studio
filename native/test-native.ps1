$ErrorActionPreference = 'Stop'
$app = Join-Path $env:RUNNER_TEMP 'StudioNative'
$setup = Resolve-Path native-installer/KR4V3R-Studio-Native-Setup-x64.exe
$install = Start-Process $setup -Wait -PassThru -ArgumentList "/TYPE=standard /VERYSILENT /SUPPRESSMSGBOXES /NORESTART /DIR=`"$app`""
if ($install.ExitCode) {throw "Native installation failed: $($install.ExitCode)"}
foreach ($file in 'bin/64bit/studio-runtime.exe','bin/64bit/KR4V3R-Studio.exe','Link/KR4V3R-Link.exe','Install-NDI.cmd','native.build'){
    if (!(Test-Path "$app/$file")) {throw "Missing $file"}
}
if ((Test-Path "$app/services/node.exe") -or (Test-Path "$app/services/voice/python.exe")) {throw 'Legacy runtime in Native'}
if (Get-ChildItem $app -Recurse -File -Include libcef.dll,obs-browser.dll) {throw "Browser in standard install"}
$env:KR4V3R_UI_CHECK='1'
$env:KR4V3R_NATIVE_ONLY='1'
$env:APPDATA="$env:RUNNER_TEMP/empty-obs"
$bin="$app/bin/64bit"
$p=Start-Process "$bin/KR4V3R-Studio.exe" -WorkingDirectory $bin -ArgumentList '--portable --disable-updater --disable-shutdown-check' -PassThru
try {
    for ($i=0; $i -lt 75; ++$i) {
        Start-Sleep 1
        $log=Get-ChildItem "$app/config/obs-studio/logs" -Filter '*.txt' -ErrorAction SilentlyContinue | Sort-Object LastWriteTime | Select-Object -Last 1
        if ($p.HasExited) {break}
        if ($log -and (Select-String -Path $log.FullName -SimpleMatch -Pattern 'Studio native-only startup verified' -Quiet) -and (Select-String -Path $log.FullName -SimpleMatch -Pattern 'Studio looks verified' -Quiet) -and (Select-String -Path $log.FullName -SimpleMatch -Pattern 'Studio Link TLS game desktop and outage verified' -Quiet) -and (Select-String -Path $log.FullName -SimpleMatch -Pattern 'Studio native alert' -Quiet)) {break}
    }
    if (!$log) {throw 'No startup log'}
    Get-Content $log.FullName -Tail 60
    Select-String -Path $log.FullName -Pattern 'Studio (window|dock .*) minimum|Studio look ' | ForEach-Object {$_.Line}
    if ($p.HasExited) {throw "Studio stopped: $($p.ExitCode)"}
    foreach ($needle in 'Studio native-only startup verified','Studio looks verified','Studio preview limit verified','Studio overlay sizes verified','Studio native online voices and effects verified','Studio Link TLS game desktop and outage verified','Studio native automation and speech source verified','Studio native polls predictions and library verified','Studio native donation source and manual entry verified','Studio native donate designs verified','Studio native alert picture and sound verified','Studio fits a small screen','Studio common widget and startup shortcut verified') {
        if (!(Select-String -Path $log.FullName -SimpleMatch -Pattern $needle -Quiet)) {throw "Missing check: $needle"}
    }
    if ($p.Modules | Where-Object { $_.ModuleName -in 'obs-browser.dll','libcef.dll' }) {throw 'Unexpected browser'}
    if (Get-CimInstance Win32_Process -Filter "ParentProcessId = $($p.Id)" | Where-Object { $_.Name -in 'python.exe','node.exe','obs-browser-page.exe' }) {throw 'Unexpected runtime'}
} finally {
    if (!$p.HasExited) { $p.Kill(); $p.WaitForExit() }
}
