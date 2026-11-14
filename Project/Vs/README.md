# VS Code

Open [PlenactWin.code-workspace](PlenactWin.code-workspace) and install Microsoft's C/C++ extension.
Install the prerequisites in the [root README](../../README.md#development-requirements).

- **Ctrl+Shift+B** restores packages and builds the Debug x64 WinUI application.
- **F5** builds and launches **Plenact - Debug (MSVC)** with the C++ debugger.
- To run the fixture tests, execute
  `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\Applications\WinUI\Build.ps1 -Test`
  from the repository root.
  Add `-Configuration Release` for a Release build and test.

The build script locates Visual Studio 2022 MSBuild through `vswhere`. If it cannot find C++ tools,
install the required components using Visual Studio Installer. Package restore requires NuGet access.
The Debug application is `Applications\WinUI\x64\Debug\Plenact\Plenact.exe`; keep its runtime files and
`demo-data` folder together.
