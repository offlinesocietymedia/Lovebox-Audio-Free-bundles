; Lovebox Audio - Windows installer (built by GitHub Actions with Inno Setup 6)
; Required defines: PluginId, DisplayName, Product, Version, StageDir, OutDir
;   StageDir contains  VST3\<Product>.vst3  and  Standalone\<Product>.exe

[Setup]
AppId=LoveboxAudio.{#PluginId}
AppName={#DisplayName}
AppVersion={#Version}
AppVerName={#DisplayName} {#Version}
AppPublisher=Lovebox Audio
DefaultDirName={autopf}\Lovebox Audio\{#DisplayName}
DisableProgramGroupPage=yes
DisableDirPage=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir={#OutDir}
OutputBaseFilename=Install {#DisplayName}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#DisplayName}
VersionInfoVersion={#Version}
VersionInfoCompany=Lovebox Audio
VersionInfoDescription={#DisplayName} installer

[Files]
; VST3 plugin goes to the standard VST3 folder, which every DAW scans
Source: "{#StageDir}\VST3\*"; DestDir: "{commoncf64}\VST3"; Flags: ignoreversion recursesubdirs createallsubdirs
; Standalone app
Source: "{#StageDir}\Standalone\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\Lovebox Audio\{#DisplayName}"; Filename: "{app}\{#Product}.exe"

[Run]
Filename: "{app}\{#Product}.exe"; Description: "Open {#DisplayName} (standalone)"; Flags: nowait postinstall skipifsilent unchecked
