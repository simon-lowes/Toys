; TOYS Windows x64 installer (Inno Setup 6.3+)
;
; Build command (CI / local):
;   ISCC.exe /DAppVersion=<ver> /DBuildNumber=<N> /DStageDir=<dir> /DOutDir=<dir> packaging\windows\Toys.iss
;
; Installs:
;   - 23 x64 VST3 plug-in bundles -> {commoncf64}\VST3\Toys\
;   - 23 x64 CLAP plug-ins        -> {commoncf64}\CLAP\Toys\
;   - Offline docs                -> {autopf}\Toys\
;
; User presets and crash reports live under %APPDATA%\Toys\ and are never
; removed by reinstall or uninstall.

#ifndef AppVersion
  #define AppVersion "1.0.0-beta"
#endif
#ifndef BuildNumber
  #define BuildNumber "0"
#endif
#ifndef StageDir
  #define StageDir "stage"
#endif
#ifndef OutDir
  #define OutDir "out"
#endif

[Setup]
AppId={{B48C7E52-6F19-4D3A-9C81-2E7A51F09D34}
AppName=TOYS
AppVersion={#AppVersion}
AppVerName=TOYS {#AppVersion} (build {#BuildNumber})
AppPublisher=Toys
AppPublisherURL=https://toys.simonlowes.cloud
AppSupportURL=https://toys.simonlowes.cloud
AppUpdatesURL=https://toys.simonlowes.cloud
VersionInfoCompany=Toys
VersionInfoDescription=TOYS Audio Plug-in Suite Installer
VersionInfoProductName=TOYS
VersionInfoProductTextVersion={#AppVersion} (build {#BuildNumber})
DefaultDirName={autopf}\Toys
DisableDirPage=yes
DefaultGroupName=TOYS
DisableProgramGroupPage=yes
DisableWelcomePage=no
OutputDir={#OutDir}
OutputBaseFilename=Setup
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
PrivilegesRequired=admin
MinVersion=10.0
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
CloseApplications=yes
CloseApplicationsFilter=*.exe,*.dll,*.vst3,*.clap
RestartApplications=no
CreateUninstallRegKey=yes
UninstallDisplayName=TOYS

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Types]
Name: "full"; Description: "Full installation (VST3 and CLAP)"
Name: "custom"; Description: "Custom installation"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 plug-ins (64-bit: Ableton Live, FL Studio, Cubase, Reaper, Studio One, Bitwig)"; Types: full custom
Name: "clap"; Description: "CLAP plug-ins (64-bit: Bitwig, Reaper, FL Studio)"; Types: full custom
Name: "docs"; Description: "User guide and third-party licences (always installed)"; Types: full custom; Flags: fixed

[InstallDelete]
; Clear previous plug-in directories so renamed or removed plug-ins never leave ghosts.
Type: filesandordirs; Name: "{commoncf64}\VST3\Toys"
Type: filesandordirs; Name: "{commoncf64}\CLAP\Toys"

[Files]
Source: "{#StageDir}\VST3\*"; DestDir: "{commoncf64}\VST3\Toys"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#StageDir}\CLAP\*"; DestDir: "{commoncf64}\CLAP\Toys"; Components: clap; Flags: ignoreversion recursesubdirs createallsubdirs
; Docs omit Components: so they are always installed even under custom /COMPONENTS invocations.
Source: "{#StageDir}\docs\User guide.html"; DestDir: "{autopf}\Toys"; Flags: ignoreversion
Source: "{#StageDir}\docs\Third-party licences.txt"; DestDir: "{autopf}\Toys"; Flags: ignoreversion

[Icons]
Name: "{group}\TOYS user guide"; Filename: "{autopf}\Toys\User guide.html"
Name: "{group}\Third-party licences"; Filename: "{autopf}\Toys\Third-party licences.txt"
Name: "{group}\Uninstall TOYS"; Filename: "{uninstallexe}"

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Toys"
Type: filesandordirs; Name: "{commoncf64}\CLAP\Toys"
