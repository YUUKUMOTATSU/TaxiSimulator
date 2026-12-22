<#
.SYNOPSIS
  Prepares a Windows PC for the Ginza level: Git, Visual Studio 2026 with the parts Unreal 5.8 needs, the Epic Games
  Launcher, and a copy of this project. Skips what is already there, so it can be run again after an interruption.
  Unreal Engine itself is installed from the launcher, because that needs an Epic account.

.EXAMPLE
  irm https://raw.githubusercontent.com/YUUKUMOTATSU/TaxiSimulator/claude/great-galileo-h7q970/unreal/setup.ps1 | iex

.NOTES
  Set $env:TAXI_FOLDER first to choose where the project goes. Keep this file ASCII: Windows PowerShell 5.1 runs it.
#>
& {
    $ErrorActionPreference = 'Stop'
    $Pf86 = ${env:ProgramFiles(x86)}
    $Branch = 'claude/great-galileo-h7q970'
    $Parts = 'Microsoft.VisualStudio.Workload.NativeGame', 'Microsoft.VisualStudio.Component.VC.14.50.18.0.x86.x64',
             'Microsoft.VisualStudio.Component.Windows11SDK.26100', 'Microsoft.Net.Component.4.8.SDK'

    function Say($Text, $Color = 'Cyan') { Write-Host "== $Text" -ForegroundColor $Color }

    # Windows PowerShell stops at the first line a program writes to stderr (git shows its progress there) when output is redirected.
    function Call($Exe, [string[]]$Arguments) {
        $ErrorActionPreference = 'Continue'
        & $Exe @Arguments | Out-Host
    }

    function Find-Git {
        $Hit = Get-Command git -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($Hit) { return $Hit.Source }
        foreach ($Base in $env:ProgramFiles, (Join-Path "$env:LOCALAPPDATA" 'Programs')) {
            $Path = Join-Path $Base 'Git\cmd\git.exe'
            if (Test-Path $Path) { return $Path }
        }
    }

    function Find-Launcher {
        foreach ($Base in $Pf86, $env:ProgramFiles) {
            foreach ($Bits in 'Win64', 'Win32') {
                $Path = Join-Path $Base "Epic Games\Launcher\Portal\Binaries\$Bits\EpicGamesLauncher.exe"
                if (Test-Path $Path) { return $Path }
            }
        }
    }

    # Folder of a Visual Studio 2026; with -Complete only if every part in $Parts is there.
    function Find-Studio([switch]$Complete) {
        $Where = Join-Path $Pf86 'Microsoft Visual Studio\Installer\vswhere.exe'
        if (-not (Test-Path $Where)) { return }
        $Ask = '-latest', '-products', '*', '-version', '[18.0,19.0)', '-property', 'installationPath'
        if ($Complete) { $Ask += @('-requires') + $Parts }
        & $Where @Ask | Select-Object -First 1
    }

    function Install($Id, [string[]]$More = @()) {
        Call 'winget' (@('install', '--id', $Id, '--exact', '--source', 'winget') + $More)
        # The exit code is not used: winget also reports "restart needed" and "already installed" as failures.
    }

    if (-not (Get-Command winget -ErrorAction SilentlyContinue)) {
        Say 'winget is missing. Open the Microsoft Store, update "App Installer", then run this again.' 'Red'; return
    }
    $Todo = @()

    Say '1/4 Git'
    if (-not (Find-Git)) { Install 'Git.Git' }
    $Git = Find-Git
    if ($Git) { Say 'Git: ok' 'Green' } else { $Todo += 'Git was not installed: run this again, or get it from git-scm.com' }

    Say '2/4 Visual Studio 2026 (20 to 60 minutes, answer Yes when Windows asks)'
    if (-not (Find-Studio -Complete)) {
        $Adds = ($Parts | ForEach-Object { "--add $_" }) -join ' '
        $Studio = Find-Studio
        if ($Studio) {
            $Setup = Join-Path $Pf86 'Microsoft Visual Studio\Installer\setup.exe'
            try { Start-Process $Setup "modify --installPath `"$Studio`" $Adds --includeRecommended --passive --norestart" -Verb RunAs -Wait }
            catch { Say "Visual Studio Installer did not start: $_" 'Yellow' }
        } else {
            Install 'Microsoft.VisualStudio.Community' @('--override', "$Adds --includeRecommended --passive --norestart --wait")
        }
    }
    if (Find-Studio -Complete) { Say 'Visual Studio: ok' 'Green' }
    else { $Todo += 'Visual Studio is not complete: close it, restart the PC, run this again' }

    Say '3/4 Epic Games Launcher'
    if (-not (Find-Launcher)) { Install 'EpicGames.EpicGamesLauncher' }
    $Launcher = Find-Launcher
    if ($Launcher) { Say 'Epic Games Launcher: ok' 'Green' } else { $Todo += 'Epic Games Launcher was not installed: run this again' }

    Say '4/4 Project'
    $Folder = $env:TAXI_FOLDER
    if (-not $Folder) {
        # The system drive if it has room for the 40 GB that the project grows to, else the emptiest one.
        $Drives = @([IO.DriveInfo]::GetDrives() | Where-Object { $_.IsReady -and $_.DriveType -eq 'Fixed' } | Sort-Object AvailableFreeSpace -Descending)
        $System = $Drives | Where-Object { $_.Name.TrimEnd('\') -eq $env:SystemDrive -and $_.AvailableFreeSpace -gt 150GB }
        $Folder = Join-Path (@($System) + $Drives | Where-Object { $_ } | Select-Object -First 1).Name 'TaxiSimulator'
    }
    $Check = Join-Path $Folder 'unreal\build.ps1'
    if ($Git -and -not (Test-Path $Folder)) {
        Call $Git @('clone', '--branch', $Branch, 'https://github.com/YUUKUMOTATSU/TaxiSimulator.git', $Folder)
    }
    if (Test-Path $Check) { Say "Project: $Folder" 'Green' } else { $Todo += "The project is not in $Folder : if that folder holds something else, set `$env:TAXI_FOLDER to another one" }

    if (Test-Path $Check) { Call 'powershell' @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', $Check, '-Check') }
    Write-Host ''
    if ($Todo.Count) { Say 'Not finished:' 'Yellow'; $Todo | ForEach-Object { Write-Host "   $_" -ForegroundColor Yellow } }
    else { Say 'All done here. Left for you: sign in to the Epic Games Launcher and install Unreal Engine 5.8.' 'Green' }
    if ($Launcher) { Start-Process $Launcher }
}
