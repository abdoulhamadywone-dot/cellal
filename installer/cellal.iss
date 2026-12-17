; CELLAL — égaliseur intelligent — Windows installer (Inno Setup 6)
; Made By Diagnostic Music (Khus)
; One installer for 32-bit and 64-bit Windows: on 64-bit Windows both plugins are installed, so CELLAL
; appears in 32-bit hosts (Cubase 5 32 bits) and in 64-bit hosts.
; Build: iscc installer\cellal.iss  (after installer\build_windows.ps1 has built x64 and x86)

#define MyAppName "CELLAL"
#define MyAppVersion "1.0.1"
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
