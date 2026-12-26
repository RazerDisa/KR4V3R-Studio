Add-Type -AssemblyName System.Drawing
Add-Type @'
using System;
using System.Runtime.InteropServices;
using System.Text;
public class Win {
 [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h,IntPtr dc,int flag);
 [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out Rect r);
 [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h,int m,int a,int b);
 [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
 [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h,IntPtr after,int x,int y,int w,int ht,int flags);
 public struct Rect { public int x,y,w,h; }
 public delegate bool Each(IntPtr h,IntPtr arg);
 [DllImport("user32.dll")] public static extern bool EnumWindows(Each cb,IntPtr arg);
 [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
 [DllImport("user32.dll")] public static extern int GetWindowThreadProcessId(IntPtr h,out int pid);
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern int GetWindowText(IntPtr h,StringBuilder txt,int n);
 public static IntPtr other(int id,IntPtr main) {
   IntPtr v=IntPtr.Zero;
   EnumWindows((h,a)=>{int pid; GetWindowThreadProcessId(h,out pid); if(pid==id && IsWindowVisible(h)&&h!=main) {
    var t=new StringBuilder(500);GetWindowText(h,t,500);Rect r;GetClientRect(h,out r);if(r.w>110&&r.h>60){Console.WriteLine(t); v=h;return false;}}return true;},IntPtr.Zero);
   return v;
 }
}
'@
function Snap($win,$name) {
 Start-Sleep -Milliseconds 650
 $r=[Win+Rect]::new()
 [void][Win]::GetClientRect($win,[ref]$r)
 Write-Host "$name $($r.w) x $($r.h)"
 if ($r.w -lt 100){return}
 $img=[Drawing.Bitmap]::new($r.w,$r.h)
 $g=[Drawing.Graphics]::FromImage($img)
 $dc=$g.GetHdc()
 [void][Win]::PrintWindow($win,$dc,3)
 $g.ReleaseHdc($dc)
 $img.Save("$pwd/shots/$name.png",[Drawing.Imaging.ImageFormat]::Png)
 $g.Dispose();$img.Dispose()
}
function Press($win,$x,$y) {
 [void][Win]::SetForegroundWindow($win)
 $xy=$y*65536+$x
 [void][Win]::PostMessage($win,512,0,$xy)
 Start-Sleep -Milliseconds 100
 [void][Win]::PostMessage($win,513,1,$xy)
 Start-Sleep -Milliseconds 100
 [void][Win]::PostMessage($win,514,0,$xy)
 Start-Sleep -Milliseconds 400
}
New-Item app/config/obs-studio/basic/scenes -ItemType Directory -Force
Set-Content app/config/obs-studio/user.ini "[General]`nFirstRun=true`n[Basic]`nSceneCollection=Демо`nSceneCollectionFile=demo"
@'
{"name":"Демо","current_scene":"Игра","current_program_scene":"Игра","scene_order":[{"name":"Начало"},{"name":"Игра"},{"name":"Общение"},{"name":"Перерыв"}],"sources":[{"name":"Начало","id":"scene","settings":{"items":[]}},{"name":"Игра","id":"scene","settings":{"items":[{"name":"Фон","visible":true,"id":1},{"name":"Музыка","visible":true,"id":2}]}},{"name":"Общение","id":"scene","settings":{"items":[]}},{"name":"Перерыв","id":"scene","settings":{"items":[]}},{"name":"Фон","id":"color_source","versioned_id":"color_source_v3","settings":{"color":4281287702,"width":1920,"height":1080}},{"name":"Музыка","id":"ffmpeg_source","settings":{}}]}
'@ | Set-Content app/config/obs-studio/basic/scenes/demo.json
$p=Start-Process "$pwd/app/bin/64bit/obs64.exe" -WorkingDirectory "$pwd/app/bin/64bit" -ArgumentList '--portable --disable-updater --disable-shutdown-check' -PassThru
try {
 Start-Sleep 12
 $p.Refresh()
 $main=$p.MainWindowHandle
 Write-Host $p.MainWindowTitle
 [void][Win]::SetWindowPos($main,0,0,0,1510,980,0)
 $n=0
 foreach ($mx in 26,104,181,260,362,478,585,675){
   Press $main $mx 11
   $menu=[Win]::other($p.Id,$main)
   if($menu -ne 0){
     Snap $menu "menu$n"
     [void][Win]::PostMessage($menu,256,27,0)
     [void][Win]::PostMessage($menu,257,27,0)
     Start-Sleep -Milliseconds 300
   }
   $n++
 }
 Press $main 35 609
 $other=[Win]::other($p.Id,$main)
 if($other -ne 0){
   Press $other 86 163
   Press $other 951 34
   Start-Sleep -Milliseconds 400
   $popup=[Win]::other($p.Id,$other)
   foreach ($key in 35,13){
     foreach ($w in @($popup,$other)){
       if($w -ne 0 -and $w -ne $main){
        [void][Win]::PostMessage($w,256,$key,0)
        [void][Win]::PostMessage($w,257,$key,0)
       }
     }
     Start-Sleep -Milliseconds 250
   }
   $n=0
   foreach ($x in 245,335,400,480,555){
     Press $other $x 73
     Snap $other "adv$n"
     $n++
   }
 }
} finally { Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue }
