# Plenact for Windows Desktop

Plenact for Windows is a local Plenact application built with C++ and WinUI 3. On first launch, it seeds a workspace from the checked-in Model 1.0 fixture and saves the editable copy; the fixture itself remains unchanged.

## Windows technology baseline

Continue the existing **C++/WinUI 3** application, using C++/WinRT and XAML. The local workspace
is Windows-native JSON with owned attachments; canonical interchange and private synchronization
remain separate implementation work. See the [application layout](Doc/Application-Layout.md) for
current build commands and the [shared platform decision](../Doc/Lessons/Platform-Languages-and-Desktop-Architecture.md)
for ecosystem scope.

## Opens

* none listed
