[Setup]
AppId=weepwood.TimeLens.Qt
AppName=TimeLens Qt
AppVersion={#Version}
AppPublisher=weepwood
AppPublisherURL=https://github.com/weepwood/TimeLens
DefaultDirName={localappdata}\Programs\TimeLens-Qt
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.22000
OutputBaseFilename=TimeLens-Windows-x64-Setup
UninstallDisplayIcon={app}\TimeLens.exe
Compression=lzma2/fast
SolidCompression=yes
WizardStyle=modern
DisableProgramGroupPage=yes
CloseApplications=no
RestartApplications=no

[Files]
Source: "{#Stage}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{userprograms}\TimeLens Qt"; Filename: "{app}\TimeLens.exe"; WorkingDir: "{app}"
Name: "{userdesktop}\TimeLens Qt"; Filename: "{app}\TimeLens.exe"; WorkingDir: "{app}"; Tasks: desktopicon

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; Flags: unchecked
