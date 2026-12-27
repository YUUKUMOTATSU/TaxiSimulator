<#
.SYNOPSIS
  Checks this PC and builds one level (Ginza, or Mihama with -Area mihama): generates the meshes, compiles the C++ module, fills the Unreal project.

.EXAMPLE
  .\unreal\build.ps1 -Check          only look at the PC, change nothing
  .\unreal\build.ps1                 do every step that is not done yet
  .\unreal\build.ps1 -Step level     repeat one step: assets, compile, level, play, tour, package
  .\unreal\build.ps1 -Area mihama    the same for Chiba's Mihama ward (Makuhari) instead of Ginza
  .\unreal\build.ps1 -Area exam      the driving school with its own car; -Step tour lets it test itself. Needs nothing of Ginza
#>
param(
    [switch]$Check,
    [ValidateSet('', 'assets', 'compile', 'level', 'play', 'tour', 'package')][string]$Step = '',
    [ValidateSet('ginza', 'mihama', 'exam')][string]$Area = 'ginza',
    [string]$Engine = '',
    [string]$Only = ''                      # mesh names, comma separated: import just these again (with -Step level)
)
$ErrorActionPreference = 'Stop'
$Root = Split-Path $PSScriptRoot -Parent
$Exam = $Area -eq 'exam'                    # its car is modelled and imported; the course has no level: C++ builds it when the game starts
$Project = Join-Path $PSScriptRoot 'TokyoTaxi\TokyoTaxi.uproject'
$Import = Join-Path $PSScriptRoot 'TokyoTaxi\Import'                      # fonts, textures, and what belongs to Ginza
$Out = if ($Area -eq 'ginza') { $Import } elseif ($Exam) { Join-Path $Import 'school' } else { Join-Path $Import $Area }
$Level = @{ ginza = 'Ginza'; mihama = 'Mihama'; exam = 'School' }[$Area]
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
    # the launcher of late 2026 only lists its engines here, under their version number
    $Dir = (Get-ItemProperty "HKCU:\SOFTWARE\Epic Games\Unreal Engine\Builds" -ErrorAction SilentlyContinue).$Want
    if ($Dir -and (Test-Path $Dir)) { return $Dir }
    return $null
}

# Unreal 5.8 takes MSVC 14.44.35211 up to 14.50; 14.51 removed a header that it still needs.
function Find-Compiler {
    $Found = [pscustomobject]@{ Name = 'not found'; Ok = $false }
    $Where = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path $Where)) { return $Found }
    $All = foreach ($Dir in @(& $Where -products * -property installationPath)) {
        $Tools = Join-Path $Dir 'VC\Tools\MSVC'
        if (Test-Path $Tools) { Get-ChildItem $Tools -Directory | Where-Object Name -match '^\d+\.\d+\.\d+$' | ForEach-Object { [version]$_.Name } }
    }
    $All = @($All | Sort-Object -Unique)
    if ($All.Count) { $Found.Name = 'MSVC ' + ($All -join ', ') }
    $Found.Ok = @($All | Where-Object { $_ -ge [version]'14.44.35211' -and $_ -lt [version]'14.51' }).Count -gt 0
    return $Found
}

