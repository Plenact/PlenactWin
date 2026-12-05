# Application window shell

MainWindow.xaml defines the desktop window layout. Its .cpp and .h files own shared window state,
navigation, rendering, editors, and event handlers. MainWindow.idl declares the WinRT window type.

[Feature implementations](../Features/README.md) currently contribute methods to the same
MainWindow class. Generated XAML and C++/WinRT files are produced by the build and are not edited
here. Preserve WinRT class identities and package-root asset URIs when moving window files.

HeaderActions.cpp owns contextual header commands, destination selection, and temporary filter
dialogs. See [Header actions](../../Doc/Header-Actions.md) for view-specific behavior.
