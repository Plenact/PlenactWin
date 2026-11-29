# Standalone launcher

StandaloneLauncher.cpp and its project build the native launcher used for the single-file Windows
distribution. It reads the appended ZIP payload, extracts the application and runtime into a
temporary directory, runs Plenact, and cleans up after the application exits.

Use [BuildStandalone.ps1](../Scripts/BuildStandalone.ps1) to build and assemble the complete
executable. Building the launcher project alone does not append an application payload. Packaging
intermediates stay under App/x64/Release; shared icon resources come from Resources.
