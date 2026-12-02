# WinUI 3 Distribution & Packaging Strategy (Unpackaged / GitHub Releases)

## Overview

Unlike macOS (where **SwiftUI** and **AppKit** are built directly into the operating system), **WinUI 3** and the **Windows App SDK** are decoupled from Windows updates. This allows applications to use the latest Fluent Design controls across older Windows builds (Windows 10 1809+ and Windows 11), at the cost of requiring the runtime libraries to be present on the target machine.

For open-source or GitHub-distributed applications without paid code-signing certificates (where `.msix` packages cause friction), the optimal approach is distributing **Unpackaged** builds via a traditional installer (such as **Inno Setup**) using a two-tier release strategy:

1. **Full Installer (`MyApp-Setup-Full.exe`):** For first-time installations. Silently installs the global **Windows App Runtime** alongside the application.
2. **Update Installer (`MyApp-Setup-Update.exe`):** For returning users. Contains only the lightweight compiled application binaries.

---

## 1. Project Configuration (`.csproj`)

Configure your `.csproj` file to build as an **unpackaged** executable (`WindowsPackageType = None`) that relies on the system-wide Windows App Runtime (`WindowsAppSDKSelfContained = false`). 

To avoid requiring users to separately install the .NET Desktop Runtime, you can keep `.NET` self-contained while keeping the WinUI 3 runtime external:

```xml
<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup>
    <OutputType>WinExe</OutputType>
    <TargetFramework>net8.0-windows10.0.19041.0</TargetFramework>
    <RuntimeIdentifier>win-x64</RuntimeIdentifier>

    <!-- 1. Build as a standard .exe without MSIX packaging or certificates -->
    <WindowsPackageType>None</WindowsPackageType>

    <!-- 2. Do NOT bundle WinUI 3 DLLs inside the app folder (keeps app lightweight) -->
    <WindowsAppSDKSelfContained>false</WindowsAppSDKSelfContained>

    <!-- 3. Bundle .NET runtime so users don't need .NET pre-installed (Optional) -->
    <SelfContained>true</SelfContained>
  </PropertyGroup>
</Project>
```

### Publishing the Lightweight Binaries

Run the following command to generate your clean release folder:

```bash
dotnet publish -c Release -r win-x64 --self-contained true -o ./publish/win-x64
```

---

## 2. Enforcing Global Runtime Installation

To ensure future lightweight updates work seamlessly, the first-time installer must register the **Windows App Runtime** globally at the machine level. 

* Download the official **`WindowsAppRuntimeInstall-x64.exe`** matching the exact major/minor version of the `Microsoft.WindowsAppSDK` NuGet package referenced in your project.
* Execute it with the `--quiet` flag during installation. If the runtime (or a newer patch of it) is already installed on the user's PC, the Microsoft installer exits immediately with no side effects.

---

## 3. Inno Setup Script (`.iss`)

Using **Inno Setup**, you can generate both the **Full** and **Update** installers from a single script using a preprocessor flag (`#define IncludeRuntime`).

```ini
; Toggle this flag (true = Full Installer, false = Lightweight Update Installer)
#define IncludeRuntime true

#define MyAppName "MyApp"
#define MyAppVersion "1.0.0"
#define MyAppExeName "MyApp.exe"

[Setup]
AppId={{YOUR-UNIQUE-GUID-HERE}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
DefaultDirName={autopf}\{#MyAppName}
DefaultGroupName={#MyAppName}
; Enforce administrator privileges so the runtime is installed globally for all users
PrivilegesRequired=admin
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern

#if IncludeRuntime
OutputBaseFilename=MyApp-Setup-Full-v{#MyAppVersion}
#else
OutputBaseFilename=MyApp-Setup-Update-v{#MyAppVersion}
#endif

[Files]
; Include all published application files
Source: "publish\win-x64\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

#if IncludeRuntime
; Embed the official Windows App Runtime installer temporarily
Source: "dependencies\WindowsAppRuntimeInstall-x64.exe"; DestDir: "{tmp}"; Flags: deleteafterinstall
#endif

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Run]
#if IncludeRuntime
; Silently install the Windows App Runtime globally before finishing setup
Filename: "{tmp}\WindowsAppRuntimeInstall-x64.exe"; Parameters: "--quiet"; StatusMsg: "Installing Windows App Runtime components..."; Flags: waituntilterminated
#endif

; Launch the application after installation
Filename: "{app}\{#MyAppExeName}"; Description: "{cm:LaunchProgram,{#StringChange(MyAppName, '&', '&&')}}"; Flags: nowait postinstall skipifsilent
```

---

## 4. GitHub Releases Structure

When publishing a new version on GitHub Releases, upload both installers and provide clear guidance in your release notes:

| Asset Name | Approx. Size | Target Audience |
| :--- | :--- | :--- |
| **`MyApp-Setup-Full-v1.0.0.exe`** | ~45–75 MB | **New users.** Includes the required Windows App Runtime. |
| **`MyApp-Setup-Update-v1.0.0.exe`** | ~10–35 MB | **Existing users.** Lighter download for machines that already ran the Full installer. |

### Note on Unsigned Binaries (Windows SmartScreen)
Because GitHub releases without a paid EV Code Signing Certificate are unsigned, Windows Defender SmartScreen will display an *"Unknown Publisher"* warning on initial downloads. Users can bypass this by clicking **More info** $\rightarrow$ **Run anyway**. As download volume increases on GitHub, SmartScreen reputation builds automatically and the warning eventually subsides.