Plenact Windows demo

Run Plenact.exe on Windows 11 x64. This standalone executable contains the
application, its runtime, and the synthetic demo workspace. It extracts them
to a temporary folder while running and removes that folder after exit.
The executable uses the Plenact coral, ivory, and plum icon.
The running window uses it in the title bar and taskbar as well.
Tap the Board name at the upper right to switch Boards. The header menu also shows available
Boards. System contains local workspace status, Settings for the week start, and Exit; Help
contains usage help and About with the application version.
The Today, Week, Plans, and Activity navigation is centered below the Lists.

To rebuild, run Build.bat from this repository. It replaces Plenact.exe and
BuildReport.txt. The build requires the Visual Studio C++ and Windows App SDK
tools described in the repository README.

This is an unsigned development build, not a production installer. Create and
rename Boards, add and rename Lists, and create or edit Cards and Notes. Drag
List headers to reorder Lists and Cards within or between visible Lists. Use a
Card's context menu to move it to a List in another tab. Changes are
saved locally at %LOCALAPPDATA%\Plenact\workspace.json and are not synchronized.
The checked-in synthetic fixture is not modified. The demo does not access a
website or service. Today shows the selected Board's List named Today; Week shows
the Board's seven weekday Lists and sample Cards. Older workspaces are updated
additively on the Synthetic demo Board only; custom Boards and their content remain unchanged.
