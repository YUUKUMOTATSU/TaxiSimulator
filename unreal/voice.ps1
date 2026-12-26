# The examiner's voice: speaks every sentence of Content/Exam/words.csv with a voice of Windows and keeps it as Content/Exam/Voice/<key>.wav.
# Words that the voice reads wrongly are in Content/Exam/readings.csv; the subtitles keep their characters. The files stay on this PC (.gitignore). Works in Windows PowerShell 5.1.
#   powershell -ExecutionPolicy Bypass -File unreal\voice.ps1            all sentences, in Japanese
#   ... -Voice Ichiro    another voice      ... -Rate 0.9    slower      ... -List    which voices there are
param([string]$Voice = '', [double]$Rate = 1.0, [string]$Language = 'ja', [string]$Out = '', [string]$Words = '', [switch]$List)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Runtime.WindowsRuntime
[void][Windows.Media.SpeechSynthesis.SpeechSynthesizer, Windows.Media.SpeechSynthesis, ContentType = WindowsRuntime]
[void][Windows.Storage.Streams.DataReader, Windows.Storage.Streams, ContentType = WindowsRuntime]

$All = @([Windows.Media.SpeechSynthesis.SpeechSynthesizer]::AllVoices)
if ($List) { $All | ForEach-Object { "$($_.Language)  $($_.DisplayName)" }; return }
$Mine = $All | Where-Object { $_.Language -like "$Language*" -and $_.DisplayName -like "*$Voice*" } | Select-Object -First 1
if (-not $Mine) {
    Write-Host "Windows has no voice for '$Language' $Voice yet." -ForegroundColor Yellow
    Write-Host 'Settings > Time & language > Speech > Manage voices > Add voices > Japanese, or as administrator:'
    Write-Host '   Add-WindowsCapability -Online -Name Language.TextToSpeech~~~ja-JP~0.0.1.0'
    exit 1
}

$AsTask = [System.WindowsRuntimeSystemExtensions].GetMethods() | Where-Object { $_.Name -eq 'AsTask' -and $_.IsGenericMethod -and $_.GetParameters().Count -eq 1 -and $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation`1' } | Select-Object -First 1
function Wait-For($Operation, [type]$Type) { $Task = $AsTask.MakeGenericMethod($Type).Invoke($null, @($Operation)); $Task.Wait(); $Task.Result }

$Exam = Join-Path $PSScriptRoot 'TokyoTaxi\Content\Exam'
if (-not $Out) { $Out = Join-Path $Exam 'Voice' }
if (-not $Words) { $Words = Join-Path $Exam 'words.csv' }
[void](New-Item -ItemType Directory -Force $Out)
$Column = if ($Language -like 'zh*') { 'zh' } else { 'ja' }
$Speaker = New-Object Windows.Media.SpeechSynthesis.SpeechSynthesizer
$Speaker.Voice = $Mine
$Count = 0; $Bytes = 0
$Readings = @(if ($Column -eq 'ja') { Import-Csv (Join-Path $Exam 'readings.csv') -Encoding UTF8 })
foreach ($Line in Import-Csv $Words -Encoding UTF8) {
    $Text = [System.Security.SecurityElement]::Escape($Line.$Column)
    foreach ($R in $Readings) { $Text = $Text.Replace($R.word, "<sub alias='$($R.kana)'>$($R.word)</sub>") }
    $Speed = $Rate.ToString([Globalization.CultureInfo]::InvariantCulture)
    $Ssml = "<speak version='1.0' xmlns='http://www.w3.org/2001/10/synthesis' xml:lang='$($Mine.Language)'><prosody rate='$Speed'>$Text</prosody></speak>"
    $Stream = Wait-For ($Speaker.SynthesizeSsmlToStreamAsync($Ssml)) ([Windows.Media.SpeechSynthesis.SpeechSynthesisStream])
    $Reader = New-Object Windows.Storage.Streams.DataReader($Stream.GetInputStreamAt(0))
    [void](Wait-For ($Reader.LoadAsync([uint32]$Stream.Size)) ([uint32]))
    $Data = New-Object byte[] $Stream.Size
    $Reader.ReadBytes($Data)
    [IO.File]::WriteAllBytes((Join-Path $Out "$($Line.key).wav"), $Data)
    $Count++; $Bytes += $Data.Length
}
Write-Host ("{0}: {1} sentences, {2:n1} MB, {3}" -f $Mine.DisplayName, $Count, ($Bytes / 1MB), $Out) -ForegroundColor Green
