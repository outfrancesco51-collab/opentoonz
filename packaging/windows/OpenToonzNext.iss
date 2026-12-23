; OpenToonz Next 1.0.0 installer (Inno Setup 6)
; Build: ISCC.exe /DSourceDir=<packaged Opentoonz folder> OpenToonzNext.iss
;
; Why per-user install: the app runs in portable mode and writes profiles,
; cache and sandbox projects inside portablestuff\ next to Opentoonz.exe.
; Installing under Program Files made that tree read-only for normal users
; and the app did not open. {localappdata}\Programs is writable, needs no
; admin, and matches how other per-user creative tools install.
; vc_redist.x64.exe (fetched by packaging/windows/fetch-vc-redist.ps1,
; windeployqt does not copy it) is kept in the package and run
; silently so machines without the VC++ 2015-2022 runtime can start the app.

#ifndef SourceDir
  #define SourceDir "artifact"
#endif

[Setup]
AppId={{7E3A9C41-5B2D-4F6A-9C1E-2D8B4A6F0E57}
AppName=OpenToonz Next
AppVersion=1.0.0
DefaultDirName={localappdata}\Programs\OpenToonz Next
DefaultGroupName=OpenToonz Next
PrivilegesRequired=lowest
OutputDir=..\..\installer
OutputBaseFilename=OpenToonzNext-Setup-1.0.0
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
UninstallDisplayIcon={app}\Opentoonz.exe

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: recursesubdirs createallsubdirs ignoreversion

[Icons]
Name: "{group}\OpenToonz Next"; Filename: "{app}\Opentoonz.exe"; WorkingDir: "{app}"
Name: "{autodesktop}\OpenToonz Next"; Filename: "{app}\Opentoonz.exe"; WorkingDir: "{app}"; Tasks: desktopicon

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; Flags: unchecked

[Run]
Filename: "{app}\vc_redist.x64.exe"; Parameters: "/install /quiet /norestart"; StatusMsg: "Installing Microsoft Visual C++ runtime..."; Flags: waituntilterminated; Check: VcRedistExists
Filename: "{app}\Opentoonz.exe"; Description: "Launch OpenToonz Next"; WorkingDir: "{app}"; Flags: nowait postinstall skipifsilent

[Code]
function VcRedistExists: Boolean;
begin
  Result := FileExists(ExpandConstant('{app}\vc_redist.x64.exe'));
end;
