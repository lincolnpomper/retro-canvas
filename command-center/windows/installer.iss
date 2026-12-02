#ifndef PackageDir
  #error PackageDir is required
#endif
#ifndef ProbePath
  #error ProbePath is required
#endif
#ifndef AppVersion
  #define AppVersion "0.0.0-dev"
#endif
#ifndef Variant
  #define Variant "Lite"
#endif
#ifndef AppIdentifier
  #define AppIdentifier "{{5FC53A3E-CF7D-40F0-88A4-DBE40E5FAF08}"
#endif

[Setup]
AppId={#AppIdentifier}
AppName=Retro Canvas
AppVersion={#AppVersion}
AppPublisher=Retro Canvas
DefaultDirName={localappdata}\Programs\Retro Canvas
DefaultGroupName=Retro Canvas
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.22000
OutputBaseFilename=RetroCanvas-{#AppVersion}-{#Variant}-x64
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayIcon={app}\RetroCanvasCommandCenter.exe

[Files]
Source: "{#PackageDir}\*"; DestDir: "{app}"; Excludes: "dependencies\*,README.txt"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#ProbePath}"; Flags: dontcopy
Source: "{#PackageDir}\Microsoft.WindowsAppRuntime.Bootstrap.dll"; Flags: dontcopy
#if Variant == "Full"
Source: "{#PackageDir}\dependencies\WindowsAppRuntimeInstall-x64.exe"; Flags: dontcopy
#endif

[Icons]
Name: "{group}\Retro Canvas"; Filename: "{app}\RetroCanvasCommandCenter.exe"; WorkingDir: "{app}"

[Run]
Filename: "{app}\RetroCanvasCommandCenter.exe"; Description: "Launch Retro Canvas"; Flags: nowait postinstall skipifsilent

[Code]
function RuntimeAvailable(): Boolean;
var
  ResultCode: Integer;
begin
  Result := Exec(ExpandConstant('{tmp}\retro-canvas-runtime-probe.exe'), '',
    ExpandConstant('{tmp}'), SW_HIDE, ewWaitUntilTerminated, ResultCode) and (ResultCode = 0);
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
#if Variant == "Full"
var
  ResultCode: Integer;
#endif
begin
  Result := '';
  ExtractTemporaryFile('retro-canvas-runtime-probe.exe');
  ExtractTemporaryFile('Microsoft.WindowsAppRuntime.Bootstrap.dll');
  if RuntimeAvailable() then exit;
#if Variant == "Full"
  ExtractTemporaryFile('WindowsAppRuntimeInstall-x64.exe');
  if not Exec(ExpandConstant('{tmp}\WindowsAppRuntimeInstall-x64.exe'), '--quiet',
      ExpandConstant('{tmp}'), SW_HIDE, ewWaitUntilTerminated, ResultCode) then begin
    Result := 'Could not start the Windows App Runtime installer. Please try again.';
    exit;
  end;
  if not RuntimeAvailable() then
    Result := 'The required Windows App Runtime could not be installed (exit code ' + IntToStr(ResultCode) + '). Restart Windows and try again, or install the Windows App Runtime 1.8 manually.';
#else
  Result := 'A compatible Windows App Runtime 1.8 was not found. Download and run the full Retro Canvas installer first.';
#endif
end;
