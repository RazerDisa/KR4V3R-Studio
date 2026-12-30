$ErrorActionPreference='Stop'
$vswhere=Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio\Installer\vswhere.exe'
$csc=& $vswhere -latest -products '*' -find 'MSBuild\Current\Bin\Roslyn\csc.exe' | Select-Object -First 1
if (!$csc) { throw 'Roslyn C# compiler required' }
$dir=New-Item -ItemType Directory -Force package/Link
& $csc /nologo /target:winexe /platform:x64 /optimize+ /utf8output /codepage:65001 /win32icon:native/branding/KR4V3R-Studio.ico /out:package/Link/KR4V3R-Link.exe /r:System.Windows.Forms.dll /r:System.Drawing.dll /r:System.Security.dll /r:System.Web.Extensions.dll native/GameLink.cs
if ($LASTEXITCODE) {throw 'Link compilation failed'}
if ($env:GITHUB_ACTIONS -eq 'true') {
    $file=Join-Path $env:RUNNER_TEMP 'link-test.txt'
    Remove-Item $file -ErrorAction SilentlyContinue
    $p=Start-Process "$dir/KR4V3R-Link.exe" -ArgumentList ('--fixture "'+$file+'"') -PassThru
    try {
        for ($i=0;$i -lt 100 -and !(Test-Path $file);$i++) { Start-Sleep -Milliseconds 100 }
        if (!(Test-Path $file)) {throw 'Link local fixture failed to initialize'}
        $info=(Get-Content $file -Raw).Split(' ')
        Add-Type -TypeDefinition @'
using System;
using System.Net.Security;
using System.Net.Sockets;
using System.Text;
using System.IO;
using System.Security.Cryptography;
public static class LinkProbe {
 public static string Read(int port,string pin){
  using(var tcp=new TcpClient("127.0.0.1",port))
  using(var stream=new SslStream(tcp.GetStream(),false,(s,c,ch,e)=>BitConverter.ToString(SHA256.Create().ComputeHash(c.GetRawCertData())).Replace("-","")==pin)){
   stream.ReadTimeout=8000;
   stream.AuthenticateAsClient("link");
   stream.Write(Encoding.ASCII.GetBytes(new string('f',64)),0,64);
   var reader=new StreamReader(stream);
   string sample=reader.ReadLine();
   stream.Write(new byte[]{63},0,1);
   for(int i=0;i<5;i++){
     if(reader.ReadLine()=="{\"kind\":\"pong\"}")return sample;
   }
   throw new IOException("Missing TLS ping reply");
  }
 }
}
'@
        $sample=[LinkProbe]::Read([int]$info[0],$info[1]) | ConvertFrom-Json
        if ($sample.gameId -ne '123' -or $sample.exe -ne 'fixture.exe') {throw 'Link TLS sample invalid'}
        Write-Host 'Link authenticated loopback OK with RTT probe'
    } finally {if(!$p.HasExited){$p.Kill()}}
}
