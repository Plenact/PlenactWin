<#
.SYNOPSIS
    Build and package the application and runtime into a standalone executable.
.DESCRIPTION
    Uses the installed Visual Studio 2022 C++ tools. Build outputs are written to the
    configured output directories. Errors stop the build before success is reported.
 .PARAMETER OutputPath
    Optional standalone executable destination; defaults to Release/Plenact.exe.
.NOTES
    Creates packaging intermediates and replaces the destination executable only after
    the payload is complete. Temporary archive and staged files are cleaned up.
#>

param(
    [string]$OutputPath
)

# Terminate on script errors so packaging cannot silently continue.
$ErrorActionPreference = 'Stop'

# Application root containing the project, assets, and ignored build outputs.
$appDirectory = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
# Repository root containing App, Data, and Test.
$root = (Resolve-Path (Join-Path $appDirectory '..')).Path
# Default directory for the distributable standalone executable.
$defaultReleaseDirectory = Join-Path $root 'Release'
# Resolved destination of the packaged executable.
$output = if ([string]::IsNullOrWhiteSpace($OutputPath)) {
    Join-Path $defaultReleaseDirectory 'Plenact.exe'
} else {
    [IO.Path]::GetFullPath($OutputPath)
}

# Existing parent directory receiving the completed package.
$releaseDirectory = Split-Path -Parent $output

if (-not (Test-Path -LiteralPath $releaseDirectory -PathType Container)) {
    throw "Output directory not found: $releaseDirectory"
}

# Executable filename used to name the staged and backup copies.
$outputName = [IO.Path]::GetFileName($output)
# Temporary executable completed before the destination is replaced.
$stagedOutput = Join-Path $releaseDirectory ".$outputName.tmp"
# Temporary backup used for atomic replacement of an existing executable.
$backupOutput = Join-Path $releaseDirectory ".$outputName.bak"

# Ignored Release build directory holding packaging intermediates.
$work = Join-Path $appDirectory 'x64\Release'
# Application output directory embedded into the standalone package.
$payload = Join-Path $work 'StandalonePayload'
# Build output directory for the extraction launcher.
$launcherOutput = Join-Path $work 'StandaloneBuilder'
# Intermediate ZIP containing application files and runtime dependencies.
$archivePath = Join-Path $work 'standalone-payload.zip'

# Visual Studio Installer discovery utility.
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'

if (-not (Test-Path -LiteralPath $vswhere)) {
    throw 'Visual Studio Installer was not found. Install the required Visual Studio 2022 C++ tools.'
}

# Selected Visual Studio 2022 installation directory.
$vsPath = & $vswhere -latest -products '*' -version '[17.0,18.0)' `
    -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath

if (-not $vsPath) {
    throw 'Visual Studio 2022 with C++ tools was not found.'
}

# MSBuild executable from the selected Visual Studio 2022 installation.
$msbuild = Join-Path $vsPath 'MSBuild\Current\Bin\MSBuild.exe'
# Directory containing the installed MSVC runtime versions.
$redistRoot = Join-Path $vsPath 'VC\Redist\MSVC'
# Newest installed x64 VC143 runtime directory.
$redist = Get-ChildItem -LiteralPath $redistRoot -Directory |
    Where-Object { $_.Name -match '^\d+(\.\d+){1,3}$' } |
    Sort-Object { [version]$_.Name } -Descending |
    ForEach-Object { Join-Path $_.FullName 'x64\Microsoft.VC143.CRT' } |
    Where-Object { Test-Path -LiteralPath $_ } |
    Select-Object -First 1

if (-not $redist) {
    throw 'The x64 Microsoft Visual C++ redistributable files were not found.'
}


Write-Host 'Building the Release application...'
& (Join-Path $PSScriptRoot 'Build.ps1') -Configuration Release -OutputDirectory $payload

if ($LASTEXITCODE -ne 0) {
    throw "Application build failed with exit code $LASTEXITCODE."
}


Write-Host 'Building the standalone launcher...'
& $msbuild (Join-Path $appDirectory 'Packaging\StandaloneLauncher.vcxproj') `
    /p:Configuration=Release /p:Platform=x64 "/p:OutDir=$launcherOutput\" /verbosity:minimal

