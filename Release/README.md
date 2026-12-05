# Windows distribution

Contains the standalone Windows executable, its build report, the maintained Build.bat launcher,
and existing usage notes in [readme.txt](readme.txt). Build.bat invokes the packaging script and
records its output in BuildReport.txt.

Rebuilding replaces Plenact.exe and the report. See [build scripts](../App/Scripts/README.md) for
an alternate output destination. Generated release outputs remain ignored for new files; existing
tracked artifacts are preserved unless an intentional release update is requested.

[Suppl](Suppl/README.md) holds maintained supplementary artwork references.

## Plenact Windows demo

Run Plenact.exe on Windows 11 x64. This standalone executable contains the
application, its runtime, and the synthetic demo workspace. It extracts them
to a temporary folder while running and removes that folder after exit.
The executable uses the Plenact coral, ivory, and plum icon.
The running window uses it in the title bar and taskbar as well.
Tap the Board name at the upper right to switch Boards. The header menu also shows available
Boards. File is an empty placeholder for future commands. System contains local workspace status
and Settings for the week start; Help contains usage help and About with the application version.
Exit closes Plenact.
Week Boards retain centered Today, Week, Plans, and Activity navigation.
Other Boards show Plans, Activity, and + Add view at the bottom right.
Add view saves a unique name and selected existing Lists for the current Board.
Custom views share their Lists and Cards with Plans rather than copying data,
and their definitions survive restart. Add or reorder Lists in Plans; custom
views keep the saved selection order. Switching Boards from a custom view
returns to Plans.
The original Synthetic demo Board automatically shows the current Monday-Sunday
ISO work week, for example 11/9-11/15 (WW46). The saved title refreshes at launch
and within a minute of a week change while open, regardless of the week-start
setting. Manually renaming that Board opts out of automatic titles but retains
its week Board identity; other Board names are preserved.
Projects and Study are editable sample Boards with four Plans Lists and eight Cards
each, including Notes, labels, and checklists. Select one and open Plans to
explore it. They are added once without changing your selected Board. Existing
Boards with either name, and renamed or edited sample Boards, are left intact.
Boards > Delete current board asks for confirmation before permanently deleting
the selected Board and its Lists, Cards, and Notes. Cancel is the default.
The app selects the first remaining Board and records the deletion in Activity.
The last Board cannot be deleted; deleted demo Boards do not return at launch.

To rebuild, run Build.bat from this repository. It replaces Plenact.exe and
BuildReport.txt. The build requires the Visual Studio C++ and Windows App SDK
tools described in the repository README.

This is an unsigned development build, not a production installer. Create and
rename Boards, add and rename Lists, and create or edit Cards and Notes. Drag
List headers to reorder Lists and Cards within or between visible Lists. Use a
Card's context menu to move it to a List in another tab. Changes are
saved locally at %LOCALAPPDATA%\Plenact\workspace.json and are not synchronized.
The checked-in synthetic fixture is not modified. The demo does not access a
website or service. On week Boards, Today shares the current weekday List with Week,
followed by On the Table, In the Queue, and Scheduled. These three permanent
Lists are added empty to week Boards without changing existing
Cards or same-named Lists. They cannot be renamed and are hidden from Plans.
Scheduled does not assign dates or create reminders. Week shows
the Board's seven weekday Lists and sample Cards. Older workspaces are updated
additively on the Synthetic demo Board. Non-week Boards show all their retained
Lists in Plans and do not receive new calendar or Today Lists.
The former Today List's Cards are appended once to the current weekday, retaining
their order and details; the empty old List is removed. Adding, editing, dragging,
and deleting Cards updates the same List in both views. Right-click a Card for
confirmed deletion; Cancel is the default and deletion cannot be undone.
Today refreshes within a minute of a local day change without moving existing
weekday Cards. Missing current-day Lists are created empty on week Boards only.
