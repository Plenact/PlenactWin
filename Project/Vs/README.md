# VS Code

Open [PlenactWin.code-workspace](PlenactWin.code-workspace) in VS Code, rather than opening this
directory alone. The workspace opens the repository root and provides shared settings, extension
recommendations, build tasks, and the C++ debug launch configuration

The root [CMakeLists.txt](../../CMakeLists.txt) and [CMakePresets.json](../../CMakePresets.json)
define the same application used by Qt Creator; this workspace does not maintain a separate build
definition

## Prerequisites

Follow the root [README](../../README.md#development-requirements) for the Windows/MSVC, CMake, and
Qt requirements. Install the recommended extensions

- **C/C++** (`ms-vscode.cpptools`), which supplies the Windows C++ debugger
- **CMake Tools** (`ms-vscode.cmake-tools`), which supplies CMake integration

Set the user environment variable `QT_ROOT` to the Qt kit directory, initially
`C:\Qt\6.8.3\msvc2022_64`, and fully restart VS Code after changing it. See
[shared configuration and restoration](../../README.md#shared-configuration-and-restoration). The VS
Code debugger does not require Qt Creator's CDB debugger

## Configure and build

1. Open the workspace file
2. Select `windows-msvc2022` if CMake Tools asks for a configure preset. To select it later, run
   **CMake: Select Configure Preset** from the Command Palette
3. Press **Ctrl+Shift+B** to run **Build Plenact (Debug)**. Its prerequisite **Configure Plenact**
   runs first

The application is built at:

```text
build\windows-msvc2022\bin\Debug\Plenact.exe
```

Paths here are relative to the repository root, not this `Project\Vs` directory. The build
automatically deploys the matching Qt runtime and QML imports beside the executables. No manual Qt
`PATH` adjustment is needed to run them

## Launch and debug

1. Open **Run and Debug** with **Ctrl+Shift+D**
2. Select **Plenact - Debug (MSVC)**
3. Press **F5**. The launch configuration configures and builds Debug before starting the
   application under the C++ debugger

The application opens the local, read-only synthetic workspace demo. Navigate from **Synthetic
board** to **Today**, then open **Gym — synthetic sample** to view its details. Use the back controls
to return to the List and Board

To check a C++ breakpoint, open [main.cpp](../../Application/main.cpp), place a breakpoint on
`engine.loadFromModule("Plenact", "Main");`, and press **F5**. Execution should pause before loading
the interface. Press **F5** again to continue. Use **Shift+F5** to stop debugging

This configuration supports C++ debugging; QML-specific debugging is not configured for the first
milestone

## Tests and Release builds

Run these commands in a PowerShell terminal at the repository root:

```powershell
cmake --preset windows-msvc2022
cmake --build --preset windows-debug
ctest --preset windows-debug

cmake --build --preset windows-release
ctest --preset windows-release
```

The interface test checks the window dimensions, white background, centered message, button
placement, and button's quit request. Tests use Qt's offscreen platform plugin, which is deployed
automatically for the test runner

The Release application is under `build\windows-msvc2022\bin\Release`. The workspace's **F5**
configuration intentionally continues to use Debug, regardless of the last build preset used in a
terminal

## Troubleshooting and restoration

- **Qt cannot be found:** verify `QT_ROOT` points to the MSVC x64 kit directory, restart VS Code,
  and configure again. Do not select a MinGW kit for this preset
- **No debugger or launch configuration:** check that C/C++ is installed and that you opened this
  workspace file, not just the repository's parent workspace
- **Missing Qt DLL or platform-plugin errors:** rebuild the matching configuration and check the
  deployment output. Keep the generated DLLs, plugin directories, and QML imports next to the
  executable; do not download individual DLLs. Launch `Plenact.exe` for the application, not
  `PlenactInterfaceTests.exe`
- **Restoring on another machine:** clone the repository, install the prerequisites, set `QT_ROOT`,
  open this workspace, and build. Ignored build output and local `CMakeUserPresets.json` are not
  required to restore the shared configuration
