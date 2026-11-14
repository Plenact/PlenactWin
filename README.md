# Plenact for Windows Desktop

The Windows demo is a local, read-only Plenact workspace built with C++ and WinUI 3.
Explore **Synthetic board → Today → Gym — synthetic sample**, including the Card's dates,
location, label, and checklist. The checked-in Model 1.0 fixture is copied beside the executable.

The demo does not connect to a website or service, access a database, authenticate, synchronize,
or save edits. Attachment media is not displayed because the fixture has no verified original bytes.

## Development requirements

- Windows 11 x64
- Visual Studio 2022 or Build Tools 2022, with Desktop development with C++, MSVC v143 x64,
  a Windows SDK, and C++ Windows App SDK / WinUI support
- VS Code with the Microsoft C/C++ extension, if using the included workspace
- NuGet access for the first restore of the packages in `Project\WinUI\packages.config`

## Build, test, and run

From the repository root in PowerShell:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\Project\WinUI\Build.ps1 -Test
& .\Project\WinUI\x64\Debug\Plenact\Plenact.exe
```

Add `-Configuration Release` to build and test Release. Keep the executable, its runtime files,
and the `demo-data` folder together. These are development builds, not a signed installer or
production distribution.

## Create a Release executable

Double-click `Release\Build.bat` or run it from a terminal. It restores dependencies and builds
the standalone x64 Release executable at `Release\Plenact.exe`. It contains the app, runtime,
and demo data; Windows 11 extracts them into a temporary folder while the app runs. Each build
replaces `Release\BuildReport.txt` with the build output and displays it when finished, including
if the build fails. Generated Release files are ignored by Git; the build script and readme are
tracked. This is an unsigned development build, not an installer.

The tests cover fixture decoding, details, and invalid input; the UI smoke path can be checked by
opening the Card and returning to Today. [The VS Code guide](Project/Vs/README.md) explains the
shared build and debugger configuration.

## Layout

- `Data/`: local synthetic workspace fixture
- `Project/WinUI/`: WinUI application, fixture decoder, build script, and upstream attribution
- `Project/Vs/`: VS Code workspace and instructions
- `Release/`: Release build script, report, and runnable application files
- `Test/WinUI/`: fixture decoder tests