function Find-NetFx {
    foreach ($Key in 'HKLM:\SOFTWARE\WOW6432Node\Microsoft\Microsoft SDKs\NETFXSDK', 'HKLM:\SOFTWARE\Microsoft\Microsoft SDKs\NETFXSDK') {
        $Hit = Get-ChildItem $Key -ErrorAction SilentlyContinue | Select-Object -Last 1
        if ($Hit) { return $Hit.PSChildName }
    }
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
    $Net = Find-NetFx
    $Rows = @(
        [pscustomobject]@{ Item = 'Windows'; Found = "$($Os.Caption) build $($Os.BuildNumber)"; Ok = [int]$Os.BuildNumber -ge 19045; Need = 'Windows 10 22H2 or 11' }
        [pscustomobject]@{ Item = 'CPU'; Found = "$($Cpu.Name.Trim()), $($Cpu.NumberOfLogicalProcessors) threads"; Ok = $true; Need = '' }
        [pscustomobject]@{ Item = 'Memory'; Found = "$Ram GB"; Ok = $Ram -ge 30; Need = '32 GB (16 GB works slowly)' }
        [pscustomobject]@{ Item = 'Graphics'; Found = ($Gpu | ForEach-Object { "$($_.Name), $($_.Gb) GB" }) -join '; '; Ok = $Gpu.Count -gt 0 -and $Gpu[0].Gb -ge 7.5; Need = 'RTX or RX 6000 and up, 8 GB' }
        [pscustomobject]@{ Item = "Free on $($Drive.Name):"; Found = "$Free GB"; Ok = $Free -ge 40; Need = '40 GB besides Unreal itself' }
        [pscustomobject]@{ Item = 'Unreal'; Found = "$(if ($Ue) { $Ue } else { 'not found' })"; Ok = [bool]$Ue; Need = 'Unreal Engine 5.8 from the Epic Games Launcher' }
        [pscustomobject]@{ Item = 'C++ compiler'; Found = $Vs.Name; Ok = $Vs.Ok; Need = 'Visual Studio 2026: "Game development with C++" plus MSVC Build Tools v14.50 for x64/x86' }
        [pscustomobject]@{ Item = '.NET SDK'; Found = "$(if ($Net) { $Net } else { 'not found' })"; Ok = [bool]$Net; Need = 'Visual Studio, individual component ".NET Framework 4.8 SDK"' }
    )
    $Rows | Format-Table Item, Found, Ok, Need -AutoSize -Wrap | Out-Host
    return [bool]($Ue -and $Vs.Ok)
}

# Python 3.11 to 3.14: newer ones have no ready-made packages yet and would need a compiler. Unreal's own is the last choice.
function Find-Python {
    $ErrorActionPreference = 'Continue'
    $Ask = 'import sys; print(sys.executable if (3, 11) <= sys.version_info[:2] <= (3, 14) else "")'
    $Tries = @()
    if (Get-Command py -ErrorAction SilentlyContinue) { $Tries += foreach ($V in '3.13', '3.12', '3.14', '3.11') { , @('py', "-$V") } }
    if (Get-Command python -ErrorAction SilentlyContinue) { $Tries += , @('python', '-B') }
    foreach ($Try in $Tries) {
        $Path = & $Try[0] $Try[1] -c $Ask.Replace('"', "'") 2>$null | Select-Object -Last 1
        if ($LASTEXITCODE -eq 0 -and $Path -and (Test-Path $Path)) { return "$Path" }
    }
    $Ue = Find-Engine
    if ($Ue) { return Join-Path $Ue 'Engine\Binaries\ThirdParty\Python3\Win64\python.exe' }
}

function Step-Assets {
    if (-not (Test-Path $Py)) {
        Say 'Python environment'
        $Base = Find-Python
        if (-not $Base) { throw 'No usable Python. Install Unreal Engine 5.8 (it brings one) or Python 3.13 from python.org, then try again.' }
        Run 'venv' $Base @('-m', 'venv', $Venv)
        if (-not (Test-Path $Py)) { throw 'could not create the Python environment; install Unreal, or Python 3.11 or newer from python.org, and try again' }
    }
    Run 'packages' $Py @('-m', 'pip', 'install', '--disable-pip-version-check', '-q', '--only-binary', ':all:', '-r', (Join-Path $Root 'tools\ginza\requirements.txt'))
    $env:PYTHONUTF8 = '1'
    $env:GINZA_FONTS = Join-Path $Import 'fonts'
    Run 'fonts' $Py @((Join-Path $Root 'tools\ginza\fetch.py'), '--fonts', $env:GINZA_FONTS)
    try { Run 'textures' $Py @((Join-Path $Root 'tools\ginza\fetch.py'), '--textures', (Join-Path $Import 'textures')) } catch { Write-Warning "$_ (going on with plain colours where a photo is missing)" }
    if ($Exam) { Run 'meshes' $Py @((Join-Path $Root 'tools\school\export.py'), '--out', $Out); return }
    Run 'meshes' $Py @((Join-Path $Root 'tools\ginza\export.py'), '--out', $Out, '--area', $Area)
}

