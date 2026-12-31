[Setup]
AppName=REVERSE REVERB
AppVersion=1.0.0
AppPublisher=Independent Audio Tools
DefaultDirName={commoncf64}\VST3\REVERSE REVERB.vst3
DisableDirPage=yes
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputBaseFilename=REVERSE-REVERB-1.0.0-Setup
Compression=lzma2
SolidCompression=yes

[Files]
Source: "..\build\ReverseReverb_artefacts\Release\VST3\REVERSE REVERB.vst3\*"; DestDir: "{app}"; Flags: recursesubdirs ignoreversion
