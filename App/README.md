# Windows application

This directory contains the native **C++/WinUI 3** desktop application, using C++/WinRT and XAML, and its build inputs. The root
keeps the App.xaml bootstrap, shared pch files, Plenact.vcxproj, and packages.config.

- [Shell](Shell/README.md): Main window layout, navigation, and code-behind.
- [Features](Features/README.md): Account, Cards, Library, and My day interfaces.
- [Workspace](Workspace/README.md): Workspace model, persistence, fixtures, and sample content.
- [Presentation](Presentation/README.md): Shared UI presentation helpers.
- [Resources](Resources/README.md) and [Assets](Assets/README.md): Resource definitions and artwork.
- [Packaging](Packaging/README.md): Standalone extraction launcher.
- [Scripts](Scripts/README.md): Build, test, and packaging entry points.
- [Legal](Legal/README.md): Upstream notices and license text.

See the [application layout guide](../Doc/Application-Layout.md) for build paths and ownership.
Restored packages, generated bindings, and build outputs are local artifacts, not maintained source.
