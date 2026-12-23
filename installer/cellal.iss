; CELLAL — égaliseur intelligent — Windows installer (Inno Setup 6)
; Made By Diagnostic Music (Khus)
; One installer for 32-bit and 64-bit Windows: on 64-bit Windows both plugins are installed, so CELLAL
; appears in 32-bit hosts (Cubase 5 32 bits) and in 64-bit hosts.
; Build: iscc installer\cellal.iss  (after installer\build_windows.ps1 has built x64 and x86)

#define MyAppName "CELLAL"
#define MyAppVersion "1.0.3"
#define MyAppPublisher "Diagnostic Music (Khus)"
#define PluginFile "CELLAL.vst3"
#define Build64 "..\build\x64\Cellal_artefacts\Release"
#define Build32 "..\build\x86\Cellal_artefacts\Release"

[Setup]
AppId={{C3E1A2D7-5B44-4F0E-8E2B-43454C4C414C}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyAppPublisher}
DefaultDirName={autopf}\Diagnostic Music\CELLAL
DefaultGroupName=CELLAL
DisableProgramGroupPage=yes
OutputDir=..\dist
OutputBaseFilename=CELLAL-{#MyAppVersion}-Windows-Setup
Compression=lzma2/max
SolidCompression=yes
ArchitecturesAllowed=x86compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
WizardStyle=modern
CloseApplications=yes
CloseApplicationsFilter=*.exe,*.dll,*.vst3
RestartApplications=no
InfoBeforeFile=readme-install.txt
UninstallDisplayName=CELLAL {#MyAppVersion} — égaliseur intelligent (VST3 32 et 64 bits)
VersionInfoVersion={#MyAppVersion}
VersionInfoCompany=Diagnostic Music
; the visual of the plugin: icon of the installer file, pictures shown while installing, icon in "Apps"
SetupIconFile=..\assets\installer\cellal.ico
UninstallDisplayIcon={app}\cellal.ico
WizardImageFile=..\assets\installer\wizard_164.bmp,..\assets\installer\wizard_205.bmp,..\assets\installer\wizard_246.bmp,..\assets\installer\wizard_287.bmp,..\assets\installer\wizard_328.bmp,..\assets\installer\wizard_410.bmp
WizardSmallImageFile=..\assets\installer\small_55.bmp,..\assets\installer\small_64.bmp,..\assets\installer\small_69.bmp,..\assets\installer\small_83.bmp,..\assets\installer\small_92.bmp,..\assets\installer\small_110.bmp,..\assets\installer\small_119.bmp,..\assets\installer\small_138.bmp
WizardImageStretch=no
DisableWelcomePage=no

[Languages]
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"
Name: "en"; MessagesFile: "compiler:Default.isl"

[Types]
Name: "full"; Description: "Installation complète (VST3 32 et 64 bits + application autonome)"
Name: "vst3"; Description: "Plugin VST3 seulement (32 et 64 bits)"
Name: "custom"; Description: "Personnalisée"; Flags: iscustom

[Components]
Name: "vst3"; Description: "Plugin VST3 32 et 64 bits (Cubase 5 et plus récents, FL Studio, Studio One, Reaper...)"; Types: full vst3 custom; Flags: fixed
Name: "standalone"; Description: "Application autonome CELLAL"; Types: full

[Files]
Source: "..\assets\installer\cellal.ico"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\dist\plugins\x64\{#PluginFile}"; DestDir: "{commoncf64}\VST3"; Components: vst3; Check: Is64BitInstallMode; Flags: ignoreversion restartreplace
Source: "..\dist\plugins\x86\{#PluginFile}"; DestDir: "{commoncf32}\VST3"; Components: vst3; Flags: ignoreversion restartreplace
Source: "{#Build64}\Standalone\CELLAL.exe"; DestDir: "{app}"; Components: standalone; Check: Is64BitInstallMode; Flags: ignoreversion
Source: "{#Build32}\Standalone\CELLAL.exe"; DestDir: "{app}"; Components: standalone; Check: not Is64BitInstallMode; Flags: ignoreversion
; the texts of the interface (French, English, Pulaar, Arabic) — editable to correct a word
Source: "..\assets\i18n\*.json"; DestDir: "{commonappdata}\Diagnostic Music\CELLAL\i18n"; Flags: ignoreversion; Permissions: users-modify
Source: "..\docs\GUIDE.md"; DestDir: "{app}"; DestName: "Guide CELLAL.txt"; Flags: ignoreversion

[Dirs]
Name: "{commonappdata}\Diagnostic Music\CELLAL\i18n"; Permissions: users-modify

[Icons]
Name: "{group}\CELLAL"; Filename: "{app}\CELLAL.exe"; Components: standalone
Name: "{group}\Guide CELLAL"; Filename: "{app}\Guide CELLAL.txt"
Name: "{group}\Textes de l'interface (corriger le pulaar)"; Filename: "{commonappdata}\Diagnostic Music\CELLAL\i18n"
Name: "{group}\Désinstaller CELLAL"; Filename: "{uninstallexe}"

[Run]
Filename: "{app}\Guide CELLAL.txt"; Description: "Lire le guide (Cubase 5 : où trouver CELLAL)"; Flags: postinstall shellexec skipifsilent unchecked

[Code]
// Cubase (or Nuendo) still running, seen or not: a Cubase blocked in the background keeps the plug-in file
// and prevents a new Cubase from opening until the computer restarts.
function HostStillRunning(): String;
var
  Locator, Wmi, List, Item: Variant;
begin
  Result := '';
  try
    Locator := CreateOleObject('WbemScripting.SWbemLocator');
    Wmi := Locator.ConnectServer('.', 'root\CIMV2');
    List := Wmi.ExecQuery('SELECT Name FROM Win32_Process WHERE Name LIKE ''Cubase%.exe'' OR Name LIKE ''Nuendo%.exe''');
    if List.Count > 0 then begin
      Item := List.ItemIndex(0);
      Result := Item.Name;
    end;
  except
    Result := '';
  end;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Host: String;
  Answer, Code: Integer;
begin
  Result := '';
  if WizardSilent() then Exit;
  Host := HostStillRunning();
  while Host <> '' do begin
    Answer := MsgBox(Host + ' est encore en marche.' + #13#10#13#10
      + 'S''il est ouvert : enregistrez votre projet, fermez-le, puis cliquez sur Non pour vérifier de nouveau.' + #13#10#13#10
      + 'S''il n''est plus visible à l''écran, il est resté bloqué en arrière-plan : cliquez sur Oui pour le terminer. '
      + 'Il pourra ensuite se rouvrir sans redémarrer l''ordinateur.', mbConfirmation, MB_YESNOCANCEL or MB_DEFBUTTON2);
    if Answer = IDCANCEL then begin
      Result := 'Installation arrêtée : ' + Host + ' est encore en marche.';
      Exit;
    end;
    if Answer = IDYES then begin
      Exec(ExpandConstant('{sys}\taskkill.exe'), '/F /IM "' + Host + '"', '', SW_HIDE, ewWaitUntilTerminated, Code);
      Sleep(1500);
    end;
    Host := HostStillRunning();
  end;
end;
