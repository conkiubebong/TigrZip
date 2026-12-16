# SPDX-License-Identifier: MIT OR Apache-2.0
param(
    [Parameter(Mandatory)] [string]$NativeDir,
    [Parameter(Mandatory)] [string]$OutputDir,
    [ValidatePattern('^\d+\.\d+\.\d+$')] [string]$Version = '0.3.0',
    [string]$SevenZipExtractor = "$env:ProgramFiles\7-Zip\7z.exe"
)
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$native = (Resolve-Path -LiteralPath $NativeDir).Path
$extractor = (Resolve-Path -LiteralPath $SevenZipExtractor).Path
$out = (New-Item -ItemType Directory -Force -Path $OutputDir).FullName
$inputs = (New-Item -ItemType Directory -Force -Path "$root/work/ci-tools").FullName

function Get-PinnedFile([string]$Name, [string]$Sha256, [string[]]$Urls) {
    $file = Join-Path $inputs $Name
    if ((Test-Path -LiteralPath $file) -and (Get-FileHash -LiteralPath $file).Hash -eq $Sha256) {
        return $file
    }
    foreach ($url in $Urls) {
        & curl.exe --fail --silent --show-error --location --retry 2 --connect-timeout 10 --max-time 35 $url -o $file
        if ($LASTEXITCODE -eq 0 -and (Get-FileHash -LiteralPath $file).Hash -eq $Sha256) {
            return $file
        }
    }
    throw "Could not download and verify $Name"
}

$tigrZip = Get-PinnedFile 'tigr-v0.2.13-windows-x64-embeddable.zip' `
    'f983317c798e36f545e31baab1cddce7e8a530babf68672c37d85c90f28a058f' `
    'https://github.com/conkiubebong/Tigr/releases/download/v0.2.13/tigr-v0.2.13-windows-x64-embeddable.zip?download=1'
Expand-Archive -LiteralPath $tigrZip -DestinationPath "$inputs/tigr" -Force
$tigr = @(Get-ChildItem -LiteralPath "$inputs/tigr" -Recurse -File -Filter daomai.exe)
if ($tigr.Count -ne 1) { throw 'The compiler ZIP should contain one daomai.exe.' }

$moduleJson = & python -c 'import json,sys,tomllib; print(json.dumps(tomllib.load(open(sys.argv[1], "rb"))["package"]))' "$root/tigr.modules.lock"
if ($LASTEXITCODE -ne 0) { throw 'Could not read the module lockfile.' }
foreach ($module in ($moduleJson | ConvertFrom-Json)) {
    $file = Get-PinnedFile "$($module.name)-$($module.version).zip" $module.sha256 "$($module.url)?download=1"
    Expand-Archive -LiteralPath $file -DestinationPath "$root/modules/$($module.name)" -Force
}

$nsisZip = Get-PinnedFile 'nsis-3.13.zip' 'ba63dffc4410ee89193e1cb5a41989991bd77c61068da17e3156d136b7b0b3d8' @(
    'https://downloads.sourceforge.net/project/nsis/NSIS%203/3.13/nsis-3.13.zip',
    'https://master.dl.sourceforge.net/project/nsis/NSIS%203/3.13/nsis-3.13.zip?viasf=1',
    'https://netix.dl.sourceforge.net/project/nsis/NSIS%203/3.13/nsis-3.13.zip'
)
Expand-Archive -LiteralPath $nsisZip -DestinationPath "$inputs/nsis" -Force

# This upstream binary is a test oracle. The payload DLL comes from build-native.sh.
$referenceArchive = Get-PinnedFile '7z2606-x64.exe' '9b697f65ecc2d9b0152f5ee96d72dde522a7827690349d9307935dacf40f42ec' `
    'https://github.com/ip7z/7zip/releases/download/26.06/7z2606-x64.exe?download=1'
& $extractor x -y "-o$inputs/7zip-reference" $referenceArchive 7z.exe 7z.dll
if ($LASTEXITCODE -ne 0) { throw 'Could not extract the reference 7-Zip CLI.' }

& "$root/tools/build.ps1" -DaoMai $tigr[0].FullName -NativeBinDir "$native/bin"
$bin = "$root/dist/windows-x64"
$actualVersion = & "$bin/tigrzip.exe" --version
if ($LASTEXITCODE -ne 0 -or $actualVersion -ne "TigrZip $Version") { throw 'App version does not match the setup version.' }

$portable = "$out/tigrzip-v$Version-windows-x64.zip"
$setup = "$out/TigrZip-v$Version-windows-x64-Setup.exe"
& "$root/tools/package-windows.ps1" -BinDir $bin -NativeLicenses "$native/licenses" `
    -Output $portable -SevenZipReference "$inputs/7zip-reference/7z.exe"
& "$root/tools/package-windows-setup.ps1" -PortableZip $portable `
    -Sha256 (Get-FileHash -LiteralPath $portable).Hash -Version $Version `
    -Output $setup -MakeNSIS "$inputs/nsis/nsis-3.13/makensis.exe"
& "$root/tests/windows-setup.ps1" -Setup $setup -PortableZip $portable -Version $Version
