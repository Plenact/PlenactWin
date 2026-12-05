# Shared presentation helpers

TodaySlogan.h contains the immutable slogan catalog and date-based selection helpers used by the
Focus header. The selection is stable for a local calendar day and is covered by workspace tests.

Keep presentation helpers here when they are shared UI concerns. Persistent model operations
belong in [Workspace](../Workspace/README.md).

DailyMoods.h defines the four editable daily mood defaults, schedule selection, and preference
verification. Saved appearance replaces the legacy slogan catalog in the desktop header.
See [Daily moods](../../Doc/Daily-Moods.md) for controls and persistence boundaries.

ViewFilters.h supplies non-mutating Card predicates and recorded Activity action-prefix grouping.
Temporary criteria belong to the window session and are not persisted in the workspace.
