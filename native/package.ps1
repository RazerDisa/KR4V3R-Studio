$ErrorActionPreference = 'Stop'
$root = Join-Path (Get-Location) 'package/services'
New-Item $root -ItemType Directory -Force | Out-Null
$node = (Get-Command node.exe).Source
Copy-Item $node $root
Copy-Item native/Install-Silero.cmd package
Copy-Item native/Install-NDI.cmd package
& ./native/build-link.ps1
if (!(Test-Path package/Link/KR4V3R-Link.exe)) {throw 'Missing game companion'}
Copy-Item native/services.mjs $root
Copy-Item native/sections.mjs $root
Copy-Item native/updates.mjs $root
Copy-Item native/migrate.mjs $root
Copy-Item native/app-update.mjs $root
Copy-Item native/install-update.py $root
Copy-Item native/twitch-broadcast.py $root
Copy-Item native/studio-import.py $root
Copy-Item native/studio-update.py $root
python tests/broadcast.py
if ($LASTEXITCODE) {throw "Twitch authorization test failed"}
$license = Join-Path (Split-Path $node) LICENSE
if (Test-Path $license) { Copy-Item $license "$root/NODE-LICENSE.txt" }
foreach ($name in @('panel','donate')) {
    $target = Join-Path $root $name
    New-Item $target -ItemType Directory -Force | Out-Null
    foreach ($item in @('package.json','package-lock.json','lib','public','LICENSE','README.md')) {
        if (Test-Path "$name/$item") { Copy-Item "$name/$item" $target -Recurse }
    }
    if ($name -eq 'panel') {
        python native/Panel.py $target
        Copy-Item native/glass "$target/public/glass" -Recurse -Force
        node --check "$target/public/glass/js/settings.js"
        node --check "$target/public/glass/js/overlay.js"
        if ($LASTEXITCODE) { throw "Panel overlay failed" }
        node --check "$target/public/app.js"
        if ($LASTEXITCODE) { throw "Panel syntax error" }
        $p = Join-Path $target 'lib/panel-server.js'
        $src = [IO.File]::ReadAllText($p)
        $before = "server.listen(config.port, '0.0.0.0',"
        if (!$src.Contains($before)) { throw "Unexpected panel bind address" }
        [IO.File]::WriteAllText($p, $src.Replace($before,"server.listen(config.port, '127.0.0.1',"))
    }
    if ($name -eq 'donate') {
        python native/Donate.py $target
        if ($LASTEXITCODE) { throw "Donate Goal theme failed" }
        node --check "$target/public/panel.js"
        if ($LASTEXITCODE) { throw "Donate Goal syntax error" }
    }
    Push-Location $target
    try {
        npm ci --omit=dev --ignore-scripts --no-audit --no-fund
        if ($LASTEXITCODE) { throw "Install failed for $name" }
    } finally { Pop-Location }
}

& ./native/voice.ps1
Copy-Item native/install-silero.py package/services/
& "$root/voice/python.exe" -I tests/native-tools.py $root
if ($LASTEXITCODE) {throw "Offline import and update tests failed"}
if (!(Test-Path "$root/voice/pythonw.exe")) { throw "Missing windowless updater" }
