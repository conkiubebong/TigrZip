# SPDX-License-Identifier: MIT OR Apache-2.0
param(
    [Parameter(Mandatory)] [string]$PortableZip,
    [Parameter(Mandatory)] [ValidatePattern('^[a-fA-F0-9]{64}$')] [string]$Sha256,
    [Parameter(Mandatory)] [ValidatePattern('^\d+\.\d+\.\d+$')] [string]$Version,
    [Parameter(Mandatory)] [string]$Output,
    [string]$MakeNSIS = 'makensis.exe'
)
$ErrorActionPreference = 'Stop'
$zip = (Resolve-Path -LiteralPath $PortableZip).Path
$compiler = (Get-Command $MakeNSIS -CommandType Application).Source
$destination = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output)
if (Test-Path -LiteralPath $destination) { throw "Setup already exists: $destination" }
if ((Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash -ne $Sha256) {
    throw 'The Windows ZIP does not match its published SHA-256.'
}

$tempRoot = [IO.Path]::GetFullPath([IO.Path]::GetTempPath())
$stage = New-Item -ItemType Directory -Path (Join-Path $tempRoot "tigrzip-setup-$([guid]::NewGuid())")
try {
    Expand-Archive -LiteralPath $zip -DestinationPath $stage.FullName
    $payload = Join-Path $stage.FullName 'tigrzip-windows-x64'
    foreach ($required in @('tigrzip.exe', 'tigrzip-gui.exe', 'tigrzip_backend.dll', '7z.dll', 'icon.ico')) {
        if (!(Test-Path -LiteralPath (Join-Path $payload $required) -PathType Leaf)) {
            throw "Missing Windows payload file: $required"
        }
    }

    # Delete only installer-owned paths. Nonempty directories are retained.
    $manifest = Join-Path $stage.FullName 'uninstall-files.nsh'
    $entries = Get-ChildItem -LiteralPath $payload -Recurse -Force
    $commands = @(
        foreach ($entry in $entries) {
            if (!$entry.PSIsContainer) {
                $relative = $entry.FullName.Substring($payload.Length + 1).Replace('$', '$$')
                'Delete "$INSTDIR\{0}"' -f $relative
            }
        }
        'IfErrors tigrzip_remove_files_done'
        foreach ($dir in ($entries | Where-Object PSIsContainer | Sort-Object { $_.FullName.Length } -Descending)) {
            $relative = $dir.FullName.Substring($payload.Length + 1).Replace('$', '$$')
            'RMDir "$INSTDIR\{0}"' -f $relative
        }
        # A directory with user data may remain. Only failed file deletes
        # should stop the uninstaller from removing its registration.
        'ClearErrors'
        'tigrzip_remove_files_done:'
    )
    [IO.File]::WriteAllLines($manifest, [string[]]$commands, [Text.UTF8Encoding]::new($true))

    $installer = Join-Path $stage.FullName (Split-Path -Leaf $destination)
    & $compiler /WX /V3 "/DVERSION=$Version" "/DPAYLOAD=$payload" "/DREMOVE_FILES=$manifest" "/DOUTPUT=$installer" "$PSScriptRoot/windows/setup.nsi"
    if ($LASTEXITCODE -ne 0) { throw 'MakeNSIS failed.' }
    Copy-Item -LiteralPath $installer -Destination $destination
    Get-FileHash -LiteralPath $destination -Algorithm SHA256
} finally {
    $target = (Resolve-Path -LiteralPath $stage.FullName).Path
    if ((Split-Path -Parent $target) -ne $tempRoot.TrimEnd('\') -or (Split-Path -Leaf $target) -notlike 'tigrzip-setup-*') {
        throw 'Unexpected setup staging directory.'
    }
    Remove-Item -LiteralPath $target -Recurse -Force
}
