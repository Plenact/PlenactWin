# Project documentation

The Windows application baseline is **C++/WinUI 3**, using C++/WinRT and XAML.
This directory contains project-specific explanations and maintenance conventions:

- [Application layout](Application-Layout.md): Directory responsibilities, build paths, and ownership.
- [Readability standard](Readability-Standard.md): Source presentation, documentation, and verification rules.
- [iOS/Windows model discussion register](../../Doc/PLENACTIOS_MODEL_SYNC_OPENS.md): 192 tracked discussion items about shared data, product design, compatibility, and desktop implications.

The repository's [README](../README.md) provides application behavior and development instructions.
Keep this documentation aligned with source moves, entry-point changes, and established conventions.

## Ecosystem references

- [Shared platform status](../../Doc/Platform-Status.md): implemented versus planned client capabilities.
- [Documentation ownership and sync](../../Doc/Documentation-Map.md): source authority and review workflow.
- [Shared design](../../Doc/Design/README.md): common intent with explicit iOS implementation scope.

Windows runtime/build details stay in this repository; shared narrative mirrors are not maintained here.

- [User-data export](User-Data-Export.md): saved workspace/attachment ZIP, failure behavior, and format boundaries.

- [Activity and Library collections](Activity-and-Library.md) — scoped change history and workspace-wide Card discovery.

## Shared ecosystem documentation

See [platform status](../Doc/Platform-Status.md) and [documentation ownership](../Doc/Documentation-Map.md).
This README and [Windows documentation](Doc/README.md) own local desktop behavior. Shared iOS design
references do not imply identical desktop features or completed canonical synchronization.

Select a Board by clicking the active title beside the Plenact icon. Create and rename Boards, add
and rename Lists, and create or edit Cards and their Notes. Drag List headers to reorder Lists and
drag Cards within or between Lists shown together. Use a Card's context menu to move it to a List in
another tab. Changes are saved locally and restored when the app is reopened. Today shows the
selected Board's current weekday List (the same List shown in Week), followed by On the Table, In the Queue, and
Scheduled. These three permanent Lists are added empty to week Boards, preserving
any same-named Lists and their Cards. They cannot be renamed and are hidden from Boards, which shows
the Board's other non-weekday Lists. Cards remain editable and movable between Lists.
Scheduled is a holding List; placing a Card there does not assign dates or create reminders.
The former Today List is migrated once: its Cards are appended to the current weekday in their
existing order, preserving IDs and details, and the empty old List is removed. Additions, edits,
drag reordering, and confirmed Card deletion share the same saved data in Today and Week.
Right-click a Card for Delete Card; deletion cannot be undone and Cancel is the default.
The current weekday refreshes within a minute of a local day change; Cards stay on their original
weekday. Missing current-day Lists are created empty on week Boards.
Week shows the selected Board's weekday Lists in calendar order, followed by its other planning Lists.
Day, Week, full Board, and saved custom Kanban views end with **+ Add another list**. Enter a name to append an empty List
to the selected Board; cancelling leaves the Board unchanged. The new List is brought into view
and is saved with the workspace. Day shows additional planning Lists after its current weekday
and permanent Lists. Creating a List in a saved custom view also appends its ID to that view
without changing any other saved view. Change the week
start between Sunday and Monday from System > Settings in the title-bar Application menu; the preference is saved locally.
Older workspaces receive missing sample weekday Lists on the Synthetic demo Board only; custom
Boards and their existing Lists and Cards remain unchanged.
The original Synthetic demo Board is titled for the current Monday-Sunday ISO work week, such as
`11/9-11/15 (WW46)` on November 15, 2026. Its title is saved and refreshes at launch and within a
minute of a week change while open, independently of the weekday-order setting. Renaming it
manually opts out of automatic titles but retains its week Board identity; other Board names are preserved.
Non-week Boards (including Projects, Study, and newly created Boards) show Boards and Activity,
followed by + Add view in the Planning context bar.
Boards shows every List on these Boards, including any Today or weekday Lists retained from earlier
demos. No retained content is deleted, and new calendar or Today Lists are not added to non-week Boards.
Add view saves a unique name and one or more existing Lists from the current Board, in their displayed
List order. Its navigation button appears only on that Board; definitions survive restart. Views refer to
List IDs rather than copies, so renaming Lists and adding, editing, deleting, or reordering their
Cards shares changes with Boards. Add or reorder source Lists in Boards; custom views keep their saved
List selection and order. Switching Boards from a custom view returns to Boards.
The demo also adds editable Projects and Study Boards, each with four planning Lists and eight Cards
containing Notes, labels, and sample checklists. Browse them in Boards after selecting a Board.
They are added once at launch without changing your selected Board. Existing Boards named
Projects or Study are left untouched, and renamed or edited sample Boards are not reseeded.
Use Boards > Delete current board to delete the selected Board after confirmation, including its
Lists, Cards, and Notes. Deletion cannot be undone; Cancel is the default. The app switches to the
first remaining Board and records the deletion in Activity. The last Board cannot be deleted.
Deleted demo Boards stay deleted after restarting.
Week Board navigation appears in the Planning context bar. Activity shows the
100 most recent local changes. Cards open in the desktop workspace described below. Legacy fixture
attachment metadata without original files is not presented as available media.

