[Setup]
AppId=KR4V3RStudio
AppName=KR4V3R Studio
AppVersion=0.8.0
DefaultDirName={localappdata}\Programs\KR4V3R-Studio
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\installer
OutputBaseFilename=KR4V3R-Studio-Setup-x64
Compression=lzma2/fast
SolidCompression=yes
UninstallDisplayIcon={app}\bin\64bit\obs64.exe
DisableProgramGroupPage=yes
[Languages]
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl"
[Files]
Source: "..\package\*"; DestDir: "{app}"; Excludes: "*.pdb,config\*"; Flags: recursesubdirs createallsubdirs ignoreversion
[Icons]
Name: "{autoprograms}\KR4V3R Studio"; Filename: "{app}\bin\64bit\obs64.exe"; Parameters: "--portable"; WorkingDir: "{app}\bin\64bit"
Name: "{autodesktop}\KR4V3R Studio"; Filename: "{app}\bin\64bit\obs64.exe"; Parameters: "--portable"; WorkingDir: "{app}\bin\64bit"
