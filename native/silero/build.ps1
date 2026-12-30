$ErrorActionPreference='Stop'
$torch = 'https://download.pytorch.org/whl/cpu/torch-2.8.0%2Bcpu-cp312-cp312-win_amd64.whl'
$archive = Join-Path $env:RUNNER_TEMP 'torch-cpu.zip'
curl.exe -fsSL --retry 3 --max-time 600 $torch -o $archive
if ($LASTEXITCODE -or (Get-FileHash $archive).Hash -ne '2be20b2c05a0cce10430cc25f32b689259640d273232b2de357c35729132256d') {throw 'Unexpected CPU SDK'}
$build = New-Item "$env:RUNNER_TEMP/torch-native" -ItemType Directory -Force
$dst = New-Item native-package/services/silero -ItemType Directory -Force
$source = (Resolve-Path native/silero/engine.cpp).Path
# Extract headers, C++ import libraries, CPU DLLs and notices only.
$zip = [IO.Compression.ZipFile]::OpenRead($archive)
try {
    foreach ($entry in $zip.Entries) {
        $path=$entry.FullName
        if ($path -match '(^|/)\.\.(/|$)' -or !$entry.Name) {continue}
        if ($path -match '^torch/include/' -or $path -match '^torch/lib/(torch|torch_cpu|c10)\.lib$') {
            $to=Join-Path $build.FullName $path
        } elseif ($path -match '^torch/lib/(torch|torch_cpu|c10|asmjit|fbgemm|libiomp5md|uv|shm)\.dll$' -or $path -match 'dist-info/(LICENSE|NOTICE)$') {
            $to=Join-Path $dst.FullName $entry.Name
        } else {continue}
        [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($to)) | Out-Null
        [IO.Compression.ZipFileExtensions]::ExtractToFile($entry,$to,$true)
    }
} finally {$zip.Dispose()}
$vswhere=Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio/Installer/vswhere.exe'
$vs=& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
Push-Location $build.FullName
try {
    @"
@echo off
call "$vs\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 || exit /b 1
cl /nologo /LD /EHsc /std:c++17 /MD /O2 /bigobj /utf-8 /DNOMINMAX /I torch\include /I torch\include\torch\csrc\api\include "$source" /link /LIBPATH:torch\lib torch.lib torch_cpu.lib c10.lib /OUT:kr-voice.dll
"@ | Set-Content compile.cmd -Encoding ascii
    & .\compile.cmd
    if ($LASTEXITCODE) {throw 'Native Silero build failed'}
    Copy-Item kr-voice.dll $dst.FullName
} finally {Pop-Location}
$csc=& $vswhere -latest -products '*' -find 'MSBuild\Current\Bin\Roslyn\csc.exe' | Select-Object -First 1
& $csc /nologo /target:winexe /platform:x64 /optimize+ /utf8output /codepage:65001 /win32icon:native/branding/KR4V3R-Studio.ico /out:native-package/Install-Voices.exe /r:System.Windows.Forms.dll /r:System.IO.Compression.dll /r:System.IO.Compression.FileSystem.dll native/silero/Install.cs
if ($LASTEXITCODE) {throw 'Voice installer build failed'}
$install=Start-Process ./native-package/Install-Voices.exe -ArgumentList '--test' -PassThru -Wait
if ($install.ExitCode) {throw 'Voice installer test failed'}
& ./native-package/bin/64bit/studio-runtime.exe silero --test
if ($LASTEXITCODE) {throw 'Five voice synthesis failed'}
