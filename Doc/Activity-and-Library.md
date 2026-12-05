# Activity and Library collections

Activity is a change timeline in Planning, rather than a second content directory. It defaults
to **This board** and names the selected Board. **All boards** is an explicit workspace-wide scope.
Changes retain newest-first order, local timestamps, and date separators; empty states explain
what is shown. Navigation and reading a Card do not fabricate change events.

## History ownership and compatibility

New recorded changes store optional `board_ids` and `board_context` fields in each Windows-local
Activity entry. IDs support filtering, while the historical name snapshot survives renaming or
deleting a Board. Card move/copy operations record source and destination IDs. Direct Card edits,
archives, restores, and Library template actions record the actual owner rather than whichever
Board happens to be selected behind the editor.

Legacy entries have no reliable owner. They remain unchanged, appear only under All boards,
and are labelled **Earlier activity · board not recorded**. Missing new fields decode to empty
values; deleted Board references are allowed in history. There is no inferred backfill, migration,
cloud synchronization, or claim of compatibility with an unpublished iOS Activity format.
The existing newest-100 workspace-wide retention cap remains; a Board can have no retained events.

## Finding Cards in Library

Under My content, the content filter adds Recently viewed, Bookmarked, Due soon, and By label.
All four explicitly span All boards, apply the existing text search to title/Notes/labels/dates,
and open the original Card workspace. Recently viewed retains the latest 20 matching active Cards;
bookmarks remain independent of last viewed time. Due soon excludes completed and undated Cards,
includes overdue Cards, and uses a seven-calendar-day exclusive upper boundary. By label groups
Cards under their saved label names; a Card can appear in more than one group.
Archived Cards keep their existing Workspace data entry point. Templates and Examples are unchanged.

## Verification

Native regressions verify scoped history round trips, cross-board and deleted-Board context,
and lossless loading of older history without the optional fields. UI checks use isolated sample
workspaces for timeline scope, empty/legacy states, and Library collections, without changing
personal workspace data. Build commands remain in the application layout guide.
