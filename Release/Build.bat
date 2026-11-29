@echo off

:: Build.bat - Run standalone packaging and retain its output in BuildReport.txt.
:: Displays build errors and pauses so the report remains available to the user.

setlocal
:: Path of the build report beside this launcher script.
set "report=%~dp0BuildReport.txt"
> "%report%" echo Release build started: %date% %time%
if errorlevel 1 (
    echo Could not write the build report: "%report%"
    pause
    exit /b 1
)

echo Building Plenact. Output will appear below when the build finishes...
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0..\App\Scripts\BuildStandalone.ps1" >> "%report%" 2>&1
if errorlevel 1 (
    echo.
    >> "%report%" echo Release build failed.
    type "%report%"
    echo.
    echo Release build failed. Report: "%report%"
    pause
    exit /b 1
)

>> "%report%" echo.
>> "%report%" echo Build finished successfully.
if errorlevel 1 (
    echo Could not finish writing the build report: "%report%"
    pause
    exit /b 1
)

type "%report%"
if errorlevel 1 (
    echo Could not read the build report: "%report%"
    pause
    exit /b 1
)

echo.
echo Build report: "%report%"
pause
