<#
.SYNOPSIS
  Checks this PC and builds the Ginza level: generates the meshes, compiles the C++ module, fills the Unreal project.

.EXAMPLE
  .\unreal\build.ps1 -Check          only look at the PC, change nothing
  .\unreal\build.ps1                 do every step that is not done yet
  .\unreal\build.ps1 -Step level     repeat one step: assets, compile, level, play, tour, package
#>
param(
    [switch]$Check,
    [ValidateSet('', 'assets', 'compile', 'level', 'play', 'tour', 'package')][string]$Step = '',
    [string]$Engine = '',
    [string]$Only = ''                      # mesh names, comma separated: import just these again (with -Step level)
)
$ErrorActionPreference = 'Stop'
$Root = Split-Path $PSScriptRoot -Parent
$Project = Join-Path $PSScriptRoot 'TokyoTaxi\TokyoTaxi.uproject'
$Import = Join-Path $PSScriptRoot 'TokyoTaxi\Import'
$Venv = Join-Path $PSScriptRoot '.venv'
$Py = Join-Path $Venv 'Scripts\python.exe'
$Logs = Join-Path $PSScriptRoot 'logs'

function Say($Text, $Color = 'Cyan') { Write-Host "== $Text" -ForegroundColor $Color }
function Run($Name, $Exe, [string[]]$Arguments) {
    New-Item -ItemType Directory -Force $Logs | Out-Null
    $Log = Join-Path $Logs "$Name.log"
    $Clock = [Diagnostics.Stopwatch]::StartNew()
    $Before = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'     # programs may write to stderr without failing
    & $Exe @Arguments 2>&1 | ForEach-Object { "$_" } | Tee-Object -FilePath $Log | Where-Object { $_ -match '\[ginza\]|LogGinza|error|Error:|warning C|surfaces|meshes,' } | ForEach-Object { Write-Host "   $_" }
    $Code = $LASTEXITCODE
    $ErrorActionPreference = $Before
    if ($Code -ne 0) { throw "$Name failed with code $Code; full log: $Log" }
    Say ("{0}: {1:n0} s" -f $Name, $Clock.Elapsed.TotalSeconds) 'Green'
}

function Find-Engine {
    if ($Engine) { return $Engine }
    $Want = (Get-Content $Project -Raw | ConvertFrom-Json).EngineAssociation
    $Key = "HKLM:\SOFTWARE\EpicGames\Unreal Engine\$Want"
    if (Test-Path $Key) { $Dir = (Get-ItemProperty $Key).InstalledDirectory; if ($Dir -and (Test-Path $Dir)) { return $Dir } }
    $List = Join-Path $env:ProgramData 'Epic\UnrealEngineLauncher\LauncherInstalled.dat'
    if (Test-Path $List) {
        $Hit = (Get-Content $List -Raw | ConvertFrom-Json).InstallationList | Where-Object AppName -eq "UE_$Want" | Select-Object -First 1
        if ($Hit -and (Test-Path $Hit.InstallLocation)) { return $Hit.InstallLocation }
    }
    return $null
}

function Find-Compiler {
    $Where = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path $Where)) { return $null }
    $Name = & $Where -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property displayName
    if ($Name) { return "$Name" }
    return $null
}

function Find-Gpu {
    $Keys = 'HKLM:\SYSTEM\CurrentControlSet\Control\Class\{4d36e968-e325-11ce-bfc1-08002be10318}\0*'
    Get-ItemProperty $Keys -ErrorAction SilentlyContinue | Where-Object { $_.DriverDesc -and $_.'HardwareInformation.qwMemorySize' } |
        ForEach-Object { [pscustomobject]@{ Name = $_.DriverDesc; Gb = [math]::Round([double]$_.'HardwareInformation.qwMemorySize' / 1GB, 1); Driver = $_.DriverVersion } } | Sort-Object Gb -Descending
}

function Test-Pc {
    Say 'This PC'
    $Os = Get-CimInstance Win32_OperatingSystem
    $Cpu = Get-CimInstance Win32_Processor | Select-Object -First 1
    $Ram = [math]::Round($Os.TotalVisibleMemorySize / 1MB)
    $Gpu = @(Find-Gpu)
    $Drive = Get-PSDrive ($Root.Substring(0, 1))
    $Free = [math]::Round($Drive.Free / 1GB)
    $Ue = Find-Engine
    $Vs = Find-Compiler
    $Rows = @(
        [pscustomobject]@{ Item = 'Windows'; Found = "$($Os.Caption) build $($Os.BuildNumber)"; Ok = [int]$Os.BuildNumber -ge 19045; Need = 'Windows 10 22H2 or 11' }
        [pscustomobject]@{ Item = 'CPU'; Found = "$($Cpu.Name.Trim()), $($Cpu.NumberOfLogicalProcessors) threads"; Ok = $true; Need = '' }
        [pscustomobject]@{ Item = 'Memory'; Found = "$Ram GB"; Ok = $Ram -ge 30; Need = '32 GB (16 GB works slowly)' }
        [pscustomobject]@{ Item = 'Graphics'; Found = ($Gpu | ForEach-Object { "$($_.Name), $($_.Gb) GB" }) -join '; '; Ok = $Gpu.Count -gt 0 -and $Gpu[0].Gb -ge 7.5; Need = 'RTX or RX 6000 and up, 8 GB' }
        [pscustomobject]@{ Item = "Free on $($Drive.Name):"; Found = "$Free GB"; Ok = $Free -ge 40; Need = '40 GB besides Unreal itself' }
        [pscustomobject]@{ Item = 'Unreal'; Found = "$(if ($Ue) { $Ue } else { 'not found' })"; Ok = [bool]$Ue; Need = 'Unreal Engine 5.8 from the Epic Games Launcher' }
        [pscustomobject]@{ Item = 'C++ compiler'; Found = "$(if ($Vs) { $Vs } else { 'not found' })"; Ok = [bool]$Vs; Need = 'Visual Studio, workload "Game development with C++"' }
    )
    $Rows | Format-Table Item, Found, Ok, Need -AutoSize -Wrap | Out-Host
    return [bool]($Ue -and $Vs)
}

