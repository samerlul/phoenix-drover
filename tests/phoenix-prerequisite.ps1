param([Parameter(Mandatory=$true)][string]$Launcher)
$ErrorActionPreference='Stop'
$phoenix=Join-Path $env:LOCALAPPDATA 'DiscordPhoenix/app/Discord.exe'
$alreadyInstalled=Test-Path -LiteralPath $phoenix
if(-not $alreadyInstalled -and $env:CI -ne 'true') {throw 'Run the fresh Phoenix prerequisite test in an isolated CI/VM profile.'}
$before=if($alreadyInstalled) {(Get-FileHash -LiteralPath $phoenix -Algorithm SHA256).Hash} else {$null}
function Require-Code([string]$Arguments,[int]$Expected=0) {
    $process=Start-Process -FilePath $Launcher -ArgumentList $Arguments -PassThru -WindowStyle Hidden
    if(-not $process.WaitForExit(600000)) {throw 'Phoenix prerequisite timed out.'}
    if($process.ExitCode -ne $Expected) {throw "Phoenix prerequisite exit $($process.ExitCode), expected $Expected."}
}
if($env:CI -eq 'true') {
    $project=Split-Path $PSScriptRoot -Parent
    $destination=Join-Path $env:TEMP ('phoenix-default-setup-'+[guid]::NewGuid().ToString('N'))
    $setup=Join-Path $project 'dist/DroverPhoenix-Setup-0.1.2-x64.exe'
    $install=Start-Process -FilePath $setup -ArgumentList ('/S /D='+$destination) -PassThru -Wait -WindowStyle Hidden
    if($install.ExitCode -ne 0) {throw 'Default automatic installer failed.'}
    $configuration=Get-Content -LiteralPath (Join-Path $destination 'settings.ini') -Raw
    if($configuration -notmatch 'Sunbird=1') {throw 'Default setup did not enable Sunbird.'}
    $sunbird=Join-Path $env:LOCALAPPDATA 'Sunbird/sunbird.exe'
    if(-not (Test-Path -LiteralPath $sunbird)) {throw 'Default setup did not include Sunbird.'}
    $check=Start-Process -FilePath (Join-Path $destination 'DroverPhoenix.exe') -ArgumentList '--check' -PassThru -Wait -WindowStyle Hidden
    if($check.ExitCode -ne 0) {throw 'Default installation configuration is invalid.'}
    $uninstall=Start-Process -FilePath (Join-Path $destination 'Uninstall.exe') -ArgumentList ('/S _?='+$destination) -PassThru -Wait -WindowStyle Hidden
    if($uninstall.ExitCode -ne 0) {throw 'Default installation uninstall failed.'}
    if(-not (Test-Path -LiteralPath $phoenix) -or -not (Test-Path -LiteralPath $sunbird)) {throw 'Uninstall removed a prerequisite.'}
    Write-Output 'PASS: default automatic setup includes Sunbird; configuration valid; uninstall preserves prerequisites.'
}
Require-Code '--ensure-phoenix'
if(-not (Test-Path -LiteralPath $phoenix)) {throw 'Phoenix was not installed.'}
$after=(Get-FileHash -LiteralPath $phoenix -Algorithm SHA256).Hash
if($alreadyInstalled -and $before -ne $after) {throw 'An existing Phoenix installation was replaced.'}
Require-Code '--ensure-phoenix'
if((Get-FileHash -LiteralPath $phoenix -Algorithm SHA256).Hash -ne $after) {throw 'Repeat setup changed Phoenix.'}
Write-Output 'PASS: Phoenix prerequisite installed or reused; repeat setup preserves its executable.'
$cached=Join-Path (Split-Path $Launcher -Parent) 'PhoenixSetup.exe'
if(Test-Path -LiteralPath $cached) {
    Require-Code ('--verify-phoenix-download "'+$cached+'"')
    $tampered=Join-Path (Split-Path $Launcher -Parent) 'PhoenixSetup-tampered.exe'
    Copy-Item -LiteralPath $cached -Destination $tampered -Force
    $file=[IO.File]::Open($tampered,[IO.FileMode]::Open,[IO.FileAccess]::ReadWrite)
    try {$original=$file.ReadByte();$file.Position=0;$file.WriteByte($original -bxor 1)} finally {$file.Dispose()}
    Require-Code ('--verify-phoenix-download "'+$tampered+'"') 2
    Remove-Item -LiteralPath $tampered
    Write-Output 'PASS: original Phoenix download verified; altered download rejected.'
}
