param(
    [string]$Cli = "$PSScriptRoot/../dist/windows-x64/tigrzip.exe",
    [string]$Gui,
    [string]$Snapshot
)
$ErrorActionPreference = "Stop"
$Cli = (Resolve-Path -LiteralPath $Cli).Path
if ($Gui) { $Gui = (Resolve-Path -LiteralPath $Gui).Path }
if ($Snapshot) { $Snapshot = [IO.Path]::GetFullPath($Snapshot) }

function Invoke-Archive([string[]]$CommandArgs) {
    & $Cli @CommandArgs
    if ($LASTEXITCODE -ne 0) { throw "tigrzip $($CommandArgs -join ' ') exited $LASTEXITCODE" }
}

function Assert-Extracted([string]$Output) {
    if (!(Test-Path -LiteralPath "$Output/source/empty" -PathType Container)) {
        throw "Empty directory is missing from $Output"
    }
    $relativePaths = @("sub/tiếng Việt.txt", "empty.txt", "bytes.bin")
    foreach ($relativePath in $relativePaths) {
        $expected = (Get-FileHash -LiteralPath "source/$relativePath").Hash
        $actual = (Get-FileHash -LiteralPath "$Output/source/$relativePath").Hash
        if ($actual -ne $expected) { throw "Content differs in $Output for $relativePath" }
    }
}

function Assert-Archive([string]$Archive, [string]$Output) {
    Invoke-Archive @("list", $Archive)
    Invoke-Archive @("test", $Archive)
    Invoke-Archive @("extract", $Archive, "-o", $Output)
    Assert-Extracted $Output
}

$tmp = New-Item -ItemType Directory -Path ([IO.Path]::Combine([IO.Path]::GetTempPath(), "tigrzip-test-" + [guid]::NewGuid()))
Push-Location $tmp.FullName
try {
    New-Item -ItemType Directory -Path "source/sub","source/empty" -Force | Out-Null
    [IO.File]::WriteAllText((Join-Path $tmp.FullName "source/sub/tiếng Việt.txt"), "UTF-8 path and content")
    $bytes = [byte[]]::new(16384)
    [Random]::new(29017).NextBytes($bytes)
    [IO.File]::WriteAllBytes((Join-Path $tmp.FullName "source/bytes.bin"), $bytes)
    New-Item -ItemType File -Path "source/empty.txt" | Out-Null
    Invoke-Archive @("--version")
    foreach ($codec in @("store", "zstd", "zpaq", "tc1")) {
        Invoke-Archive @("add", "$codec.tzip", "--codec", $codec, "--level", "7", "source")
        Assert-Archive "$codec.tzip" "restored-$codec"
    }
    foreach ($format in @("zip", "7z", "tar", "tar.gz", "tgz")) {
        Invoke-Archive @("add", "demo.$format", "source")
        Assert-Archive "demo.$format" "restored-$format"
    }
    foreach ($fixture in @("rar4-store.rar", "rar5-compressed.rar")) {
        Invoke-Archive @("test", "$PSScriptRoot/fixtures/$fixture")
        Invoke-Archive @("extract", "$PSScriptRoot/fixtures/$fixture", "-o", "$fixture-out")
    }
    if ($Gui) {
        $guiArgs = @("--ui-selftest", "demo.zip", "restored-ui")
        if ($Snapshot) { $guiArgs += $Snapshot }
        & $Gui @guiArgs
        if ($LASTEXITCODE -ne 0) { throw "Hidden UI test exited $LASTEXITCODE" }
        Assert-Extracted "restored-ui"
    }
    Write-Output "PASS: Windows archive formats and UTF-8 paths"
} finally {
    Pop-Location
    Remove-Item -LiteralPath $tmp.FullName -Recurse -Force
}
