; Скрипт для Inno Setup 6

[Setup]
AppName=NarkowaCash
AppVersion=1.0
DefaultDirName={autopf}\NarkowaCash
DefaultGroupName=NarkowaCash
UninstallDisplayIcon={app}\NarkowaCash.exe
WizardStyle=modern
Compression=lzma2
SolidCompression=yes
OutputBaseFilename=NarkowaCash_Setup
ArchitecturesInstallIn64BitMode=x64

[Files]
Source: "NarkowaCash.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "NarkowaCashSvc.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\NarkowaCash"; Filename: "{app}\NarkowaCash.exe"
Name: "{autodesktop}\NarkowaCash"; Filename: "{app}\NarkowaCash.exe"; Tasks: desktopicon

[Tasks]
Name: "desktopicon"; Description: "Создать ярлык на рабочем столе"; GroupDescription: "Дополнительные ярлыки:";

[Run]
Filename: "{app}\NarkowaCash.exe"; Description: "Запустить NarkowaCash"; Flags: nowait postinstall skipifsilent
