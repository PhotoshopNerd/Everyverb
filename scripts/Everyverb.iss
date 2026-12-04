[Setup]
AppName=Everyverb
AppVersion=1.0.0
AppPublisher=Everyverb Audio
DefaultDirName={commonpf}\Everyverb Audio\Everyverb
OutputDir=..\dist-win
OutputBaseFilename=Everyverb-1.0.0-Windows-Setup
Compression=lzma2
SolidCompression=yes
ArchitecturesInstallIn64BitMode=x64compatible

[Files]
Source: "..\build\Everyverb_artefacts\Release\VST3\Everyverb.vst3\*"; DestDir: "{commoncf}\VST3\Everyverb.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\build\Everyverb_artefacts\Release\Standalone\Everyverb.exe"; DestDir: "{app}"; Flags: ignoreversion
