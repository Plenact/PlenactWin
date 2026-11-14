Plenact Windows demo

Run Plenact.exe on Windows 11 x64. This standalone executable contains the
application, its runtime, and the synthetic demo workspace. It extracts them
to a temporary folder while running and removes that folder after exit.

To rebuild, run Build.bat from this repository. It replaces Plenact.exe and
BuildReport.txt. The build requires the Visual Studio C++ and Windows App SDK
tools described in the repository README.

This is an unsigned development build, not a production installer. The demo
is read-only and does not access a website or database.
