# Plenact for Windows Desktop

Plenact for Windows is a local workspace built with C++ and WinUI 3. On first launch, it seeds a
workspace from the checked-in Model 1.0 fixture and saves the editable copy at
`%LOCALAPPDATA%\Plenact\workspace.json`; the fixture itself remains unchanged.

Select a Board from the upper-right Board picker or the Application menu. Create and rename Boards, add
and rename Lists, and create or edit Cards and their Notes. Drag List headers to reorder Lists and
drag Cards within or between Lists shown together. Use a Card's context menu to move it to a List in
another tab. Changes are saved locally and restored when the app is reopened. Today shows the
selected Board's current weekday List (the same List shown in Week), followed by On the Table, In the Queue, and
Scheduled. These three permanent Lists are added empty to week Boards, preserving
any same-named Lists and their Cards. They cannot be renamed and are hidden from Plans, which shows
the Board's other non-weekday Lists. Cards remain editable and movable between Lists.
Scheduled is a holding List; placing a Card there does not assign dates or create reminders.
The former Today List is migrated once: its Cards are appended to the current weekday in their
existing order, preserving IDs and details, and the empty old List is removed. Additions, edits,
drag reordering, and confirmed Card deletion share the same saved data in Today and Week.
Right-click a Card for Delete Card; deletion cannot be undone and Cancel is the default.
The current weekday refreshes within a minute of a local day change; Cards stay on their original
weekday. Missing current-day Lists are created empty on week Boards.
Week shows the selected Board's seven weekday Lists and sample Cards in order. Change the week
start between Sunday and Monday from System > Settings in the Application menu at the bottom of the left navigation; the preference is saved locally.
Older workspaces receive missing sample weekday Lists on the Synthetic demo Board only; custom
Boards and their existing Lists and Cards remain unchanged.
The original Synthetic demo Board is titled for the current Monday-Sunday ISO work week, such as
`11/9-11/15 (WW46)` on November 15, 2026. Its title is saved and refreshes at launch and within a
minute of a week change while open, independently of the weekday-order setting. Renaming it
manually opts out of automatic titles but retains its week Board identity; other Board names are preserved.
Non-week Boards (including Projects, Study, and newly created Boards) show Boards and Activity,
followed by + Add view in the Planning context bar.
Plans shows every List on these Boards, including any Today or weekday Lists retained from earlier
demos. No retained content is deleted, and new calendar or Today Lists are not added to non-week Boards.
Add view saves a unique name and one or more existing Lists from the current Board, in their displayed
List order. Its navigation button appears only on that Board; definitions survive restart. Views refer to
List IDs rather than copies, so renaming Lists and adding, editing, deleting, or reordering their
Cards shares changes with Plans. Add or reorder source Lists in Plans; custom views keep their saved
List selection and order. Switching Boards from a custom view returns to Plans.
The demo also adds editable Projects and Study Boards, each with four Plans Lists and eight Cards
containing Notes, labels, and sample checklists. Browse them in Plans after selecting a Board.
They are added once at launch without changing your selected Board. Existing Boards named
Projects or Study are left untouched, and renamed or edited sample Boards are not reseeded.
Use Boards > Delete current board to delete the selected Board after confirmation, including its
Lists, Cards, and Notes. Deletion cannot be undone; Cancel is the default. The app switches to the
first remaining Board and records the deletion in Activity. The last Board cannot be deleted.
Deleted demo Boards stay deleted after restarting.
Week Board navigation appears in the Planning context bar. Activity shows the
100 most recent local changes. Card details also show location, labels, and
read-only checklist progress. Comments are not available. Attachment media is not displayed
because the fixture has no verified original bytes.

Plans opens a directory of the current Board's planning Lists and other Boards. Select a List to
open it directly, or use **Open Board** for the existing side-by-side List layout and drag and drop.
From either screen, **Back to Plans** returns to the directory.

