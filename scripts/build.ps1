param(
    [string]$DaoMai = "daomai.exe",
    [string]$TigrHome = "",
    [string]$VcpkgToolchain = "",
    [switch]$CliOnly
)
$ErrorActionPreference = "Stop"
$Root = Split-Path $PSScriptRoot -Parent
$DaoMai = (Get-Command $DaoMai).Source
if (!$TigrHome) { $TigrHome = Split-Path $DaoMai -Parent }
$Out = Join-Path $Root "dist/windows-x64"
$Build = Join-Path $Root "build/windows-x64/native"
$Gen = Join-Path $Root "build/windows-x64/tigr"
New-Item -ItemType Directory -Force -Path $Out,$Build,$Gen | Out-Null
$argsCmake = @("-S",$Root,"-B",$Build,"-A","x64","-DTIGRZIP_OUTPUT_DIR=$Out")
if ($VcpkgToolchain) { $argsCmake += "-DCMAKE_TOOLCHAIN_FILE=$VcpkgToolchain" }
& cmake @argsCmake
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed" }
& cmake --build $Build --config Release --parallel
if ($LASTEXITCODE -ne 0) { throw "Native bridge build failed" }
Copy-Item "$Root/src/main.tg","$Root/src/core.tg","$Root/src/gui.tg" $Gen -Force
$Utf8 = New-Object System.Text.UTF8Encoding($false)
[IO.File]::WriteAllText("$Gen/ffi.tg", (Get-Content "$Root/src/ffi.tg.in" -Raw).Replace("@LIB@", "tigrzip_backend.dll"),$Utf8)
$tcl = "tcl86t.dll"; $tk = "tk86t.dll"
if ($env:TIGRZIP_TCL) { $tcl=$env:TIGRZIP_TCL }
if ($env:TIGRZIP_TK) { $tk=$env:TIGRZIP_TK }
[IO.File]::WriteAllText("$Gen/tkffi.tg", (Get-Content "$Root/src/tkffi.tg.in" -Raw).Replace("@TCL@",$tcl).Replace("@TK@",$tk),$Utf8)
& $DaoMai build "$Gen/main.tg" --path $TigrHome --target windows-x64 --release -o "$Out/tigrzip.exe"
if ($LASTEXITCODE -ne 0) { throw "Tigr CLI build failed" }
if (!$CliOnly) {
 & $DaoMai build "$Gen/gui.tg" --path $TigrHome --target windows-x64 --release -o "$Out/tigrzip-gui.exe"
 if ($LASTEXITCODE -ne 0) { throw "Tigr GUI build failed" }
}
Copy-Item "$Root/assets/icon.ico" $Out
Write-Output "Built $Out"