function Step-Compile {
    Run 'compile' (Join-Path (Find-Engine) 'Engine\Build\BatchFiles\Build.bat') @('TokyoTaxiEditor', 'Win64', 'Development', "-Project=$Project", '-WaitMutex')
}

# Twigs, leaves and bark that come with Unreal, for the trees of the course; they may not lie in the repository. Without them the trees keep drawn leaves.
function Step-Samples {
    $Samples = Join-Path $Import 'samples'
    if (Test-Path (Join-Path $Samples 'twig5.fbx')) { return }
    $Script = (Join-Path $PSScriptRoot 'TokyoTaxi\Content\Python\export_samples.py') -replace '\\', '/'
    try {
        try { Run 'samples' (Join-Path (Find-Engine) 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe') @($Project, '-EnablePlugins=ProceduralVegetationEditor', "-ExecutePythonScript=$Script", '-unattended', '-nopause', '-nosplash', '-stdout', '-FullStdOutLogOutput') } catch { Write-Host "   $_" }
        if (-not (Select-String -Quiet -Path (Join-Path $Logs 'samples.log') -Pattern '\[ginza\] samples saved')) { throw "no samples; see $(Join-Path $Logs 'samples.log')" }
        $env:PYTHONUTF8 = '1'
        $env:GINZA_FONTS = Join-Path $Import 'fonts'
        Run 'meshes' $Py @((Join-Path $Root 'tools\school\export.py'), '--out', $Out)
    } catch { Write-Warning "$_ (going on with drawn leaves)" }
}

function Step-Level {
    if ($Exam) { Step-Samples }
    $env:GINZA_OUT = $env:SCHOOL_OUT = $Out
    $env:GINZA_ONLY = $Only
    $Script = (Join-Path $PSScriptRoot "TokyoTaxi\Content\Python\$(if ($Exam) { 'build_school.py' } else { 'build_level.py' })") -replace '\\', '/'
    # the full editor rather than a commandlet: Nanite and material building need the renderer
    $Failed = $null
    try { Run 'level' (Join-Path (Find-Engine) 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe') @($Project, "-ExecutePythonScript=$Script", '-unattended', '-nopause', '-nosplash', '-stdout', '-FullStdOutLogOutput') } catch { $Failed = $_ }      # 5.8.4 sometimes crashes after its last line; what counts is whether the script got to its end
    if (-not (Select-String -Quiet -Path (Join-Path $Logs 'level.log') -Pattern '\[ginza\] (level|school car) saved')) { throw "the level script did not finish; see $(Join-Path $Logs 'level.log')$(if ($Failed) { " ($Failed)" })" }
}

function Step-Play([string[]]$Extra) {
    $Exe = Join-Path (Find-Engine) 'Engine\Binaries\Win64\UnrealEditor.exe'
    $Map = if ($Exam) { '/Engine/Maps/Entry?game=/Script/TokyoTaxi.ExamGameMode' } else { "/Game/$Level/$Level" }
    Start-Process $Exe -ArgumentList (@("`"$Project`"", $Map, '-game', '-windowed', '-ResX=1920', '-ResY=1080', '-log') + $Extra) -Wait
}

function Step-Tour {
    if ($Exam) { Step-ExamCheck; return }
    $Shots = Join-Path $PSScriptRoot 'TokyoTaxi\Saved\Shots'
    if ($Area -ne 'ginza') { $Shots = Join-Path $Shots $Level }
    Step-Play @('-GinzaTour', '-unattended')
    Select-String -Path (Join-Path $PSScriptRoot 'TokyoTaxi\Saved\Logs\TokyoTaxi.log') -Pattern 'LogGinza' | ForEach-Object { Write-Host "   $($_.Line)" }
    Say "pictures: $Shots" 'Green'
}

function Step-ExamCheck {
    # what needs no picture runs in games without graphics: beside the pictures the long ways through the course, and every mistake the examiner knows, made on purpose, in three parts; after them the whole tests in five parts and the coach's demonstrations in four
    $Saved = Join-Path $PSScriptRoot 'TokyoTaxi\Saved\Logs'
    $Beside = [ordered]@{ 'ExamDrives' = '-ExamDrives'; 'ExamLessons1' = '-ExamLessons=1/3'; 'ExamLessons2' = '-ExamLessons=2/3'; 'ExamLessons3' = '-ExamLessons=3/3' }
    $After = [ordered]@{}
    1..5 | ForEach-Object { $After["ExamTests$_"] = "-ExamTests=$_/5" }
    1..4 | ForEach-Object { $After["ExamShows$_"] = "-ExamShows=$_/4" }
    function Start-Games($List) {
        foreach ($Name in $List.Keys) {
            $Log = Join-Path $Saved "$Name.log"
            if (Test-Path $Log) { Remove-Item $Log }
            Start-Process (Join-Path (Find-Engine) 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe') -PassThru -WindowStyle Hidden -ArgumentList @("`"$Project`"", '/Engine/Maps/Entry?game=/Script/TokyoTaxi.ExamGameMode', '-game', '-nullrhi', '-nosound', '-unattended', '-UseFixedTimeStep', '-FPS=50', '-ExamCheck', $List[$Name], "-abslog=`"$Log`"")
        }
    }
    $Games = Start-Games $Beside
    Step-Play @('-ExamCheck', '-unattended')
    foreach ($Game in $Games) { $Game.WaitForExit() }
    foreach ($Game in (Start-Games $After)) { $Game.WaitForExit() }
    foreach ($Log in @('TokyoTaxi') + @($Beside.Keys) + @($After.Keys) | ForEach-Object { Join-Path $Saved "$_.log" }) {
        $Lines = @(if (Test-Path $Log) { Select-String -Path $Log -Pattern 'exam check' | ForEach-Object Line })
        $Lines | ForEach-Object { Write-Host "   $_" }
        if (-not ($Lines -match 'passed') -or ($Lines -match 'FAIL')) { throw "the exam mode did not pass its own check; see $Log" }
    }
    Say "pictures: $(Join-Path $PSScriptRoot 'TokyoTaxi\Saved\Shots\Exam')" 'Green'
}

function Step-Package {
    Run 'package' (Join-Path (Find-Engine) 'Engine\Build\BatchFiles\RunUAT.bat') @('BuildCookRun', "-project=$Project", '-platform=Win64', '-clientconfig=Development', '-build', '-cook', '-stage', '-pak', '-iostore', '-archive', "-archivedirectory=$(Join-Path $Root 'build\unreal')", '-noP4', '-utf8output')
}

$Ready = Test-Pc
if ($Check) { return }
# meshes and textures need neither Unreal nor the compiler, so they can be made while those download
if (-not $Ready -and $Step -ne 'assets') { throw 'Install what is marked False for Unreal and the compiler first, then run this again.' }
switch ($Step) {
    'assets' { Step-Assets }
    'compile' { Step-Compile }
    'level' { Step-Level }
    'play' { Step-Play @() }
    'tour' { Step-Tour }
    'package' { Step-Package }
    default {
        if (-not (Test-Path (Join-Path $Out $(if ($Exam) { 'school.json' } else { 'level.json' })))) { Step-Assets }
        Step-Compile
        if (-not (Test-Path (Join-Path $PSScriptRoot "TokyoTaxi\Content\$(if ($Exam) { 'School\Meshes\body.uasset' } else { "$Level\$Level.umap" })"))) { Step-Level }
        Step-Play @()
    }
}