Activity opens **Saved**, with recently viewed and bookmarked Cards from across the workspace.
Use **Bookmark** or **Remove bookmark** in Card details. **Due soon** includes overdue Cards and
Cards due before the start of the seventh day from today. **By label** groups Cards by their labels,
and **Recent changes** shows the existing local change history. Select a Card to open its details.

The upper-right picker groups **My day** and **Library** under **Your workspace**, week Boards under
**Weekly planning**, and other Boards under **Your Boards**, with visual dividers. Its selection marker
tracks the screen being viewed; My day and Library do not mark an underlying Board as active. **My content** browses and searches
Boards, Lists, Cards, and Notes across the workspace. Select a result to preview it, then open its
original. Search includes Card Notes, labels, and stored dates.

**Examples** previews offline planning Lists. Choose a destination Board and **Add a copy** to
create your own editable List. To make a reusable template from a List, select it in My content and
choose **Save as template**. Find the saved copy in **Templates**, choose a Board, and create a new
List from it. Copies get fresh IDs and keep Notes, labels, and checklists. Dates, checklist progress,
bookmarks, and visits start fresh. **Workspace data** shows local counts and the workspace file path.

The app does not connect to a website or service, authenticate, or synchronize data.

The user avatar at the upper left of the navigation opens **Account & Settings**. Save a local
display name to show your first initial in the avatar, and choose Monday or Sunday as the first day of the
week. Save commits the profile and preference together; Cancel discards the draft. Clearing the
name returns the generic avatar when no photo is saved. These values are stored with this PC's local workspace.
The expanded navigation shows a large circular portrait. Choose a local PNG, JPEG, or BMP in
Account & Settings; Save stores a small PNG thumbnail with the workspace. Choose **Use initials**
and Save to clear the photo. The sidebar hides completely when collapsed. Use the top-left hamburger to reopen it.
The account menu also offers week-start shortcuts and local workspace status.

## Desktop planning beta

The app opens on **My day**, a bottom sheet over today's **Day** view on the current weekly
Board. The sheet meets the bottom edge with square lower corners and no bottom border.
It fits its content up to 85% of the Board area, with internal scrolling for longer plans.
Drag the My day title grip up or down to resize, with a 180-pixel minimum (or the available cap
in a small window). The preferred height is saved locally as a proportion of the Board area.
Focus the grip and use Up/Down to resize by 32 pixels, Home to fit content, or End for 85% height.
Resizing does not dismiss the sheet.
Click the exposed Day area, use the close button, or press Escape to reveal Day. Clicking within
the sheet keeps it open; modal editors retain their own Escape behavior. The panel slides down off-screen on dismissal; both the rise and slide
respect Windows' animation setting. Selecting My day again or clicking the logo reopens it.
Use **Shape my day** to save a direction for the local calendar day
and choose priorities from existing Cards. **Adjust my plan** explicitly saves changes; Cancel
discards the draft. Priorities open the original Cards and follow moves between Lists on their
owning Board. A deleted source shows a retained title and an unavailable message.

**Commitments** shows activities whose stored date range includes today. Open a Card to edit
its start or due date. **Open my Day** and **Review my Week** open the weekly planning Board.
A new local day starts a separate daily plan while previous plans remain in the workspace file.

The collapsible left navigation offers **My day**, **Today**, **Planning**, and **Library**.
**Today** opens the current weekly Board directly in its Day tab, without the My day panel.
Planning has a
top context bar for **Day**, **Week**, **Boards**, and **Activity** on week Boards. Other Boards
offer **Boards**, **Activity**, and custom views. **Boards** opens the planning List directory;
**Open Board** enters the editable Kanban. The Plenact logo returns to My day.

## Development requirements

- Windows 11 x64
- Visual Studio 2022 or Build Tools 2022, with Desktop development with C++, MSVC v143 x64,
  a Windows SDK, and C++ Windows App SDK / WinUI support
- VS Code with the Microsoft C/C++ extension, if using the included workspace
- NuGet access for the first restore of the packages in `App\packages.config`

