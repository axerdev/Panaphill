#ifndef Payload
  #define Payload "build\Panaphill_artefacts\Release"
#endif
[Setup]
AppId=audio.panaphill.instrument
AppName=Panaphill
AppPublisher=TULQ AUDIO
AppVersion=1.0.0
VersionInfoVersion=1.0.0.0
DefaultDirName={autopf}\TULQ AUDIO\Panaphill
DisableDirPage=yes
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
MinVersion=10.0
WizardStyle=modern
OutputDir=build
OutputBaseFilename=Panaphill-1.0.0-Windows-x64-Setup
Compression=lzma2
SolidCompression=yes
UninstallDisplayIcon={app}\Panaphill.exe
[Files]
Source: "{#Payload}\Standalone\Panaphill.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Payload}\VST3\Panaphill.vst3\*"; DestDir: "{commoncf64}\VST3\Panaphill.vst3"; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "Roboto-LICENSE.txt"; DestDir: "{app}"
[Icons]
Name: "{commonprograms}\Panaphill"; Filename: "{app}\Panaphill.exe"
