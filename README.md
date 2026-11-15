# Plenact for Windows Desktop

The Windows demo is a local Plenact workspace built with C++ and WinUI 3.
Explore **Synthetic board → Today → Gym — synthetic sample**, including the Card's dates,
location, label, and checklist. Cards open over the board; close the details to return to the same
place. Card details include read-only checklist progress and a local-demo activity placeholder;
comments and activity are not available. The checked-in Model 1.0 fixture is copied beside the
executable. Additional fictional Lists and Cards are shown in memory to demonstrate a multi-column
board. Drag List headers to reorder Lists, or drag Cards within or between Lists. Moves last only
for the current session and reset on restart.
Card content is read-only and the fixture is unchanged.

The demo does not connect to a website or service, access a database, authenticate, synchronize,
or save edits. Attachment media is not displayed because the fixture has no verified original bytes.

## Development requirements

- Windows 11 x64
- Visual Studio 2022 or Build Tools 2022, with Desktop development with C++, MSVC v143 x64,
  a Windows SDK, and C++ Windows App SDK / WinUI support
- VS Code with the Microsoft C/C++ extension, if using the included workspace
- NuGet access for the first restore of the packages in `Application\packages.config`

## Build, test, and run

From the repository root in PowerShell:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\Application\Build.ps1 -Test
& .\Application\x64\Debug\Plenact\Plenact.exe
```

Add `-Configuration Release` to build and test Release. Keep the executable, its runtime files,
and the `demo-data` folder together. These are development builds, not a signed installer or
production distribution.

## Create a Release executable

Double-click `Release\Build.bat` or run it from a terminal. It restores dependencies and builds
the standalone x64 Release executable at `Release\Plenact.exe`. It contains the app, runtime,
and demo data; Windows 11 extracts them into a temporary folder while the app runs. The executable
embeds the Plenact coral, ivory, and plum icon. Each build replaces `Release\BuildReport.txt` with
the build output and displays it when finished, including if the build fails. Generated Release
files are ignored by Git; the build script and readme are tracked. This is an unsigned development
build, not an installer. The running window also sets the icon for its title bar and taskbar.

The tests cover fixture decoding, List and Card moves, details, and invalid input; the UI smoke path can be
checked by moving a Card, opening it, and returning to the board. [The VS Code guide](Project/Vs/README.md) explains the
shared build and debugger configuration.

## Layout

- `Data/`: local synthetic workspace fixture
- `Application/`: WinUI application, fixture decoder, build script, and upstream attribution
- `Project/Vs/`: VS Code workspace and instructions
- `Release/`: Release build script, report, and runnable application files
- `Test/WinUI/`: fixture decoder tests