C++ sources follow the repository `.clang-format` (140-column lines); format with clang-format
from the Visual Studio 2022 LLVM tools. Hand-aligned demo seed data is protected by
`// clang-format off` markers. Files carry 100-column banner headers with Doxygen-style
`@file`/`@fcn` documentation on every file and function, following the workspace Style templates;
program entry files additionally carry author, date, and legal metadata.

## Build, test, and run

From the repository root in PowerShell:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\App\Build.ps1 -Test
& .\App\x64\Debug\Plenact\Plenact.exe
```

Add `-Configuration Release` to build and test Release. Keep the executable, its runtime files,
and the `demo-data` folder together. These are development builds, not a signed installer or
production distribution.

## Create a Release executable

Double-click `Release\Build.bat` or run it from a terminal. It restores dependencies and builds
the standalone x64 Release executable at `Release\Plenact.exe`. It contains the app, runtime,
and demo data; Windows 11 extracts them into a temporary folder while the app runs. The executable
embeds the Plenact coral, ivory, and plum icon. Each build replaces `Release\BuildReport.txt` with
the build output and displays it when finished, including if the build fails. Generated Release
files are ignored by Git; the build script and readme are tracked. This is an unsigned development
build, not an installer. The running window also sets the icon for its title bar and taskbar.
To preserve an existing executable, pass an alternate existing destination to
`App\BuildStandalone.ps1` with `-OutputPath`, such as
`.\App\BuildStandalone.ps1 -OutputPath .\Release\Plenact-Updated.exe`.

The tests cover fixture decoding, local workspace persistence, automatic work-week titles,
weekday ordering and preference
compatibility, scheduled date ranges, Activity compatibility, List and Card moves, details, and
invalid input. The UI smoke path can be checked by switching the week start in Settings, checking
the weekday order in Week, then checking Today, Plans, and Activity and restarting the app to
confirm that the preference and changes remain. [The VS Code guide](Project/Vs/README.md)
explains the shared build and debugger configuration.

## Layout

- `Data/`: local synthetic workspace fixture
- `App/`: WinUI application, fixture decoder, build script, and upstream attribution
- `Project/Vs/`: VS Code workspace and instructions
- `Release/`: Release build script, report, and runnable application files
- `Test/WinUI/`: fixture decoder tests

### View navigation shortcuts

**Ctrl+Space** opens or closes the left navigation sidebar from any view, including when
search fields or other controls have focus. Modal editors retain control until saved or cancelled.

With the sidebar open, **Ctrl+1**, **Ctrl+2**, **Ctrl+3**, and **Ctrl+4** open **My day**,
**Today**, **Planning**, and **Library**. The sidebar takes priority over section shortcuts; Ctrl+5–9 do not select
content behind it. Close the sidebar to use **Ctrl+1–9** for destinations in their displayed
order within Library or Planning.
Library uses **Ctrl+1–4** for My content, Templates, Examples, and Workspace data.
On week Boards, Planning uses **Ctrl+1–4** for Day, Week, Boards, and Activity;
other Boards use **Ctrl+1–2** for Boards and Activity. Custom views follow those entries,
up to Ctrl+9. The floating Add view action is not a destination and is not numbered.
Hover over a destination to see its shortcut. With the sidebar closed, section shortcuts dismiss My day and navigate the underlying Planning views.
Navigation shortcuts take priority over focused search fields, filters, result rows, and other
controls. A successful shortcut dismisses transient menus and notification panels. Modal editing
dialogs keep control until saved or cancelled; numbers without a destination have no effect.

### Local notifications

The header bell shows date reminders from Cards across every Board, grouped into **Overdue**,
**Due today**, **Starting today**, and **Due in the next seven days**. A Card appears once,
prioritizing overdue and due-today reminders. The badge counts matching Cards; it is not an
unread-message count. Select a reminder to open the original Card and review or edit its dates.
Reminders refresh when opening the bell, refreshing a view, or the running app rolls into a new day.
Cards do not yet have a completed state, so reminders remain date-based until their dates change
or the Card is removed. No cloud connection or Windows notification permission is required.
These are in-app reminders, with no background delivery while Plenact is closed.
