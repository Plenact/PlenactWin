Plenact Windows demo

Run Plenact.exe on Windows 11 x64. This standalone executable contains the
application, its runtime, and the synthetic demo workspace. It extracts them
to a temporary folder while running and removes that folder after exit.
The executable uses the Plenact coral, ivory, and plum icon.
The running window uses it in the title bar and taskbar as well.
The header menu shows the current board, demo status, usage help, and an Exit command.

To rebuild, run Build.bat from this repository. It replaces Plenact.exe and
BuildReport.txt. The build requires the Visual Studio C++ and Windows App SDK
tools described in the repository README.

This is an unsigned development build, not a production installer. The demo
allows List headers to be dragged to reorder Lists and Cards to be dragged
within and between Lists for the current session. Moves reset when Plenact
closes. Card content is read-only, and the demo does not access a website or
database.
