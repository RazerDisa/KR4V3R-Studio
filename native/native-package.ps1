# Stage a portable build with Vosk and no embedded scripting runtimes.
$ErrorActionPreference = 'Stop'
$dst = Join-Path (Get-Location) 'native-package'
if (Test-Path $dst) { throw 'Use an empty staging directory for native-package' }
New-Item $dst -ItemType Directory | Out-Null
Get-ChildItem package | Where-Object { $_.Name -notin 'services','config','Install-Silero.cmd' } | ForEach-Object {
    Copy-Item $_.FullName $dst -Recurse
}
$voice = New-Item "$dst/services/voice" -ItemType Directory -Force
$vosk = New-Item "$voice/vosk" -ItemType Directory
Copy-Item package/services/voice/vosk/*.dll $vosk
Copy-Item package/services/voice/vosk-model-small-ru-0.22 $voice -Recurse
Get-ChildItem package/services/voice -Filter 'vosk-*.dist-info' | ForEach-Object {
    Copy-Item $_.FullName $voice -Recurse
}
Set-Content "$dst/native.build" "Native" -Encoding ascii
Copy-Item docs/native.ru.md,docs/two-pc.ru.md $dst
if (Get-ChildItem $dst -Recurse -File -Include node.exe,python*.exe,python*.dll,python*.zip) {
    throw 'Unexpected interpreter in native package'
}
$exe = Join-Path $dst 'bin/64bit/studio-runtime.exe'
if (!(Test-Path $exe)) { throw 'Missing runtime' }
if (!(Test-Path "$dst/bin/64bit/tls/qschannelbackend.dll")) { throw 'Missing Schannel backend' }
& $exe tls
if ($LASTEXITCODE) {throw 'Native TLS unavailable'}
& $exe test
if ($LASTEXITCODE) {throw 'Native self test failed'}
python tests/runtime.py $exe
if ($LASTEXITCODE) {throw 'Native transfer tests failed'}
Push-Location $voice
try {
    & $exe voice 48000 клип --test
    if ($LASTEXITCODE) {throw 'Native Vosk test failed'}
} finally {Pop-Location}

& ./native/silero/build.ps1
if ($LASTEXITCODE) {throw "Native voices failed"}
