# Workspace model and persistence

Contains the local workspace data structures and operations used by the desktop interface:

- DemoWorkspace.h defines Boards, Lists, Cards, planning records, and model operations.
- DemoWorkspace.cpp implements fixture decoding, local storage, dates, editing, and copy operations.
- SampleCardContent.cpp supplies rich examples, starter templates, and bundled sample-media setup.

The native [regression suite](../../Test/WinUI/README.md) exercises these operations. The checked-in
[fixture](../../Data/README.md) is separate from the user's saved workspace and must remain frozen
unless an intentional fixture change is part of the task.

UserDataExport.h/.cpp snapshots the current model and writes a cancellable Windows-local ZIP
containing the workspace and owned originals. See [export format](../../Doc/User-Data-Export.md).

Activity history optionally stores affected Board IDs and a historical Board-name snapshot.
Older entries remain unassigned; removed Board IDs are valid retained history. These additive
Windows-local store fields do not establish a shared iOS/cloud Activity contract.
