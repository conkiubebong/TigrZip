# SPDX-License-Identifier: MIT OR Apache-2.0
param(
    [Parameter(Mandatory)] [string]$Setup
)
$ErrorActionPreference = 'Stop'
if (!$env:GH_TOKEN -or $env:GITHUB_REPOSITORY -ne 'conkiubebong/TigrZip' -or $env:GITHUB_REF -ne 'refs/heads/main') {
    throw 'Publish from the TigrZip main workflow with a release token.'
}
$path = (Resolve-Path -LiteralPath $Setup).Path
$name = 'TigrZip-v0.3.0-windows-x64-Setup.exe'
$shaName = "$name.sha256"
if ((Split-Path -Leaf $path) -ne $name -or (Get-Item -LiteralPath $path).VersionInfo.ProductVersion -ne '0.3.0') {
    throw 'The setup name or version does not match v0.3.0.'
}
& "$PSScriptRoot/verify-setup-signature.ps1" -Setup $path

$api = 'https://api.github.com/repos/conkiubebong/TigrZip'
$headers = @{
    Authorization = "Bearer $env:GH_TOKEN"
    Accept = 'application/vnd.github+json'
    'X-GitHub-Api-Version' = '2026-03-10'
}
$tag = Invoke-RestMethod -Uri "$api/git/ref/tags/v0.3.0" -Headers $headers
if ($tag.object.sha -ne 'e826c6812760faf4d15bc3f4eda8c715ef040ed0') { throw 'Unexpected v0.3.0 release tag.' }
$release = Invoke-RestMethod -Uri "$api/releases/tags/v0.3.0" -Headers $headers
if ($release.draft -or $release.immutable) { throw 'Expected a published, editable v0.3.0 release.' }
$upload = $release.upload_url.Split('{')[0]
if ($upload -ne "https://uploads.github.com/repos/conkiubebong/TigrZip/releases/$($release.id)/assets") {
    throw 'Unexpected GitHub upload endpoint.'
}

function Set-AssetName($Asset, [string]$Name) {
    $payload = @{ name = $Name } | ConvertTo-Json -Compress
    Invoke-RestMethod -Method Patch -Uri "$api/releases/assets/$($Asset.id)" -Headers $headers -ContentType 'application/json' -Body $payload | Out-Null
}

function Assert-PublicAsset([string]$LocalFile) {
    $filename = Split-Path -Leaf $LocalFile
    $expected = (Get-FileHash -LiteralPath $LocalFile).Hash
    $publicUrl = "https://github.com/conkiubebong/TigrZip/releases/download/v0.3.0/$filename"
    $uri = $publicUrl + "?verify=$env:GITHUB_RUN_ID-$env:GITHUB_RUN_ATTEMPT"
    $response = Invoke-WebRequest -Uri $uri -TimeoutSec 30 -MaximumRetryCount 2 -RetryIntervalSec 2
    $download = $response.RawContentStream.ToArray()
    if ([Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($download)) -ne $expected) {
        throw "Public download did not match $filename."
    }
    Write-Output "Verified public SHA-256 for $filename"
}

$sha256 = (Get-FileHash -LiteralPath $path).Hash.ToLowerInvariant()
$manifest = "$path.sha256"
[IO.File]::WriteAllText($manifest, "$sha256  $name" + [char]10, [Text.Encoding]::ASCII)
$local = @{ $name = $path; $shaName = $manifest }
$oldDigests = @{
    $name = 'sha256:41f968076dd53da622396d207916bccf1c21e0a71a2bf30e208587313901d786'
    $shaName = 'sha256:93218da9622e249d3e0c0c9e38b1e67ec0ae8cd11b8a86dd511783098d4ca7f4'
}
$old = @{}
$isPublished = $true
foreach ($filename in @($name, $shaName)) {
    $asset = @($release.assets | Where-Object name -eq $filename)
    if ($asset.Count -ne 1) { throw "Expected one existing release asset named $filename." }
    $old[$filename] = $asset[0]
    $localDigest = (Get-FileHash -LiteralPath $local[$filename]).Hash.ToLowerInvariant()
    if ($asset[0].digest -ne "sha256:$localDigest") { $isPublished = $false }
}
if (!$isPublished) {
    foreach ($filename in @($name, $shaName)) {
        if ($old[$filename].digest -ne $oldDigests[$filename]) { throw "A different release asset already occupies $filename." }
    }
    $suffix = "$env:GITHUB_RUN_ID-$env:GITHUB_RUN_ATTEMPT"
    $staged = @{}
    $moved = @()
    $promoted = @()
    try {
        foreach ($filename in @($name, $shaName)) {
            $tempName = "$filename.signing-$suffix"
            $uri = $upload + '?name=' + [Uri]::EscapeDataString($tempName)
            $asset = Invoke-RestMethod -Method Post -Uri $uri -Headers $headers -ContentType 'application/octet-stream' -InFile $local[$filename]
            $staged[$filename] = $asset
            $digest = (Get-FileHash -LiteralPath $local[$filename]).Hash.ToLowerInvariant()
            if ($asset.state -ne 'uploaded' -or $asset.digest -ne "sha256:$digest") {
                throw "GitHub did not verify the staged $filename."
            }
        }
        foreach ($filename in @($name, $shaName)) {
            $moved += $filename
            Set-AssetName $old[$filename] "$filename.previous-$suffix"
        }
        foreach ($filename in @($name, $shaName)) {
            $promoted += $filename
            Set-AssetName $staged[$filename] $filename
        }
        Assert-PublicAsset $path
        Assert-PublicAsset $manifest
    } catch {
        $failure = $_
        foreach ($filename in $promoted) {
            try { Set-AssetName $staged[$filename] $staged[$filename].name }
            catch { Write-Warning "Could not roll back the signed name for $filename." }
        }
        foreach ($filename in $moved) {
            try { Set-AssetName $old[$filename] $filename }
            catch { Write-Warning "Could not restore the previous name for $filename." }
        }
        throw $failure
    }
    foreach ($filename in @($name, $shaName)) {
        Invoke-RestMethod -Method Delete -Uri "$api/releases/assets/$($old[$filename].id)" -Headers $headers | Out-Null
    }
} else {
    Assert-PublicAsset $path
    Assert-PublicAsset $manifest
}

$line = 'The Windows Setup executable is signed by **SignPath Foundation**. GitHub Actions verifies Authenticode, the timestamp, and the public SHA-256 before completing the release update.'
if (!$release.body.Contains($line)) {
    $blank = [Environment]::NewLine + [Environment]::NewLine
    $heading = '## Windows x64 Setup' + $blank + $line
    $body = $release.body -replace '(?m)^## Windows x64 Setup\r?$', $heading
    if ($body -eq $release.body) { $body = $heading + $blank + $release.body }
    $payload = @{ body = $body } | ConvertTo-Json
    Invoke-RestMethod -Method Patch -Uri "$api/releases/$($release.id)" -Headers $headers -Body $payload -ContentType 'application/json' | Out-Null
}
