; VOXSHIMMER - Windows installer (Inno Setup 6.3 or newer).
;
; Run from the repository root after a Release build:
;
;   iscc /DAppVersion=1.0.0 /DArtefacts=C:\path\to\build\VOXSHIMMER_artefacts\Release /DOutputDir=C:\path\to\dist Installer\windows\VOXSHIMMER.iss
;
; The result is VOXSHIMMER-<version>-Windows-Setup.exe. It installs
;   - the VST3 plug-in to  C:\Program Files\Common Files\VST3\VOXSHIMMER.vst3  (where every DAW looks)
;   - the standalone app to C:\Program Files\VOXSHIMMER\  with a Start menu entry
; and registers an uninstaller under Settings > Apps.

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef Artefacts
  #define Artefacts "..\..\build\VOXSHIMMER_artefacts\Release"
#endif
#ifndef OutputDir
  #define OutputDir "..\..\dist"
#endif

[Setup]
; This identifier is how Windows knows a newer VOXSHIMMER replaces an older one. Never change it.
; (It is VOXSHIMMER's own: every product needs a different one.)
AppId={{9235A015-52C6-4CE3-9EB8-D70F90ED712A}
AppName=VOXSHIMMER
AppVersion={#AppVersion}
AppVerName=VOXSHIMMER {#AppVersion}
AppPublisher=VBEATS
AppPublisherURL=https://github.com/Vanago01/VOXSHIMMER-VST
AppSupportURL=https://github.com/Vanago01/VOXSHIMMER-VST
VersionInfoVersion={#AppVersion}
VersionInfoDescription=VOXSHIMMER installer
MinVersion=10.0
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
; Nothing to choose: a VST3 plug-in has one correct place on Windows.
DefaultDirName={autopf}\VOXSHIMMER
DisableDirPage=yes
DefaultGroupName=VOXSHIMMER
DisableProgramGroupPage=yes
DisableWelcomePage=no
WizardStyle=modern
Compression=lzma2/max
SolidCompression=yes
OutputDir={#OutputDir}
OutputBaseFilename=VOXSHIMMER-{#AppVersion}-Windows-Setup
UninstallDisplayName=VOXSHIMMER
UninstallDisplayIcon={app}\VOXSHIMMER.exe

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Messages]
WelcomeLabel2=This will install VOXSHIMMER {#AppVersion}: the VST3 plug-in for your DAW and the standalone app.%n%nClose your DAW before you continue.
FinishedLabelNoIcons=VOXSHIMMER is installed.%n%nOpen your DAW and let it look for new plug-ins. In FL Studio: OPTIONS > Manage plugins > Find installed plugins.
FinishedLabel=VOXSHIMMER is installed.%n%nOpen your DAW and let it look for new plug-ins. In FL Studio: OPTIONS > Manage plugins > Find installed plugins.

[InstallDelete]
; A copy made by hand from an earlier zip, or an older version, may hold files this one
; no longer has: start from an empty folder.
Type: filesandordirs; Name: "{commoncf64}\VST3\VOXSHIMMER.vst3"

[Files]
Source: "{#Artefacts}\VST3\VOXSHIMMER.vst3\*"; DestDir: "{commoncf64}\VST3\VOXSHIMMER.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Artefacts}\Standalone\VOXSHIMMER.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\..\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion
Source: "..\..\INSTALL.txt"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\VOXSHIMMER"; Filename: "{app}\VOXSHIMMER.exe"; Comment: "VOXSHIMMER standalone"

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\VOXSHIMMER.vst3"
