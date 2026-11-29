# Shared presentation helpers

TodaySlogan.h contains the immutable slogan catalog and date-based selection helpers used by the
Focus header. The selection is stable for a local calendar day and is covered by workspace tests.

Keep presentation helpers here when they are shared UI concerns. Persistent model operations
belong in [Workspace](../Workspace/README.md).
