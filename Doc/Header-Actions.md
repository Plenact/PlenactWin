# Contextual header actions

The upper-right header keeps Search and Notifications in their usual places and adds contextual
icon buttons to their left. Icons have tooltips and accessible names, transparent resting surfaces,
and foreground colors that follow the current daily mood.

| Surface | Actions |
| --- | --- |
| Today / Planning Day / My day | Add Card to today's weekday List; raise My day; Account & Settings gear |
| Planning Week | Add Card with a destination List; bring today's weekday column into view |
| Planning Boards and custom views | Add Card with a destination List; filter Cards |
| Planning Activity | Filter scope/change type; return to latest matching change |
| Library My content | Create Card, List, or Board; filter content and collections |
| Library Templates | Create an empty reusable List template; filter template titles or Card text |
| Library Examples | Select an example to preview and copy, or create a personal template; filter examples |
| Library Workspace data | Create Card, List, or Board; Filter opens My content discovery |

Card capture from Library permits any Board/List destination without changing the selected Board.
Planning capture uses the selected Board. Boards without Lists require a List before capture.
Existing title prompts, stable model IDs, save transactions, and Activity recording remain in use.
Built-in examples stay read-only; their existing preview asks for a destination before copying.

Board filters include title/Notes text, label, manual member, due-date range, and completion.
They apply to Boards and custom Kanban views, are shared across those views on the same Board,
and reset on a Board change. Day and Week remain unfiltered. Filtered column counts show
matching / total Cards; empty matches have an explicit message. Clear filters restores the full
Board. Card drag-and-drop is disabled while narrowing is active, avoiding ambiguous insertion
among hidden Cards. Stable Card IDs and original indexes are retained for opening and menu moves.

Library has independent Card criteria, a Board scope, and the existing content/collection selector.
Card-level criteria narrow mixed content to Cards; Boards/Lists remain available when only Board
scope is used. Templates and examples have a separate catalog query. Activity filtering groups
recorded English action prefixes; legacy/unrecognized descriptions are Other changes. History is
not rewritten. The existing scope selector and header filter stay consistent.

Filters are session-only and do not change or export model data. Apply changes results, Cancel
keeps the current criteria, and Clear filters restores defaults for the current surface. A small
blue dot and accessible active-state text identify narrowed results.

Verification includes native predicate checks for combined criteria, dates, completion, and Activity
action prefixes, plus interactive header/navigation checks in a separate sample workspace.
