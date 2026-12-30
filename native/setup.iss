[Setup]
#ifdef NativeOnly
AppId=KR4V3RStudioNative
AppName=KR4V3R Studio Native
AppVersion=0.8.12
SetupIconFile=branding\KR4V3R-Studio.ico
DefaultDirName={localappdata}\Programs\KR4V3R-Studio-Native
#else
AppId=KR4V3RStudio
AppName=KR4V3R Studio
AppVersion=0.8.12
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
[Files]
#ifdef NativeOnly
Source: "..\native-package\*"; DestDir: "{app}"; Excludes: "*.pdb,config\*"; Flags: recursesubdirs createallsubdirs ignoreversion
#else
Source: "..\package\*"; DestDir: "{app}"; Excludes: "*.pdb,config\*"; Flags: recursesubdirs createallsubdirs ignoreversion
#endif
Source: "branding\KR4V3R-Studio.ico"; DestDir: "{app}"; Flags: ignoreversion
[Icons]
#ifdef NativeOnly
Name: "{autoprograms}\KR4V3R Studio Native"; Filename: "{app}\bin\64bit\obs64.exe"; IconFilename: "{app}\KR4V3R-Studio.ico"; Parameters: "--portable"; WorkingDir: "{app}\bin\64bit"
Name: "{autodesktop}\KR4V3R Studio Native"; Filename: "{app}\bin\64bit\obs64.exe"; IconFilename: "{app}\KR4V3R-Studio.ico"; Parameters: "--portable"; WorkingDir: "{app}\bin\64bit"

#else
Name: "{autoprograms}\KR4V3R Studio"; Filename: "{app}\bin\64bit\obs64.exe"; IconFilename: "{app}\KR4V3R-Studio.ico"; Parameters: "--portable"; WorkingDir: "{app}\bin\64bit"
Name: "{autodesktop}\KR4V3R Studio"; Filename: "{app}\bin\64bit\obs64.exe"; IconFilename: "{app}\KR4V3R-Studio.ico"; Parameters: "--portable"; WorkingDir: "{app}\bin\64bit"

#endif
[Run]
Filename: "{app}\bin\64bit\obs64.exe"; Parameters: "--portable"; WorkingDir: "{app}\bin\64bit"; Flags: nowait; Check: RestartStudio

[Code]
function RestartStudio(): Boolean;
begin
  Result := ExpandConstant('{param:STUDIOAUTO|0}') = '1';
end;
