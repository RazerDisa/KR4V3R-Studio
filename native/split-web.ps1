$ErrorActionPreference='Stop'
$root=(Resolve-Path native-package).Path
$files='obs-browser.dll','obs-browser-page.exe','libcef.dll','chrome_elf.dll','chrome_100_percent.pak','chrome_200_percent.pak','resources.pak','v8_context_snapshot.bin','icudtl.dat'
Get-ChildItem $root -File -Recurse | Where-Object { $_.Name -in $files } | ForEach-Object {
    $out=Join-Path native-web ([IO.Path]::GetRelativePath($root,$_.FullName))
    New-Item (Split-Path $out) -ItemType Directory -Force | Out-Null
    Move-Item -LiteralPath $_.FullName -Destination $out
}
if (!(Test-Path native-web/obs-plugins/64bit/obs-browser.dll)) {throw 'Browser plugin missing'}
