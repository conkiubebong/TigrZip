param(
    [string]$DaoMai = "daomai.exe",
    [string]$TigrHome = "",
    [string]$VcpkgToolchain = "",
    [switch]$CliOnly,
    [string]$SevenZipDll = "",
    [string]$NativeBinDir = ""
)
$ErrorActionPreference = "Stop"
$Root = Split-Path $PSScriptRoot -Parent
$DaoMai = (Get-Command $DaoMai).Source
if (!$TigrHome) { $TigrHome = Split-Path $DaoMai -Parent }
$Out = Join-Path $Root "dist/windows-x64"
$Build = Join-Path $Root "build/windows-x64/native"
$Gen = Join-Path $Root "build/windows-x64/tigr"
New-Item -ItemType Directory -Force -Path $Out,$Build,$Gen | Out-Null
if ($NativeBinDir) {
    $native = (Resolve-Path -LiteralPath $NativeBinDir).Path
    foreach ($name in @('tigrzip_backend.dll', '7z.dll', 'libarchive.dll')) {
        if (!(Test-Path -LiteralPath "$native/$name" -PathType Leaf)) { throw "Missing native DLL $name" }
    }
    Get-ChildItem -LiteralPath $native -File -Filter '*.dll' | Copy-Item -Destination $Out -Force
} else {
    if (!$SevenZipDll) { $SevenZipDll = Join-Path $env:ProgramFiles '7-Zip/7z.dll' }
    if (!(Test-Path -LiteralPath $SevenZipDll -PathType Leaf)) {
        throw 'Pass -SevenZipDll with the path to 7z.dll from 7-Zip 26.06 x64.'
    }
    $argsCmake = @("-S",$Root,"-B",$Build,"-A","x64","-DTIGRZIP_OUTPUT_DIR=$Out")
    if ($VcpkgToolchain) { $argsCmake += "-DCMAKE_TOOLCHAIN_FILE=$VcpkgToolchain" }
    & cmake @argsCmake
    if ($LASTEXITCODE -ne 0) { throw "CMake configure failed" }
    & cmake --build $Build --config Release --parallel
    if ($LASTEXITCODE -ne 0) { throw "Native bridge build failed" }
    Copy-Item -LiteralPath (Resolve-Path -LiteralPath $SevenZipDll).Path -Destination "$Out/7z.dll" -Force
}
Copy-Item "$Root/main.tg","$Root/core/core.tg","$Root/app/gui.tg" $Gen -Force
$Utf8 = New-Object System.Text.UTF8Encoding($false)
[IO.File]::WriteAllText("$Gen/ffi.tg", (Get-Content "$Root/core/ffi.tg.in" -Raw).Replace("@LIB@", "tigrzip_backend.dll"),$Utf8)
& $DaoMai build "$Gen/main.tg" --path $TigrHome --path "$Root/modules" --target windows-x64 --release -o "$Out/tigrzip.exe"
if ($LASTEXITCODE -ne 0) { throw "Tigr CLI build failed" }
if (!$CliOnly) {
 & $DaoMai build "$Gen/gui.tg" --path $TigrHome --path "$Root/modules" --target windows-x64 --release -o "$Out/tigrzip-gui.exe"
 if ($LASTEXITCODE -ne 0) { throw "Tigr GUI build failed" }
}
Copy-Item "$Root/assets/icon.ico" $Out
Write-Output "Built $Out"
