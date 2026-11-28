; PlayTape Inno Setup Script
; M5-F: Per-Game Capture Profiles, 4:3 Stretched Fix & Responsive Game UI

#define MyAppName "PlayTape"
#define MyAppVersion "0.18.2"
#define MyAppPublisher "PlayTape Authors"
#define MyAppURL "https://github.com/playtape-project"
#define MyAppExeName "PlayTape.exe"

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
LicenseFile=..\dist\staging\LICENSE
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

[Files]
Source: "..\dist\staging\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\bin\64bit\{#MyAppExeName}"; WorkingDir: "{app}\bin\64bit"
Name: "{group}\{cm:UninstallProgram,{#MyAppName}}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\bin\64bit\{#MyAppExeName}"; WorkingDir: "{app}\bin\64bit"; Tasks: desktopicon

[Run]
Filename: "{app}\bin\64bit\{#MyAppExeName}"; Description: "{cm:LaunchProgram,{#StringChange(MyAppName, '&', '&&')}}"; Flags: nowait postinstall skipifsilent

[Code]
// Protect User Data: Notify user that recordings and profiles are preserved
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  SteamPath: String;
begin
  if CurUninstallStep = usPostUninstall then
  begin
    // Notice: User recordings in Videos\PlayTape and profiles in AppData\PlayTape
    // are strictly preserved by the uninstaller.

    // SC-07: remove only PlayTape's own CS2 Game State Integration file.
    if RegQueryStringValue(HKCU, 'Software\Valve\Steam', 'SteamPath', SteamPath) then
      DeleteFile(AddBackslash(SteamPath) + 'steamapps\common\Counter-Strike Global Offensive\game\csgo\cfg\gamestate_integration_playtape.cfg');
    DeleteFile(ExpandConstant('{commonpf32}') + '\Steam\steamapps\common\Counter-Strike Global Offensive\game\csgo\cfg\gamestate_integration_playtape.cfg');
  end;
end;