function Step-Assets {
    if (-not (Test-Path $Py)) {
        Say 'Python environment'
        $Base = Get-Command py -ErrorAction SilentlyContinue
        if ($Base) { & py -3 -m venv $Venv } else { & (Join-Path (Find-Engine) 'Engine\Binaries\ThirdParty\Python3\Win64\python.exe') -m venv $Venv }
        if (-not (Test-Path $Py)) { throw 'could not create the Python environment; install Python 3.11 or newer from python.org and try again' }
    }
    Run 'packages' $Py @('-m', 'pip', 'install', '--disable-pip-version-check', '-q', '-r', (Join-Path $Root 'tools\ginza\requirements.txt'))
    $env:PYTHONUTF8 = '1'
    $env:GINZA_FONTS = Join-Path $Import 'fonts'
    Run 'fonts' $Py @((Join-Path $Root 'tools\ginza\fetch.py'), '--fonts', $env:GINZA_FONTS)
    try { Run 'textures' $Py @((Join-Path $Root 'tools\ginza\fetch.py'), '--textures', (Join-Path $Import 'textures')) } catch { Write-Warning "$_ (going on with plain colours where a photo is missing)" }
    Run 'meshes' $Py @((Join-Path $Root 'tools\ginza\export.py'), '--out', $Import)
}

function Step-Compile {
    Run 'compile' (Join-Path (Find-Engine) 'Engine\Build\BatchFiles\Build.bat') @('TokyoTaxiEditor', 'Win64', 'Development', "-Project=$Project", '-WaitMutex')
}

function Step-Level {
    $env:GINZA_OUT = $Import
    $env:GINZA_ONLY = $Only
    $Script = (Join-Path $PSScriptRoot 'TokyoTaxi\Content\Python\build_level.py') -replace '\\', '/'
    # the full editor rather than a commandlet: Nanite and material building need the renderer
    Run 'level' (Join-Path (Find-Engine) 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe') @($Project, "-ExecutePythonScript=$Script", '-unattended', '-nopause', '-nosplash', '-stdout', '-FullStdOutLogOutput')
    if (-not (Select-String -Quiet -Path (Join-Path $Logs 'level.log') -Pattern '\[ginza\] level saved')) { throw "the level script did not finish; see $(Join-Path $Logs 'level.log')" }
}

function Step-Play([string[]]$Extra) {
    $Exe = Join-Path (Find-Engine) 'Engine\Binaries\Win64\UnrealEditor.exe'
    Start-Process $Exe -ArgumentList (@("`"$Project`"", '/Game/Ginza/Ginza', '-game', '-windowed', '-ResX=1920', '-ResY=1080', '-log') + $Extra) -Wait
}

function Step-Tour {
    $Shots = Join-Path $PSScriptRoot 'TokyoTaxi\Saved\Shots'
    Step-Play @('-GinzaTour', '-unattended')
    Select-String -Path (Join-Path $PSScriptRoot 'TokyoTaxi\Saved\Logs\TokyoTaxi.log') -Pattern 'LogGinza' | ForEach-Object { Write-Host "   $($_.Line)" }
    Say "pictures: $Shots" 'Green'
}

function Step-Package {
    Run 'package' (Join-Path (Find-Engine) 'Engine\Build\BatchFiles\RunUAT.bat') @('BuildCookRun', "-project=$Project", '-platform=Win64', '-clientconfig=Development', '-build', '-cook', '-stage', '-pak', '-iostore', '-archive', "-archivedirectory=$(Join-Path $Root 'build\unreal')", '-noP4', '-utf8output')
}

$Ready = Test-Pc
if ($Check) { return }
if (-not $Ready) { throw 'Install what is marked False for Unreal and the compiler first, then run this again.' }
switch ($Step) {
    'assets' { Step-Assets }
    'compile' { Step-Compile }
    'level' { Step-Level }
    'play' { Step-Play @() }
    'tour' { Step-Tour }
    'package' { Step-Package }
    default {
        if (-not (Test-Path (Join-Path $Import 'level.json'))) { Step-Assets }
        Step-Compile
        if (-not (Test-Path (Join-Path $PSScriptRoot 'TokyoTaxi\Content\Ginza\Ginza.umap'))) { Step-Level }
        Step-Play @()
    }
}