if ($LASTEXITCODE -ne 0) {
    throw "Launcher build failed with exit code $LASTEXITCODE."
}


Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem

Write-Host 'Packaging the application and runtime into one executable...'

try {
    # ZIP archive disposed after all required files have been added.
    $archive = [IO.Compression.ZipFile]::Open($archivePath, [IO.Compression.ZipArchiveMode]::Create)

    try {
        # Case-insensitive set preventing duplicate archive entry names.
        $entries = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
        # Application payload files considered for distribution.
        $files = Get-ChildItem -LiteralPath $payload -File -Recurse

        foreach ($file in $files) {
            if ($file.Extension -in '.pdb', '.exp', '.lib', '.ilk') {
                continue
            }

            # Archive-relative path normalized to forward slashes.
            $entryName = $file.FullName.Substring($payload.Length).TrimStart('\').Replace('\', '/')

            if (-not $entries.Add($entryName)) {
                throw "Duplicate standalone payload entry: $entryName."
            }

            [IO.Compression.ZipFileExtensions]::CreateEntryFromFile(
                $archive, $file.FullName, $entryName, [IO.Compression.CompressionLevel]::Optimal) | Out-Null
        }

        foreach ($file in Get-ChildItem -LiteralPath $redist -Filter '*.dll' -File) {
            if ($entries.Add($file.Name)) {
                [IO.Compression.ZipFileExtensions]::CreateEntryFromFile(
                    $archive, $file.FullName, $file.Name, [IO.Compression.CompressionLevel]::Optimal) | Out-Null
            }

        }

        foreach ($required in 'Plenact.exe', 'demo-data/complete-workspace.json',
                 'demo-data/media/plenact-sample-lake-v1.png', 'demo-data/media/plenact-sample-studio-v1.png',
                 'demo-data/media/plenact-sample-path-v1.png', 'demo-data/media/plenact-sample-creative-v1.md',
                 'demo-data/media/plenact-sample-project-v1.md', 'demo-data/media/plenact-sample-learning-v1.md',
                 'Microsoft.ui.xaml.dll', 'msvcp140.dll', 'vcruntime140.dll', 'vcruntime140_1.dll') {
            if (-not $entries.Contains($required)) {
                throw "The standalone payload is missing $required."
            }

        }

    } finally {
        $archive.Dispose()
    }


    Copy-Item -LiteralPath (Join-Path $launcherOutput 'StandaloneLauncher.exe') `
        -Destination $stagedOutput -Force
    # Staged executable opened for appending the payload and trailer.
    $stream = [IO.File]::Open($stagedOutput, [IO.FileMode]::Append, [IO.FileAccess]::Write)

    try {
        # Read stream for the completed payload archive.
        $zip = [IO.File]::OpenRead($archivePath)

        try {
            $zip.CopyTo($stream)
            # Binary trailer writer recording archive length and the launcher signature.
            $writer = [IO.BinaryWriter]::new($stream)
            $writer.Write([uint64]$zip.Length)
            $writer.Write([Text.Encoding]::ASCII.GetBytes('PLENZIP1'))
            $writer.Flush()
        } finally {
            $zip.Dispose()
        }

    } finally {
        $stream.Dispose()
    }

    if (Test-Path -LiteralPath $backupOutput) {
        throw "Cannot replace the executable because $backupOutput already exists."
    }

    if (Test-Path -LiteralPath $output) {
        [IO.File]::Replace($stagedOutput, $output, $backupOutput)
        Remove-Item -LiteralPath $backupOutput -Force
    } else {
        [IO.File]::Move($stagedOutput, $output)
    }

    Write-Host "Release build complete: $output"
} finally {
    if (Test-Path -LiteralPath $archivePath) {
        Remove-Item -LiteralPath $archivePath -Force
    }

    if (Test-Path -LiteralPath $stagedOutput) {
        Remove-Item -LiteralPath $stagedOutput -Force
    }

}
