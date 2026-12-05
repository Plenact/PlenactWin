# Native workspace regression suite

DemoWorkspaceTest.cpp verifies fixture decoding, persistence, planning dates, Board/List/Card
operations, copying and templates, sample enrichment, attachments, and related model behavior.
Its project compiles the relevant workspace sources directly; it does not launch the desktop UI.

From the repository root:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\App\Scripts\Build.ps1 -Test
```

The runner receives [complete-workspace.json](../../Data/complete-workspace.json) as its fixture.
Build outputs stay in the ignored x64 directory. Interactive UI behavior needs separate in-app
verification in addition to these model regressions.

UserDataExportTest.cpp exercises complete local export and failure/cancellation preservation paths
using independent temporary workspaces; it runs through the same native regression executable.

Activity compatibility checks cover optional Board context, cross-board/deleted-Board identities,
and lossless reading of older entries without scope fields.
