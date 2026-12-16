# SPDX-License-Identifier: MIT OR Apache-2.0
param(
    [Parameter(Mandatory)] [string]$Setup,
    [Parameter(Mandatory)] [string]$PortableZip,
    [Parameter(Mandatory)] [string]$Version
)
$ErrorActionPreference = 'Stop'
$Setup = (Resolve-Path -LiteralPath $Setup).Path
$PortableZip = (Resolve-Path -LiteralPath $PortableZip).Path
$key = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\TigrZip'
$group = Join-Path ([Environment]::GetFolderPath('Programs')) 'TigrZip'

if ((Test-Path -LiteralPath $key) -or (Test-Path -LiteralPath $group)) {
    throw 'A TigrZip installation or Start menu group exists. Run this test with a clean Windows account.'
}

Add-Type @'
using System;
using System.Runtime.InteropServices;
using System.Runtime.InteropServices.ComTypes;
using System.Text;

public static class TigrZipSetupWindow {
    [ComImport, InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    [Guid("000214F9-0000-0000-C000-000000000046")]
    private interface IShellLinkW {
        void GetPath([Out, MarshalAs(UnmanagedType.LPWStr)] StringBuilder file, int size, IntPtr data, uint flags);
        void GetIDList(out IntPtr list);
        void SetIDList(IntPtr list);
        void GetDescription([Out, MarshalAs(UnmanagedType.LPWStr)] StringBuilder text, int size);
        void SetDescription([MarshalAs(UnmanagedType.LPWStr)] string text);
        void GetWorkingDirectory([Out, MarshalAs(UnmanagedType.LPWStr)] StringBuilder directory, int size);
    }

    private delegate bool EnumProc(IntPtr window, IntPtr state);

    [DllImport("user32.dll")]
    private static extern bool EnumWindows(EnumProc callback, IntPtr state);
    [DllImport("user32.dll")]
    private static extern uint GetWindowThreadProcessId(IntPtr window, out uint process);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    private static extern int GetWindowText(IntPtr window, StringBuilder text, int size);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    public static extern bool PostMessage(IntPtr window, uint message, IntPtr wParam, IntPtr lParam);

    public static string[] ReadShortcut(string path) {
        var clsid = new Guid("00021401-0000-0000-C000-000000000046");
        object link = Activator.CreateInstance(Type.GetTypeFromCLSID(clsid));
        try {
            ((IPersistFile)link).Load(path, 0);
            var shell = (IShellLinkW)link;
            var target = new StringBuilder(32768);
            var directory = new StringBuilder(32768);
            shell.GetPath(target, target.Capacity, IntPtr.Zero, 0);
            shell.GetWorkingDirectory(directory, directory.Capacity);
            return new[] { target.ToString(), directory.ToString() };
        } finally {
            Marshal.ReleaseComObject(link);
        }
    }

    public static IntPtr Find(int pid) {
        IntPtr found = IntPtr.Zero;
        EnumWindows((window, state) => {
            GetWindowThreadProcessId(window, out uint owner);
            if (owner != pid) return true;
            var title = new StringBuilder(128);
            GetWindowText(window, title, title.Capacity);
            if (title.ToString() != "TigrZip - Archive Manager") return true;
            found = window;
            return false;
        }, IntPtr.Zero);
        return found;
    }
}
'@

function Invoke-SilentProcess([string]$Executable, [string]$Arguments) {
    $process = Start-Process -FilePath $Executable -ArgumentList $Arguments -PassThru -WindowStyle Hidden
    if (!$process.WaitForExit(30000)) {
        Stop-Process -InputObject $process -ErrorAction SilentlyContinue
        throw "$Executable did not exit within 30 seconds."
    }
    if ($process.ExitCode -ne 0) { throw "$Executable exited with code $($process.ExitCode)." }
}

function Assert-GuiOpens([string]$Executable, [string]$Directory) {
    $process = Start-Process -FilePath $Executable -WorkingDirectory $Directory -PassThru -WindowStyle Hidden
    $window = [IntPtr]::Zero
    try {
        $deadline = [Diagnostics.Stopwatch]::StartNew()
        while (!$process.HasExited -and $deadline.ElapsedMilliseconds -lt 10000) {
            $window = [TigrZipSetupWindow]::Find($process.Id)
            if ($window -ne [IntPtr]::Zero) { break }
            Start-Sleep -Milliseconds 100
        }
        if ($window -eq [IntPtr]::Zero) { throw 'The installed GUI did not create its archive manager window.' }
        [void][TigrZipSetupWindow]::PostMessage($window, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
        if (!$process.WaitForExit(5000) -or $process.ExitCode -ne 0) {
            throw 'The installed GUI did not close cleanly.'
        }
    } finally {
        if (!$process.HasExited) { Stop-Process -InputObject $process -ErrorAction SilentlyContinue }
    }
}

$tempRoot = [IO.Path]::GetFullPath([IO.Path]::GetTempPath())
$stage = New-Item -ItemType Directory -Path (Join-Path $tempRoot "tigrzip-setup-test-$([guid]::NewGuid())")
$install = Join-Path $stage.FullName 'Cài đặt thử'
$uninstaller = Join-Path $install 'Uninstall.exe'
$ownsInstallation = $false
$testPassed = $false
try {
    # NSIS requires an unquoted, absolute /D value as the last argument.
    Invoke-SilentProcess $Setup "/S /D=$install"
    $ownsInstallation = $true
    $info = Get-ItemProperty -LiteralPath $key
    if ($info.DisplayVersion -ne $Version -or $info.InstallLocation -ne $install) {
        throw 'Windows uninstall registration does not match the test installation.'
    }

    $expected = Join-Path $stage.FullName 'portable'
    Expand-Archive -LiteralPath $PortableZip -DestinationPath $expected
    $expected = Join-Path $expected 'tigrzip-windows-x64'
    $files = @(Get-ChildItem -LiteralPath $expected -File -Recurse -Force)
    foreach ($file in $files) {
        $relative = $file.FullName.Substring($expected.Length + 1)
        $actual = Get-FileHash -LiteralPath (Join-Path $install $relative)
        if ($actual.Hash -ne (Get-FileHash -LiteralPath $file.FullName).Hash) {
            throw "Installed file differs from the portable release: $relative"
        }
    }

    $shortcutFile = Join-Path $group 'TigrZip.lnk'
    if (!(Test-Path -LiteralPath $shortcutFile -PathType Leaf)) { throw 'Start menu shortcut is missing.' }
    $gui, $workingDirectory = [TigrZipSetupWindow]::ReadShortcut($shortcutFile)
    if ($gui -ne (Join-Path $install 'tigrzip-gui.exe') -or $workingDirectory -ne $install) {
        throw "Start menu shortcut has target '$gui' and working directory '$workingDirectory'."
    }
    Assert-GuiOpens $gui $workingDirectory
    & "$PSScriptRoot/windows-smoke.ps1" -Cli (Join-Path $install 'tigrzip.exe') -Gui $gui

    $keep = Join-Path $install 'user-file.txt'
    Set-Content -LiteralPath $keep -Value 'User-owned file' -Encoding utf8
    $keepHash = (Get-FileHash -LiteralPath $keep).Hash
    Invoke-SilentProcess $Setup "/S /D=$install"
    Invoke-SilentProcess $uninstaller '/S'
    $deadline = [Diagnostics.Stopwatch]::StartNew()
    while (((Test-Path -LiteralPath $key) -or (Test-Path -LiteralPath $uninstaller)) -and $deadline.ElapsedMilliseconds -lt 10000) {
        Start-Sleep -Milliseconds 100
    }
    if ((Test-Path -LiteralPath $key) -or (Test-Path -LiteralPath $group) -or (Test-Path -LiteralPath $uninstaller)) {
        throw 'Uninstall left its registration, shortcut, or executable behind.'
    }
    foreach ($file in $files) {
        $relative = $file.FullName.Substring($expected.Length + 1)
        if (Test-Path -LiteralPath (Join-Path $install $relative)) { throw "Uninstall left $relative behind." }
    }
    if ((Get-FileHash -LiteralPath $keep).Hash -ne $keepHash) { throw 'Uninstall changed a user-owned file.' }
    $testPassed = $true
    Write-Output 'PASS: per-user setup, payload hashes, Start menu, GUI launch, CLI, reinstall, and uninstall preserving user files'
} finally {
    if ($ownsInstallation -and (Test-Path -LiteralPath $uninstaller)) {
        Invoke-SilentProcess $uninstaller '/S'
    }
    if ($testPassed) {
        $target = (Resolve-Path -LiteralPath $stage.FullName).Path
        if ((Split-Path -Parent $target) -ne $tempRoot.TrimEnd('\') -or (Split-Path -Leaf $target) -notlike 'tigrzip-setup-test-*') {
            throw 'Unexpected installer test directory.'
        }
        Remove-Item -LiteralPath $target -Recurse -Force
    } else {
        Write-Output "Preserved the test directory at $($stage.FullName)"
    }
}
