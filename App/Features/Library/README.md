# Library interface

LibraryView.cpp presents workspace-wide content, templates, examples, and workspace-data views.
It builds search/filter results and previews, opens original records, and applies reusable content.

The Library uses the shared [Card workspace](../Cards/README.md) for Card previews and the
[workspace model](../../Workspace/README.md) for content and copy operations. Its static controls
are declared in [Shell](../../Shell/README.md).

My content includes workspace-wide Recently viewed, Bookmarked, Due soon, and By label filters.
These collections respect search and open original Cards; Activity is the separate scoped change timeline.
