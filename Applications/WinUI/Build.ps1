param(
    [ValidateSet('Debug', 'Release')]
    [string]$Configuration = 'Debug',
    [switch]$Test,
    [string]$OutputDirectory
)

$ErrorActionPreference = 'Stop'
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path $vswhere)) {
    throw 'Visual Studio Installer was not found. Install the required Visual Studio 2022 C++ tools.'
}
$msbuild = & $vswhere -latest -products '*' -version '[17.0,18.0)' `
    -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
    -find 'MSBuild\Current\Bin\MSBuild.exe' | Select-Object -First 1
if (-not $msbuild) {
    throw 'Visual Studio 2022 MSBuild with C++ tools was not found.'
}

$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$project = Join-Path $PSScriptRoot 'Plenact.vcxproj'
$buildArguments = @(
    $project, '/restore', '/p:RestorePackagesConfig=true',
    "/p:Configuration=$Configuration", '/p:Platform=x64', '/verbosity:minimal'
)
if ($OutputDirectory) {
    $outputPath = [IO.Path]::GetFullPath($OutputDirectory).TrimEnd('\') + '\'
    $buildArguments += "/p:OutDir=$outputPath"
}
& $msbuild @buildArguments
if ($LASTEXITCODE -ne 0) {
    exit $LASTEXITCODE
}

if ($Test) {
    $testProject = Join-Path $root 'Test\WinUI\DemoWorkspaceTest.vcxproj'
    & $msbuild $testProject "/p:Configuration=$Configuration" /p:Platform=x64 /verbosity:minimal
    if ($LASTEXITCODE -ne 0) {
        exit $LASTEXITCODE
    }
    $testExecutable = Join-Path $root "Test\WinUI\x64\$Configuration\DemoWorkspaceTest.exe"
    & $testExecutable (Join-Path $root 'Data\complete-workspace.json')
    if ($LASTEXITCODE -ne 0) {
        exit $LASTEXITCODE
    }
}
