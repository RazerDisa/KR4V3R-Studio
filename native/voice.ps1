$ErrorActionPreference = 'Stop'
$voice = New-Item -ItemType Directory -Force package/services/voice
function Get-Zip($url,$file,$dest) {
    curl.exe -fsSL --retry 3 --max-time 150 $url -o $file
    if ($LASTEXITCODE) {throw "Download failed: $url"}
    $expected = if ($file -eq 'python.zip') {'4ACBED6DD1C744B0376E3B1CF57CE906F9DC9E95E68824584C8099A63025A3C3'} else {'961D5FF98A17F4AA6DE69864D0AA71FA5BAC682301D2B5D17A3F24C5C99A46D4'}
    if ((Get-FileHash $file).Hash -ne $expected) { throw "Checksum mismatch: $file" }
    Expand-Archive $file -DestinationPath $dest -Force
}
Get-Zip 'https://www.python.org/ftp/python/3.12.10/python-3.12.10-embed-amd64.zip' python.zip $voice.FullName
$wheel = (Invoke-RestMethod https://pypi.org/pypi/vosk/0.3.45/json).urls | Where-Object filename -like '*win_amd64.whl'
if (!$wheel) {throw 'No Vosk wheel'}
curl.exe -fsSL --retry 3 $wheel.url -o vosk.zip
if ((Get-FileHash vosk.zip).Hash -ne $wheel.digests.sha256) {throw 'Invalid wheel'}
Expand-Archive vosk.zip -DestinationPath $voice.FullName
Get-Zip 'https://alphacephei.com/vosk/models/vosk-model-small-ru-0.22.zip' model.zip $voice.FullName
Copy-Item native/voice.py $voice.FullName
Push-Location $voice.FullName
try {
    ./python.exe -I voice.py 48000 клип --test
    if ($LASTEXITCODE) {throw 'Voice smoke test failed'}
} finally { Pop-Location }

$ws = (Invoke-RestMethod https://pypi.org/pypi/websockets/15.0.1/json).urls | Where-Object filename -eq 'websockets-15.0.1-py3-none-any.whl'
if (!$ws) { throw 'Missing WebSocket wheel' }
curl.exe -fsSL --retry 3 $ws.url -o websocket.zip
if ((Get-FileHash websocket.zip).Hash -ne $ws.digests.sha256) {throw 'Invalid WebSocket wheel'}
Expand-Archive websocket.zip -DestinationPath $voice.FullName
Copy-Item native/twitch-broadcast.py package/services/
Copy-Item native/automation.py package/services/
& "$($voice.FullName)/python.exe" -I package/services/automation.py test
if ($LASTEXITCODE) {throw 'EventSub offline smoke test failed'}
