# Retro Canvas on Windows

The Windows Command Center lets you manage games, preview layouts in Workshop,
edit their files, and test games with RetroArch. A visual layout editor is
planned. See the [Command Center guide](COMMAND_CENTER.md) for the shared
workflow.

## Requirements

- Windows 11 x64.
- For game testing: a compatible RetroArch build, core, and ROM.
- For building: Visual Studio Build Tools with C++ desktop tools and a Windows
  SDK, Git, CMake, Ninja, MSYS2 UCRT64, and WinApp CLI.
- For building installers: Inno Setup 6 or 7. The Lite installer requires a
  compatible Windows App SDK runtime; Full includes the runtime installer.

## Build and install

Install the toolchains and MSYS2 packages described in
[Building and releasing](BUILDING.md#set-up-the-toolchains). Then run from
PowerShell at the repository root:

```powershell
.\scripts\build-windows.ps1
```

To build a Lite installer without downloading the runtime installer:

```powershell
.\scripts\build-windows.ps1 -Installer -PackageVariant Lite
```

The installer is created in `build/native/installers`. See
[Building and releasing](BUILDING.md#build-windows-installers) for Full and
Lite packages and other build options.

## First launch

Open the installed Command Center, or run
`build/native/windows-ui/RetroCanvasCommandCenter.exe` from a development
checkout. The installed app creates a workspace in Windows local application
data by default. Use Settings to choose another location or configure
RetroArch and screenshots.

## Use the app

Select a game and open Workshop to preview its layout with sample data. Use
**Open Files** to edit the layout and images; the visual editor is planned.
**Test with game** starts RetroArch and the Canvas using a compatible ROM and an
optional save. See the [Workshop guide](WORKSHOP.md) and
[Windows feature matrix](../command-center/WINDOWS_PROGRESS.md#comparison-with-macos)
for details. To deploy to a console, choose **Deploy to console**, enter its SSH
host and the absolute console paths to the ROM and optional save. The Windows
computer must already trust the console's SSH host key and authenticate without
a password. Development builds require the three `build/rocknix` executables;
release packages include them. See [console deployment](DEPLOY_CONSOLE.md).
