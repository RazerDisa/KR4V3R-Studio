[Setup]
#ifdef NativeOnly
AppId=KR4V3RStudioNative
AppName=KR4V3R Studio Native
AppVersion=0.8.20
SetupIconFile=branding\KR4V3R-Studio.ico
DefaultDirName={localappdata}\Programs\KR4V3R-Studio-Native
#else
AppId=KR4V3RStudio
AppName=KR4V3R Studio
AppVersion=0.8.20
SetupIconFile=branding\KR4V3R-Studio.ico
DefaultDirName={localappdata}\Programs\KR4V3R-Studio
#endif
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
#ifdef NativeOnly
OutputDir=..\native-installer
OutputBaseFilename=KR4V3R-Studio-Native-Setup-x64
#else
OutputDir=..\installer
OutputBaseFilename=KR4V3R-Studio-Setup-x64
#endif
Compression=lzma2/fast
SolidCompression=yes
UninstallDisplayIcon={app}\KR4V3R-Studio.ico
DisableProgramGroupPage=yes
[Languages]
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl"
#ifdef NativeOnly
[Types]
Name: "standard"; Description: "Студия и модуль голосов"
Name: "web"; Description: "Студия, голоса и веб-источники"
Name: "compact"; Description: "Только студия"
Name: "custom"; Description: "Выбор компонентов"; Flags: iscustom
[Components]
Name: "core"; Description: "KR4V3R Studio"; Types: standard web compact custom; Flags: fixed
Name: "voices"; Description: "Голоса Silero (модель загружается отдельно)"; Types: standard web
Name: "browser"; Description: "Chromium для HTML и внешних плееров"; Types: web
#endif
[Files]
#ifdef NativeOnly
Source: "..\native-package\*"; DestDir: "{app}"; Excludes: "*.pdb,config\*,services\silero\*,Install-Voices.exe"; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "..\native-package\services\silero\*"; DestDir: "{app}\services\silero"; Components: voices; Flags: ignoreversion
Source: "..\native-package\Install-Voices.exe"; DestDir: "{app}"; Components: voices; Flags: ignoreversion
Source: "..\native-web\*"; DestDir: "{app}"; Components: browser; Flags: recursesubdirs ignoreversion
#else
Source: "..\package\*"; DestDir: "{app}"; Excludes: "*.pdb,config\*"; Flags: recursesubdirs createallsubdirs ignoreversion
#endif
Source: "branding\KR4V3R-Studio.ico"; DestDir: "{app}"; Flags: ignoreversion
[Icons]
#ifdef NativeOnly
Name: "{autoprograms}\KR4V3R Studio Native"; Filename: "{app}\bin\64bit\KR4V3R-Studio.exe"; IconFilename: "{app}\KR4V3R-Studio.ico"; Parameters: "--portable"; WorkingDir: "{app}\bin\64bit"
Name: "{autodesktop}\KR4V3R Studio Native"; Filename: "{app}\bin\64bit\KR4V3R-Studio.exe"; IconFilename: "{app}\KR4V3R-Studio.ico"; Parameters: "--portable"; WorkingDir: "{app}\bin\64bit"

#else
Name: "{autoprograms}\KR4V3R Studio"; Filename: "{app}\bin\64bit\KR4V3R-Studio.exe"; IconFilename: "{app}\KR4V3R-Studio.ico"; Parameters: "--portable"; WorkingDir: "{app}\bin\64bit"
Name: "{autodesktop}\KR4V3R Studio"; Filename: "{app}\bin\64bit\KR4V3R-Studio.exe"; IconFilename: "{app}\KR4V3R-Studio.ico"; Parameters: "--portable"; WorkingDir: "{app}\bin\64bit"

#endif
[InstallDelete]
; The program had the name of the original OBS up to 0.8.19.
Type: files; Name: "{app}\bin\64bit\obs64.exe"
[UninstallDelete]
#ifdef NativeOnly
Type: files; Name: "{userstartup}\KR4V3R Studio Native.lnk"
#else
Type: files; Name: "{userstartup}\KR4V3R Studio.lnk"
#endif
[Run]
Filename: "{app}\bin\64bit\KR4V3R-Studio.exe"; Parameters: "--portable"; WorkingDir: "{app}\bin\64bit"; Flags: nowait; Check: RestartStudio

[Code]
function RestartStudio(): Boolean;
begin
  Result := ExpandConstant('{param:STUDIOAUTO|0}') = '1';
end;

// Autostart, pinned and copied shortcuts of the user still point to the old file. Only the ones of this folder are changed.
procedure MoveShortcuts(Folder: String);
var
  Row: TFindRec;
  Shell, Link: Variant;
begin
  if not FindFirst(Folder + '\*.lnk', Row) then exit;
  try
    repeat
      try
        Shell := CreateOleObject('WScript.Shell');
        Link := Shell.CreateShortcut(Folder + '\' + Row.Name);
        if CompareText(Link.TargetPath, ExpandConstant('{app}\bin\64bit\obs64.exe')) = 0 then
        begin
          Link.TargetPath := ExpandConstant('{app}\bin\64bit\KR4V3R-Studio.exe');
          Link.Save;
        end;
      except
        Log('Shortcut skipped: ' + Row.Name);
      end;
    until not FindNext(Row);
  finally
    FindClose(Row);
  end;
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep <> ssPostInstall then exit;
  MoveShortcuts(ExpandConstant('{userstartup}'));
  MoveShortcuts(ExpandConstant('{userdesktop}'));
  MoveShortcuts(ExpandConstant('{userappdata}\Microsoft\Internet Explorer\Quick Launch\User Pinned\TaskBar'));
end;
