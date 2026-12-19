; Nice Rack installer (Inno Setup 6). Built by .github/workflows/windows.yml from the folder that
; packaging/windows/bundle.sh makes:
;   iscc /DAppVersion=0.9.0-beta.1 /DNumericVersion=0.9.0 /DSource=dist\NiceRack packaging\windows\NiceRack.iss
#ifndef AppVersion
  #define AppVersion "0.9.0-beta.1"
#endif
; The file's version in Explorer's Properties, which takes numbers only.
#ifndef NumericVersion
  #define NumericVersion "0.9.0"
#endif
#ifndef Source
  #define Source "..\..\dist\NiceRack"
#endif

[Setup]
AppId={{9BF1700B-B14F-418E-9F6A-0A08A3F2DFE9}
AppName=Nice Rack
AppVersion={#AppVersion}
VersionInfoVersion={#NumericVersion}
AppPublisher=N9BC
DefaultDirName={autopf}\Nice Rack
DefaultGroupName=Nice Rack
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
PrivilegesRequiredOverridesAllowed=dialog
SetupIconFile=nicerack.ico
UninstallDisplayIcon={app}\nicerack.exe
OutputDir=..\..\dist
OutputBaseFilename=NiceRack-{#AppVersion}-setup
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Files]
Source: "{#Source}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\Nice Rack"; Filename: "{app}\nicerack.exe"
Name: "{autodesktop}\Nice Rack"; Filename: "{app}\nicerack.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\nicerack.exe"; Description: "{cm:LaunchProgram,Nice Rack}"; Flags: nowait postinstall skipifsilent

[UninstallRun]
; The window stops the engine it started; this catches an engine left running.
Filename: "{sys}\taskkill.exe"; Parameters: "/F /IM kiwi-rack-engine.exe"; Flags: runhidden; RunOnceId: "StopEngine"
