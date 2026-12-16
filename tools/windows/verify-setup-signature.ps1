# SPDX-License-Identifier: MIT OR Apache-2.0
param(
    [Parameter(Mandatory)] [string]$Setup
)
$ErrorActionPreference = 'Stop'
$path = (Resolve-Path -LiteralPath $Setup).Path
$signature = Get-AuthenticodeSignature -LiteralPath $path
if ($signature.Status -ne 'Valid') { throw "Windows Authenticode verification failed: $($signature.Status)." }
if (!$signature.TimeStamperCertificate) { throw 'The Authenticode signature has no timestamp.' }
$publisher = $signature.SignerCertificate.GetNameInfo([Security.Cryptography.X509Certificates.X509NameType]::SimpleName, $false)
if ($publisher -ne 'SignPath Foundation') { throw "Unexpected setup publisher: $publisher" }

$sdk = Join-Path ${env:ProgramFiles(x86)} 'Windows Kits/10/bin'
$signTool = Get-ChildItem -LiteralPath $sdk -File -Recurse -Filter signtool.exe |
    Where-Object { $_.Directory.Name -eq 'x64' -and $_.Directory.Parent.Name -match '^10\.\d+\.\d+\.\d+$' } |
    Sort-Object { [version]$_.Directory.Parent.Name } -Descending |
    Select-Object -First 1
if (!$signTool) { throw 'Could not find SignTool in the Windows SDK.' }
& $signTool.FullName verify /pa /all /v /tw $path
if ($LASTEXITCODE -ne 0) { throw 'SignTool did not verify the release signature without warnings.' }
