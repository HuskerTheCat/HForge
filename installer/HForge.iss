; builds build\installer\HForge-Setup.exe, run: ISCC.exe installer\HForge.iss
; installs just for the current user, so the sounds folders stay writable

[Setup]
AppName=HForge
AppVersion=0.1
AppPublisher=Husker
DefaultDirName={autopf}\HForge
DefaultGroupName=HForge
PrivilegesRequired=lowest
OutputDir=..\build\installer
OutputBaseFilename=HForge-Setup
SetupIconFile=..\assets\hforge.ico
UninstallDisplayIcon={app}\HForge.exe
Compression=lzma2
SolidCompression=yes
ArchitecturesInstallIn64BitMode=x64compatible
WizardStyle=modern

[Tasks]
Name: desktopicon; Description: "Put a shortcut on the desktop"

[Files]
Source: "..\build\HForge_artefacts\Release\HForge.exe"; DestDir: "{app}"
; the C++ runtime the build copies next to the exe, a fresh Windows doesn't have it
Source: "..\build\HForge_artefacts\Release\*.dll"; DestDir: "{app}"
Source: "..\instruments\*"; DestDir: "{app}\instruments"; Flags: recursesubdirs
Source: "..\samples\*"; DestDir: "{app}\samples"; Flags: recursesubdirs
Source: "..\loops\*"; DestDir: "{app}\loops"; Flags: recursesubdirs skipifsourcedoesntexist
Source: "..\lib\*"; DestDir: "{app}\lib"; Flags: recursesubdirs

[Dirs]
Name: "{app}\plugins"
Name: "{app}\loops"

[Icons]
Name: "{group}\HForge"; Filename: "{app}\HForge.exe"
Name: "{autodesktop}\HForge"; Filename: "{app}\HForge.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\HForge.exe"; Description: "Open HForge"; Flags: postinstall nowait skipifsilent