**Boards** opens the selected Board directly as side-by-side Kanban Lists, with editable Cards,
drag and drop, and **+ Add another list** at the right. Week Boards show their non-weekday planning
Lists here; Day and Week provide the calendar views. Switch Boards by clicking the active title beside the Plenact icon.
Opening a specific List from Library keeps its focused view with **Back to Board** to restore
the full planning Board.

Activity opens a newest-first change timeline, grouped by local date. **Scope** defaults to
**This board**, with the selected Board named above its changes; **All boards** shows the retained
workspace history. New changes record affected Board IDs and historical Board names. Cross-board
Card moves/copies appear for both Boards, and deleted Board names remain in All boards. Earlier
entries without recorded ownership remain intact and are explicitly marked as unassigned in
All boards; they are not guessed into the selected Board. The retained limit is the latest 100
changes across the workspace, not 100 per Board. This is recorded change history, not a cloud audit log.

Library > **My content** now offers **Recently viewed**, **Bookmarked**, **Due soon**, and **By label**
in its content filter, alongside Boards, Lists, and Cards and Notes. These collections explicitly
span **All boards** and respect the Library search. Recently viewed shows up to 20 active Cards;
Due soon includes overdue, incomplete Cards and due dates before the start of the seventh day
from today. Selecting a collection result opens its original Card. Archived Cards remain under
Workspace data > Archived Cards.

The active Board's name is displayed prominently beside the Plenact icon. Click the title or
its small dropdown indicator to switch Boards or choose **+ Create board...**; the picker opens
below the title. Tab to the title and press Enter or Space for keyboard access. The separate
upper-right Switch board button is removed, leaving search and notifications there.
Long titles trim to available width and retain the full name in the title button's tooltip.
The title and dropdown indicator use a subtle green text-color change on hover and a darker
pressed color, without a background highlight or font-size shift. With Windows animations enabled,
the title and indicator lift 2 pixels on hover over 150 ms, settle 1 pixel below rest on press
over 80 ms, and ease back on release or exit. Only the visible content moves; the clickable area
stays fixed. Interrupted transitions continue from the current position. With animations disabled,
all motion is suppressed and the color feedback remains. Keyboard focus stays visible.
My day and Library show their own context titles and can use the same picker to open a Board.
The Application menu's Boards submenu keeps New, Rename, and Delete commands with explicit
selected-Board context rather than a duplicate selection list. My day and Library remain
available through the sidebar and its existing shortcuts.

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
and Save to clear the photo. The sidebar hides completely when collapsed. Click the orange Plenact icon or press Ctrl+Space to reopen it.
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
respect Windows' animation setting. Selecting My day again from the sidebar reopens it.
Use **Shape my day** to save a direction for the local calendar day
and choose priorities from existing Cards. **Adjust my plan** explicitly saves changes; Cancel
discards the draft. Priorities open the original Cards and follow moves between Lists on their
owning Board. A deleted source shows a retained title and an unavailable message.

**Commitments** shows activities whose stored date range includes today. Open a Card to edit
its start or due date. **Open my Day** and **Review my Week** open the weekly planning Board.
A new local day starts a separate daily plan while previous plans remain in the workspace file.

The collapsible left navigation offers **My day**, **Today**, **Planning**, and **Library**.
The title-bar **hamburger (☰)** opens the Application menu; the **orange Plenact icon** or
**Ctrl+Space** opens or closes the sidebar. The former lower Application menu button is removed.
Choosing a command from the Application menu dismisses the sidebar before
opening its destination or dialog. Board selection opens that Board directly, including from
My day or Library; browsing the menu without choosing a command leaves the sidebar open.
**Today** opens the current weekly Board directly in its Day tab, without the My day panel.
Planning has a
top context bar for **Day**, **Week**, **Boards**, and **Activity** on week Boards. Other Boards
offer **Boards**, **Activity**, and custom views. **Boards** opens the editable Kanban directly. Open My day from the sidebar.

