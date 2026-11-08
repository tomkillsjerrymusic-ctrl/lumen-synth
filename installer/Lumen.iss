; Inno Setup script for Lumen (https://jrsoftware.org/isinfo.php)
; Built by scripts/package.ps1, which passes /DAppVersion=x.y.z

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#define BuildDir "..\build\Lumen_artefacts\Release"

[Setup]
AppId={{8C1B3E5A-7F2D-4E61-9A3B-2D5C6E7F8A90}
AppName=Lumen
AppVersion={#AppVersion}
AppVerName=Lumen {#AppVersion}
AppPublisher=Lumen Audio
DefaultDirName={autopf}\Lumen
DefaultGroupName=Lumen
DisableProgramGroupPage=yes
LicenseFile=..\LICENSE
OutputDir=..\dist
OutputBaseFilename=Lumen-{#AppVersion}-win64-setup
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName=Lumen {#AppVersion}

[Types]
Name: "full"; Description: "VST3 plug-in and standalone app"
Name: "custom"; Description: "Custom"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 plug-in (Common Files\VST3)"; Types: full custom; Flags: fixed
Name: "standalone"; Description: "Standalone app"; Types: full

[Files]
Source: "{#BuildDir}\VST3\Lumen.vst3\*"; DestDir: "{commoncf64}\VST3\Lumen.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#BuildDir}\Standalone\Lumen.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion
Source: "..\README.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\Lumen"; Filename: "{app}\Lumen.exe"; Components: standalone

; User presets in %APPDATA%\Lumen are deliberately left alone on uninstall.
