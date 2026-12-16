param(
    [Parameter(Mandatory)] [string]$BinDir,
    [Parameter(Mandatory)] [string]$NativeLicenses,
    [Parameter(Mandatory)] [string]$Output,
    [string]$SevenZipReference
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$bin = (Resolve-Path -LiteralPath $BinDir).Path
$nativeNotices = (Resolve-Path -LiteralPath $NativeLicenses).Path
$destination = [IO.Path]::GetFullPath($Output)
if (Test-Path -LiteralPath $destination) { throw "Package already exists: $destination" }
if (!(Test-Path -LiteralPath "$bin/7z.dll" -PathType Leaf)) { throw "Missing 7-Zip companion" }
if ($SevenZipReference) { $SevenZipReference = (Resolve-Path -LiteralPath $SevenZipReference).Path }

$tmp = New-Item -ItemType Directory -Path ([IO.Path]::Combine([IO.Path]::GetTempPath(), "tigrzip-release-" + [guid]::NewGuid()))
try {
    $stage = Join-Path $tmp.FullName "tigrzip-windows-x64"
    $licenses = Join-Path $stage "licenses"
    New-Item -ItemType Directory -Path $licenses -Force | Out-Null
    foreach ($name in @("tigrzip.exe", "tigrzip-gui.exe", "tigrzip_backend.dll")) {
        Copy-Item -LiteralPath (Join-Path $bin $name) -Destination $stage
    }
    # BinDir contains the dependency DLLs selected for this release.
    Get-ChildItem -LiteralPath $bin -File -Filter "*.dll" |
        Where-Object Name -ne "tigrzip_backend.dll" |
        Copy-Item -Destination $stage
    Copy-Item "$root/THIRD_PARTY_NOTICES","$root/assets/icon.ico" -Destination $stage
    Copy-Item "$root/docs/QUICKSTART.md" "$stage/README.md"
    Copy-Item "$root/LICENSE-MIT","$root/LICENSE-APACHE" -Destination $licenses
    Copy-Item "$root/vendor/zpaq/COPYING" "$licenses/libzpaq.txt"
    Copy-Item -LiteralPath $nativeNotices -Destination "$licenses/native" -Recurse
    foreach ($module in @("tigr_daomaiui", "tigr_dialog", "tigr_win32")) {
        $moduleLicenses = Join-Path $licenses $module
        New-Item -ItemType Directory -Path $moduleLicenses | Out-Null
        $files = @(Get-ChildItem "$root/modules/$module" -File -Filter "LICENSE*")
        if (!$files) { throw "Missing license for $module" }
        $files | Copy-Item -Destination $moduleLicenses
    }

    $zip = Join-Path $tmp.FullName "release.zip"
    Compress-Archive -LiteralPath $stage -DestinationPath $zip
    $check = Join-Path $tmp.FullName "clean test tiếng Việt"
    Expand-Archive -LiteralPath $zip -DestinationPath $check
    $check = Join-Path $check "tigrzip-windows-x64"
    & "$root/tests/windows-smoke.ps1" -Cli "$check/tigrzip.exe" -Gui "$check/tigrzip-gui.exe"
    $advanced = @("$root/tests/advanced.py", "$check/tigrzip.exe")
    if ($SevenZipReference) { $advanced += @('--reference', $SevenZipReference) }
    & python @advanced
    if ($LASTEXITCODE -ne 0) { throw "Advanced archive checks failed" }
    Copy-Item -LiteralPath $zip -Destination $destination
} finally {
    Remove-Item -LiteralPath $tmp.FullName -Recurse -Force
}
