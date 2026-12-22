; SPDX-License-Identifier: GPL-3.0-or-later
;
; The Windows installer (PLAN.md Phase 5, DESIGN.md D81), for Inno Setup 6.3
; or later. packaging/windows/package.sh compiles it and passes, with /D:
;   AppName, AppVersion, AppExe, AppUrl  what the build was configured with
;   StageDir   the deployed app folder (the same one the portable zip holds)
;   InfoFile   the licence and third-party notices, shown before installing
;   IconFile   packaging/icons/rigtune.ico
;   OutputDir, OutputBase  where the installer goes, and its name

#ifndef StageDir
  #error Build the installer with packaging/windows/package.sh
#endif

[Setup]
; Never change the AppId: it is how a new version finds the old one to
; replace, and how Windows lists the app under Installed apps.
AppId={{E31552EB-3401-4D0F-94D8-65452113CBB3}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher={#AppName} contributors
AppPublisherURL={#AppUrl}
AppSupportURL={#AppUrl}/issues
AppUpdatesURL={#AppUrl}/releases
AppCopyright=Copyright (C) 2026 {#AppName} contributors. GNU GPL version 3 or later.
VersionInfoVersion={#AppVersion}
VersionInfoProductName={#AppName}
VersionInfoDescription={#AppName} installer
DefaultDirName={autopf}\{#AppName}
DisableProgramGroupPage=yes
; Installs for the current user without asking for administrator rights;
; the first page offers all users instead.
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
; Qt 6.12's oldest supported Windows: 10 version 1809
MinVersion=10.0.17763
; GPL-3.0 asks nobody to accept it to run the program (section 9), so the
; licence and the notices are information, not an "I accept" page.
InfoBeforeFile={#InfoFile}
SetupIconFile={#IconFile}
UninstallDisplayIcon={app}\{#AppExe}
UninstallDisplayName={#AppName}
OutputDir={#OutputDir}
OutputBaseFilename={#OutputBase}
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#StageDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\{#AppName}"; Filename: "{app}\{#AppExe}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExe}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#AppExe}"; Description: "{cm:LaunchProgram,{#AppName}}"; Flags: nowait postinstall skipifsilent
