; PlayTape Inno Setup Script
; M5-F: Per-Game Capture Profiles, 4:3 Stretched Fix & Responsive Game UI

#define MyAppName "PlayTape"
#define MyAppVersion "0.20.0-alpha.3"
#define MyAppPublisher "PlayTape Authors"
#define MyAppURL "https://erza.studio/"
#define MyAppExeName "PlayTape.exe"
#ifndef StageDir
  #define StageDir "..\dist\staging"
#endif

[Setup]
AppId={{8B5C9F1A-3E2D-4C5A-9D7E-8F1A2B3C4D5E}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} v{#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}
AppUpdatesURL={#MyAppURL}
DefaultDirName={localappdata}\Programs\PlayTape
DefaultGroupName={#MyAppName}
AllowNoIcons=yes
LicenseFile={#StageDir}\LICENSE
OutputDir=..\dist
OutputBaseFilename=PlayTape-Setup-{#MyAppVersion}-win-x64
SetupIconFile=..\frontend\cmake\windows\playtape.ico
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
UninstallDisplayIcon={app}\bin\64bit\{#MyAppExeName}
UninstallDisplayName={#MyAppName}
ShowLanguageDialog=auto
CloseApplications=yes
CloseApplicationsFilter=PlayTape.exe

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "polish"; MessagesFile: "compiler:Languages\Polish.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

; Game Capture was removed. An upgrade must not leave the old injection binaries behind.
[InstallDelete]
Type: files; Name: "{app}\core\win-capture\data\graphics-hook*"
Type: files; Name: "{app}\core\win-capture\data\inject-helper*"
Type: files; Name: "{app}\core\win-capture\data\get-graphics-offsets*"
Type: files; Name: "{app}\core\win-capture\data\obs-vulkan*.json"

; Older PlayTape versions registered the OBS Vulkan capture layer for the user, which loads a hook
; into Vulkan games. Without OBS Studio on the PC nothing else needs it (OBS re-registers on start).
[Registry]
Root: HKCU; Subkey: "SOFTWARE\Khronos\Vulkan\ImplicitLayers"; ValueName: "{commonappdata}\obs-studio-hook\obs-vulkan64.json"; ValueType: none; Flags: deletevalue dontcreatekey; Check: ObsStudioAbsent
Root: HKCU; Subkey: "SOFTWARE\Khronos\Vulkan\ImplicitLayers"; ValueName: "{commonappdata}\obs-studio-hook\obs-vulkan32.json"; ValueType: none; Flags: deletevalue dontcreatekey; Check: ObsStudioAbsent

[Code]
function ObsStudioAbsent: Boolean;
begin
  Result := not RegKeyExists(HKLM64, 'SOFTWARE\OBS Studio') and not RegKeyExists(HKLM32, 'SOFTWARE\OBS Studio')
    and not FileExists(ExpandConstant('{commonpf64}\obs-studio\bin\64bit\obs64.exe'));
end;

[Files]
Source: "{#StageDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\bin\64bit\{#MyAppExeName}"; WorkingDir: "{app}\bin\64bit"
Name: "{group}\{cm:UninstallProgram,{#MyAppName}}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\bin\64bit\{#MyAppExeName}"; WorkingDir: "{app}\bin\64bit"; Tasks: desktopicon

[Run]
Filename: "{app}\bin\64bit\{#MyAppExeName}"; Description: "{cm:LaunchProgram,{#StringChange(MyAppName, '&', '&&')}}"; Flags: nowait postinstall skipifsilent