## Development requirements

- Windows 11 x64
- Visual Studio 2022 or Build Tools 2022, with Desktop development with C++, MSVC v143 x64,
  a Windows SDK, and C++ Windows App SDK / WinUI support
- VS Code with the Microsoft C/C++ extension, if using the included workspace
- NuGet access for the first restore of the packages in `App\packages.config`

The [Plenact readability standard](Doc/Readability-Standard.md) defines the agreed spacing,
file/type/function headers, declaration descriptors, language-specific rules, and verification
workflow. The initial adoption covers maintained Windows source, tests, scripts, and UI/project
configuration. Function documentation uses `@fn`. Run `python .\Tools\Readability.py` for the
read-only C++ check; see [Readability tooling](Tools/README.md) for formatting and verification.

The repository `.clang-format` currently specifies 140-column C++ lines and permits up to two
blank lines. Use clang-format from the Visual Studio 2022 LLVM tools. Hand-aligned demo seed
data is protected by narrow `// clang-format off` regions. See the standard for remaining
formatter and supplemental-check work.

## Build, test, and run

From the repository root in PowerShell:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\App\Scripts\Build.ps1 -Test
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
`App\Scripts\BuildStandalone.ps1` with `-OutputPath`, such as
`.\App\Scripts\BuildStandalone.ps1 -OutputPath .\Release\Plenact-Updated.exe`.

The tests cover fixture decoding, local workspace persistence, automatic work-week titles,
weekday ordering and preference
compatibility, scheduled date ranges, Activity compatibility, List and Card moves, details, and
invalid input. The UI smoke path can be checked by switching the week start in Settings, checking
the weekday order in Week, then checking Today, Boards, and Activity and restarting the app to
confirm that the preference and changes remain. [The VS Code guide](Project/Vs/README.md)
explains the shared build and debugger configuration.

## Layout

- [Data](Data/README.md): local synthetic workspace fixture
- [App](App/README.md): WinUI bootstrap and project, with Shell, Features, Workspace, Presentation,
  Packaging, Resources, Assets, Scripts, and Legal folders. See [application layout](Doc/Application-Layout.md).
- [Project](Project/README.md): editor setup, including the VS Code workspace and instructions
- [Release](Release/README.md): Release build script, report, and runnable application files
- [Test](Test/README.md): native workspace regressions
- [Doc](Doc/README.md): application layout and maintenance standards
- [Tools](Tools/README.md): readability checks and their regression tests

### View navigation shortcuts

**Space** opens My day from an idle Day view, including after the startup preview slides
away. Focused Cards, buttons, text fields, and open popups retain their normal Space
behavior. A Day tab deliberately focused with Tab also retains normal activation.
Ctrl+Space continues to toggle the sidebar; manually opened My day stays open.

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
Completed and archived Cards do not produce date reminders. Completing checklist actions does
not complete the Card itself. No cloud connection or Windows notification permission is required.
These are in-app reminders, with no background delivery while Plenact is closed.

## Desktop Card workspace

All live Cards now open in a shared workspace above the current Board or Library, with an optional
image cover, title/completion control, compact action toolbar, working details on the left, and
Comments & History on the right. Hide/show activity expands the working area. Narrow windows stack
the discussion below the details. Close or Escape returns to the underlying view; modal editors
retain Escape until saved or cancelled. Navigation shortcuts do not interrupt an open Card editor.

- Edit title, Notes, manual local members, comma-separated labels, location, and start/due dates
  through explicit Save/Cancel editors. Maps opens a place-search query in the default browser.
- Add checklists and editable standard actions, web links (HTTP/HTTPS), or links to existing Cards.
  Completion is saved immediately, with progress and per-Card history. Legacy Action Detail labels
  remain visible; nested iOS Action Detail editing is not implemented by this local Windows format.
- Post local comments with the local profile name and actual timestamps. Card workspace changes
  produce retained history; existing workspace Activity is not fabricated into historical Card events.
- Attach files up to 50 MB. Originals are copied into `attachments` beside `workspace.json` with
  generated filenames. PNG/JPEG/BMP attachments can be used as a cover. Missing originals are shown
  as unavailable. Retained files are not deleted automatically; back up the workspace and attachment
  directory together. Opening a file uses its Windows-associated application.
