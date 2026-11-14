# Plenact for Windows Desktop

Version: 1.0.0

The first application milestone uses C++17 and Qt 6 Quick/QML. It opens a fixed-size, white 400 x
400 client area with **Hello Plenact** centered in it. The **Ok** button beneath the message quits
the application. Window dimensions are Qt device-independent pixels; Windows display scaling and the
native title bar affect the physical outer size

This is a hello-window milestone, not the later Board/data demo. It does not load user data, connect
to a service, or implement synchronization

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
source milestone is not an installer or production release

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
then under `build\windows-msvc2022\bin\Release`. On Windows, each executable's post-build step uses
Qt's `windeployqt` to place the matching Qt DLLs, platform plugins, and QML imports alongside that
executable. The application and test runner therefore do not require Qt's `bin` on `PATH`, whether
launched by an IDE, CTest, or directly. Keep those generated files beside the executable; do not
copy just the `.exe` to another folder

These are development builds using the installed MSVC runtime, not a standalone redistributable.
Packaging, runtime installers, and signing are outside this first milestone

## Qt Creator

Open the root `CMakeLists.txt`, choose the preset-generated **PlenactWin: Windows x64 - MSVC 2022**
kit, and configure the project. Use its Debug configuration and select the `Plenact` run target. Use
**Ctrl+R** to run or **F5** to debug. The kit must have a working x64 CDB debugger for F5. See
[Project/Qt](Project/Qt/README.md)

## VS Code

Open [Project/Vs/PlenactWin.code-workspace](Project/Vs/PlenactWin.code-workspace). Accept the
recommended C++/CMake Tools extensions if they are missing. Choose `windows-msvc2022` when CMake
Tools asks for a configure preset

- **Ctrl+Shift+B** configures and builds Debug
- **F5**, with **Plenact - Debug (MSVC)** selected, configures, builds, and launches the C++
  debugger
- To verify debugging, place a breakpoint in `Application/main.cpp` before `engine.loadFromModule`,
  press F5, then continue to the window

Both IDEs build the same application. QML-specific debugging is not configured for this milestone.
See the [VS Code guide](Project/Vs/README.md) for detailed build, debug, test, and troubleshooting
instructions

## Initial verification

- Qt 6.8.3 / MSVC 2022 x64: Debug and Release build and CTest pass
- The test runner also passes directly with Qt removed from `PATH`
- The actual graphical window and **Ok**-to-exit behavior were checked
- Qt Creator 20.0.2 launched the application under its C++ debugger
- VS Code F5 launch and **Ok**-to-exit were confirmed by the developer

## Layout

```text
CMakeLists.txt
CMakePresets.json
Application/       C++ application entry and lifecycle
Interface/         QML welcome interface
Test/
  Interface/       Window layout and button/quit regression test
Project/
  Qt/              Qt Creator instructions
  Vs/              VS Code workspace, build tasks, and launch configuration
```

Application modules live directly under the repository root and are grouped by responsibility. This
milestone needs no C++ headers. Add Task, Data, or other modules only when those responsibilities
are implemented