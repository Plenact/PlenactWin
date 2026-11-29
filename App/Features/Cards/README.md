# Card workspace

CardWorkspace.cpp implements the desktop Card details surface and the shared read-only previews
used by templates and examples. It handles metadata, Notes, checklists, comments/history,
attachments, covers, and Card operations such as move, copy, archive, and export.

The interface uses MainWindow declarations from [Shell](../../Shell/README.md) and local model
operations from [Workspace](../../Workspace/README.md). Attachment ownership and copy behavior
must remain consistent with persisted Card identities.