- The upper action menu offers Move, Copy, Archive, Archived Cards, cover removal, and Share/export
  metadata. Archives retain full content in their original List; restore via the Card menu or
  Library > Workspace data > Archived Cards. Card copies preserve dates but reset completion,
  comments/history, and bookmarks. Template copies also reset dates.
- Share/export writes a `Plenact.Windows.LocalCard.v1` JSON metadata document to an explicitly chosen
  file. It does not embed attachment bytes, grant shared access, upload anything, or claim canonical
  Model 1.0/iOS import/export compatibility. Members are manual names, not verified account identities.

Existing saved List templates and all built-in examples use the same Card workspace as read-only
previews. Examples now include planning labels and first-step checklists. Template application keeps
Notes, labels, manual assignments, locations, and immutable attachment references while resetting
dates, completion, comments, history, and recent-visit/bookmark state. List, Card, checklist, action,
and attachment identities are refreshed; links between Cards copied together target the fresh copies.
Existing templates are preserved rather than replaced or reseeded. Optional rich fields and archives
are backward compatible with older local workspace documents; this is still the offline Windows store.

### Rich built-in examples and templates

The built-in catalog now includes three bundled cover images (lakeside, creative studio, woodland
path) and real offline creative/project/learning worksheets. Every built-in example Card has a
cover, themed labels, manual example assignments, structured Notes, a detailed checklist, and a
clearly labeled example discussion. Related-Card actions link neighboring examples. Selected Cards
also include a worksheet attachment; no downloads or external account are needed to view covers.
Example discussions use a named example guide and an **Example discussion** label, never invented
user timestamps or activity. Copies created from templates start with fresh comments and history.

On the first rich-content upgrade, three **Example - ...** List templates are added to Library.
Untouched built-in Cards in their original Lists receive richer supporting content once. Cards
with edited titles, Notes, dates, labels, checklist progress, or other rich fields are left alone;
moved, archived, and deleted Cards are not rewritten or recreated. Custom templates are retained.
The upgrade marker is persisted, so later edits, cleared covers, and deleted sample templates stay
as the user leaves them. New Cards created by the user still start blank.

Bundled media is copied into the local attachment directory without overwriting any existing file.
It is included in F5 and standalone payloads. The cover artwork was generated for this project;
worksheet files are editable examples. Existing workspaces should be backed up with their attachment
directory as usual; this change does not connect cloud services or import personal iOS content.

### My day startup preview

On launch, an untouched My day panel slides down after 1.75 seconds using the existing
400 ms dismissal animation, leaving the Day planning view accessible. Pointer movement,
clicks/touch, scrolling, or keyboard input cancel this startup-only dismissal. Navigation
also cancels it; reopening My day manually never rearms the timer. Open popups or Card
details prevent automatic dismissal. No daily plan or saved panel-height preference changes.

### Export your Windows user data

Account & Settings now includes **Your Data > Export User Data**. Save the current local workspace
and owned attachment originals into one ZIP with a manifest. Unsaved profile drafts are not included;
Cancel stops the export. See [export contents, limits, and verification](Doc/User-Data-Export.md).
This is a Windows-local export; iOS-format compatibility and in-app restore are not provided.


## Daily moods

Customize automatic or fixed daily palettes, window phrases, subtitles, and start times in
Account & Settings. Preview, reset, Save, and Cancel are described in [Daily moods](Daily-Moods.md).

- [Contextual header actions](Header-Actions.md): capture, navigation, settings access, and temporary view filters.

### Compact My day presentation

My day enters over 450 ms, with a maximum width of 1,080 px, 16 px content/panel padding,
a 20 px title, and tighter content spacing. The sheet remains attached to the bottom edge.
Saved height, drag/keyboard resizing, the 85% height ceiling, the 1,750 ms startup idle wait,
and the 400 ms slide-down dismissal retain their existing behavior. Windows animation
preferences continue to apply.

On app startup, Day appears first and My day waits 200 ms before beginning its entrance.
Input, navigation, or an open editor cancels this automatic offer. Opening My day manually
remains immediate, and its 1,750 ms idle-dismissal wait begins after the delayed opening.

My day opening and dismissal reuse the already-rendered Day Board when its Board, local
date, and saved data remain current. Card controls and scroll positions stay in place during
the sheet animation. Model edits, date changes, and changes of planning surface still rebuild
the Board as needed.

My day has a distinct, full-width header band using the active mood's quiet title-bar
companion color. A small Plenact mark, title, and date form one draggable group, separated
from the planning content by a subtle divider. Header text, resize grip, and Close control
use contrasting ink in light, dark, and customized moods. The body keeps its compact padding.
