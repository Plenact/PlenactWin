# Regression tests

[WinUI](WinUI/README.md) contains the native workspace regression executable and its MSBuild
project. It exercises the data/model operations used by the WinUI desktop application.

The separate [Tools](../Tools/README.md) directory includes Python tests for readability tooling.
Tests should use fixtures and isolated temporary data rather than the user's normal workspace.
