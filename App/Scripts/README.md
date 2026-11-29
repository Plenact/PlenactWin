# Build and packaging scripts

Build.ps1 discovers Visual Studio 2022, builds the WinUI application, and optionally runs workspace
regressions. BuildStandalone.ps1 builds Release and packages its application/runtime payload with
the native launcher into a single executable.

From the repository root:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\App\Scripts\Build.ps1 -Test
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\App\Scripts\BuildStandalone.ps1
```

Standalone packaging replaces Release/Plenact.exe by default. Pass -OutputPath with an alternate
existing destination directory to preserve that executable. See the [root build guide](../../README.md)
for prerequisites and the [layout guide](../../Doc/Application-Layout.md) for output paths.
