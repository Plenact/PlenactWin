# Application layout

The Windows baseline is **C++/WinUI 3**, using C++/WinRT and XAML.
The App directory groups maintained files by responsibility. Its root keeps the WinUI
application bootstrap, shared precompiled header, NuGet configuration, main project, and directory README.

| Folder | Responsibility |
| --- | --- |
| `Shell/` | Main window XAML, code-behind, declaration, and WinRT interface definition. |
| `Features/Account/` | Local account/profile and settings interface. |
| `Features/Cards/` | Editable Card workspace and read-only previews. |
| `Features/Library/` | Workspace-wide content, templates, and examples. |
| `Features/MyDay/` | Daily direction, priorities, panel interactions, and desktop navigation routes. |
| `Workspace/` | Workspace model, local persistence, fixture decoding, and sample content. |
| `Presentation/` | Shared presentation helpers such as the date-based slogan catalog. |
| `Packaging/` | Self-extracting standalone launcher and its project. |
| `Resources/` | Executable icon resource script, identifiers, and application manifest file. |
| `Assets/` | Existing packaged application artwork. |
| `Scripts/` | Application/test builds and standalone packaging commands. |
| `Legal/` | Preserved upstream attribution and license text. |

This organization preserves filenames, WinRT class identities, and application behavior. Feature
source files still implement methods on MainWindow; folder separation does not introduce new
classes or change ownership. The standalone launcher shares icon resources with the application.
The manifest file retains its existing content; this move does not introduce new manifest settings.

Run commands from the repository root:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\App\Scripts\Build.ps1 -Test
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\App\Scripts\BuildStandalone.ps1
```

The main project stays at App/Plenact.vcxproj. Debug outputs remain under
App/x64/Debug/Plenact, and packaging intermediates remain under App/x64/Release. The default
standalone distributable remains Release/Plenact.exe. For verification, pass `-OutputPath` to
BuildStandalone.ps1 to create a separate executable without replacing the tracked release.

Both the repository VS Code workspace and the parent Plenact.code-workspace call the relocated
build script. XAML uses a package-root image URI so moving MainWindow into Shell does not change
logo resolution. Project include directories expose the shared bootstrap, Shell, Workspace,
Presentation, and Resources headers to authored and generated C++.

Generated bindings, restored packages, and build outputs keep their existing ignored locations.
Do not move generated files to imitate this tree or stage them with the maintained source moves.
The readability tool includes new source paths and skips removed tracked paths before staging.

## Directory documentation

Every maintained directory includes README.md describing its purpose, key contents, and
relationships to nearby components. Add or update the guide when creating or moving a directory.
Generated code, restored dependencies, build outputs, caches, and Git internals are excluded.
Existing specialized READMEs remain the source of detail; directory overviews link to them.
