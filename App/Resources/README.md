# Native resource definitions

Plenact.rc binds the application icon to its identifier in Resource.h. Both the WinUI application
and standalone launcher compile this shared resource script. The icon artwork lives in
[Assets](../Assets/README.md).

app.manifest retains the application manifest declaration supplied with the project. The
[layout guide](../../Doc/Application-Layout.md) records the organization boundary; relocating a
manifest file alone does not change which manifest settings the build embeds.
