# Plenact for Windows Desktop

Version: 1.0.0 demo

The Windows demo presents a calm, read-only path through a local synthetic Plenact workspace:
**Synthetic board → Today → Gym — synthetic sample**. The checked-in sample contains one active
Board, one List, and one Card. The demo shows the Card title and body, start and due values, location,
label, and supported checklist details.

The demo loads the published Model 1.0 synthetic JSON fixture from disk. CMake copies it beside the
built application under `demo-data/complete-workspace.json`. Fixture decoding and reference
resolution happen in C++; QML handles presentation and navigation

This is a local demonstration only. It does not connect to a website or service, access a database,
authenticate, synchronize, or edit and save workspace data. Attachment metadata is not displayed
because the fixture does not include verified original media bytes

## Development requirements

- Windows 11 x64
- Visual Studio 2022 or Build Tools 2022 with **Desktop development with C++**, the MSVC v143 x64
  tools, and a Windows SDK
- CMake 3.24 or newer
- Qt **6.8.3 MSVC 2022 64-bit**, including Qt Quick, Quick Controls 2, and Qt Test. The project
  requires Qt 6.8 or newer; 6.8.3 is the initial tested kit
- Qt Creator, or VS Code with Microsoft's C/C++ and CMake Tools extensions
- For Qt Creator C++ debugging: x64 **Debugging Tools for Windows** (CDB), installed with the
  Windows SDK. VS Code uses its C/C++ extension's Windows debugger

Review the licenses of the chosen Qt modules and distribution method before shipping binaries. This
source demo is not an installer or production release

## Shared configuration and restoration

The root `CMakeLists.txt` is the canonical project definition for both IDEs. Tracked
`CMakePresets.json` supplies shared Windows x64 Debug/Release build and test configurations. Neither
IDE owns a separate application build definition

Set `QT_ROOT` to the Qt **kit** directory, not the parent installation directory. For the initial
installation, run this once in PowerShell:

```powershell
[Environment]::SetEnvironmentVariable('QT_ROOT', 'C:\Qt\6.8.3\msvc2022_64', 'User')
$env:QT_ROOT = 'C:\Qt\6.8.3\msvc2022_64'
```

Restart IDEs after changing the persistent environment so they inherit it. On a new machine, install
the prerequisites, clone the repository, and set `QT_ROOT` to that machine's kit. No local-only
preset file is required. `CMakeUserPresets.json` is optional and ignored; necessary shared settings
belong in the tracked presets, not exclusively in that local file

## Build, test, and run from PowerShell

From the repository root:

```powershell
cmake --preset windows-msvc2022
cmake --build --preset windows-debug
ctest --preset windows-debug

& .\build\windows-msvc2022\bin\Debug\Plenact.exe
```

For an optimized build, use `windows-release` for both build and test commands. The executable is
then under `build\windows-msvc2022\bin\Release`. Each app build copies the synthetic fixture into
the executable's `demo-data` folder. On Windows, each executable's post-build step also uses Qt's
`windeployqt` to place the matching Qt DLLs, platform plugins, and QML imports alongside that
executable. The application and test runner therefore do not require Qt's `bin` on `PATH`, whether
launched by an IDE, CTest, or directly. Keep the generated files beside the executable; do not copy
just the `.exe` to another folder

These are development builds using the installed MSVC runtime, not a standalone redistributable.
Packaging, runtime installers, and signing are outside this demo

## Qt Creator

Open the root `CMakeLists.txt`, choose the preset-generated **PlenactWin: Windows x64 - MSVC 2022**
kit, and configure the project. Use its Debug configuration and select the `Plenact` run target.
Use **Ctrl+R** to run or **F5** to debug. The kit must have a working x64 CDB debugger for F5. See
[Project/Qt](Project/Qt/README.md)

## VS Code

Open [Project/Vs/PlenactWin.code-workspace](Project/Vs/PlenactWin.code-workspace). Accept the
recommended C++/CMake Tools extensions if they are missing. Choose `windows-msvc2022` when CMake
Tools asks for a configure preset

- **Ctrl+Shift+B** configures and builds Debug
- **F5**, with **Plenact - Debug (MSVC)** selected, configures, builds, and launches the C++ debugger
- To verify debugging, place a breakpoint in `Application/main.cpp` before `engine.loadFromModule`,
  press F5, then continue to the demo workspace

Both IDEs build the same application. QML-specific debugging is not configured for this milestone.
See the [VS Code guide](Project/Vs/README.md) for detailed build, debug, test, and troubleshooting
instructions

## Verification

Run the `Plenact.DemoWorkspace` CTest to verify fixture decoding, visible handling of a missing
fixture, Board-to-List-to-Card navigation, and return to the same List

## Layout

```text
CMakeLists.txt
CMakePresets.json
Application/       C++ application entry and fixture decoder
Data/              Local Model 1.0 synthetic workspace fixture
Interface/         QML workspace, Board, List, and Card views
Test/
  Interface/       Fixture decoding and navigation tests
Project/
  Qt/              Qt Creator instructions
  Vs/              VS Code workspace, build tasks, and launch configuration
```

The first demo presents the fixture's single active Board, List, and Card, following record IDs and
membership references. It is read-only and uses no web or database access. Keep decoding in C++;
add future application modules only when their responsibilities are implemented
