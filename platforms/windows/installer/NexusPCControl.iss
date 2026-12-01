#define MyAppName "Nexus PC Control ZCode"
#define MyAppVersion "1.7.0"
#define MyAppPublisher "NexusPC ZCode contributors"
#define MyAppExe "NexusPCControl.exe"

[Setup]
AppId={{7D49A6B1-2D2E-4C5A-9C3E-19DAB17C9301}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
VersionInfoVersion=1.7.0.0
VersionInfoCompany={#MyAppPublisher}
VersionInfoDescription=Nexus PC Control ZCode installer
VersionInfoProductName={#MyAppName}
LicenseFile=..\LICENSE
DefaultDirName={autopf}\Nexus PC Control ZCode
DefaultGroupName=Nexus PC Control ZCode
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
AppMutex=NexusPCControl_SingleInstance
CloseApplications=yes
RestartApplications=no
SetupIconFile=..\nexus-pc-control\src\res\app.ico
UninstallDisplayIcon={app}\{#MyAppExe}
OutputDir=..\dist
OutputBaseFilename=NexusPCControl_Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
InfoBeforeFile=..\docs\RELEASE_NOTES_1.7.0_RU.txt

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl"

[Tasks]
Name: "desktopicon"; Description: "Создать ярлык на рабочем столе"; Flags: unchecked

[Files]
Source: "..\dist\{#MyAppExe}"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\README.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\README_RU.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\START_HERE_RU.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\PRIVACY.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\SECURITY.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\CHANGELOG.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\docs\RELEASE_NOTES_1.7.0_RU.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\docs\RELEASE_NOTES_1.7.0_RU.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\Nexus PC Control ZCode"; Filename: "{app}\{#MyAppExe}"
Name: "{autoprograms}\Uninstall Nexus PC Control ZCode"; Filename: "{uninstallexe}"
Name: "{autodesktop}\Nexus PC Control ZCode"; Filename: "{app}\{#MyAppExe}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#MyAppExe}"; Description: "Запустить Nexus PC Control ZCode"; Flags: nowait postinstall skipifsilent

[Code]
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usUninstall then
  begin
    { Remove the per-user Run entry so uninstall cannot leave a dead startup command. }
    RegDeleteValue(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Run', 'NexusPCControl');
  end;
  if CurUninstallStep = usPostUninstall then
  begin
    if MsgBox('Удалить также настройки, журнал и зашифрованный токен Telegram из %APPDATA%\NexusPCControl?',
              mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES then
      DelTree(ExpandConstant('{userappdata}\NexusPCControl'), True, True, True);
  end;
end;
