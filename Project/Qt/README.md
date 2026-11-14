# Qt Creator

Open the repository-root `CMakeLists.txt` in Qt Creator. That is the project definition; no separate
`.pro` file or checked-in `.user` settings are needed

Select the preset-generated **PlenactWin: Windows x64 - MSVC 2022** kit and configure the project,
then use its Debug build configuration. This uses the shared `windows-msvc2022` preset and the Qt
kit located by `QT_ROOT`. Alternatively, a registered Desktop Qt 6.8.3 MSVC 2022 64-bit kit can
configure a separate build directory under `build/`

Select `Plenact` as the run target. Run with Ctrl+R; start debugging with F5. For C++ debugging,
install the x64 Debugging Tools for Windows (CDB) and select that debugger in the kit. The Qt
Creator 20.0.2 standalone installer also offers **CDB Debugger Support** and **Debugging Tools for
Windows**; both were selected for this workspace's initial setup. The VS Code debugger is separate
and does not supply CDB to Qt Creator

See the root [README](../../README.md) for tool installation, the `QT_ROOT` environment variable,
shared presets, tests, and first-version scope