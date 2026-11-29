<#
.SYNOPSIS
    Build the WinUI application and optionally run workspace regression tests.
.DESCRIPTION
    Uses the installed Visual Studio 2022 C++ tools. Build outputs are written to the
    configured output directories. Errors stop the build before success is reported.
 .PARAMETER Configuration
    Build configuration passed to the application and regression projects.
 .PARAMETER Test
    Run the workspace regression executable after building the application.
 .PARAMETER OutputDirectory
    Optional application build output directory; leaves the project default when omitted.
#>

param(
    [ValidateSet('Debug', 'Release')]
    [string]$Configuration = 'Debug',
    [switch]$Test,
    [string]$OutputDirectory
)

# Terminate on script errors so packaging cannot silently continue.
$ErrorActionPreference = 'Stop'
# Visual Studio Installer discovery utility.
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'

if (-not (Test-Path $vswhere)) {
    throw 'Visual Studio Installer was not found. Install the required Visual Studio 2022 C++ tools.'
}

# MSBuild executable from the selected Visual Studio 2022 installation.
$msbuild = & $vswhere -latest -products '*' -version '[17.0,18.0)' `
    -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
    -find 'MSBuild\Current\Bin\MSBuild.exe' | Select-Object -First 1

if (-not $msbuild) {
    throw 'Visual Studio 2022 MSBuild with C++ tools was not found.'
}


# Application root containing the project, assets, and ignored build outputs.
$appDirectory = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
# Repository root containing App, Data, and Test.
$root = (Resolve-Path (Join-Path $appDirectory '..')).Path
# WinUI application project to build.
$project = Join-Path $appDirectory 'Plenact.vcxproj'
# MSBuild arguments, including package restore and x64 configuration.
$buildArguments = @(
    $project, '/restore', '/p:RestorePackagesConfig=true',
    "/p:Configuration=$Configuration", '/p:Platform=x64', '/verbosity:minimal'
)

if ($OutputDirectory) {
    # Absolute output directory with the trailing separator required by MSBuild.
    $outputPath = [IO.Path]::GetFullPath($OutputDirectory).TrimEnd('\') + '\'
    # MSBuild arguments, including package restore and x64 configuration.
    $buildArguments += "/p:OutDir=$outputPath"
}

& $msbuild @buildArguments

if ($LASTEXITCODE -ne 0) {
    exit $LASTEXITCODE
}


if ($Test) {
    # Native workspace regression project.
    $testProject = Join-Path $root 'Test\WinUI\DemoWorkspaceTest.vcxproj'
    & $msbuild $testProject "/p:Configuration=$Configuration" /p:Platform=x64 /verbosity:minimal

    if ($LASTEXITCODE -ne 0) {
        exit $LASTEXITCODE
    }

    # Built regression runner for the selected configuration.
    $testExecutable = Join-Path $root "Test\WinUI\x64\$Configuration\DemoWorkspaceTest.exe"
    & $testExecutable (Join-Path $root 'Data\complete-workspace.json')

    if ($LASTEXITCODE -ne 0) {
        exit $LASTEXITCODE
    }

}
