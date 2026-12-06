param([string]$GccDirectory)
$ErrorActionPreference='Stop'
$project=Split-Path $PSScriptRoot -Parent
if($GccDirectory) {$gcc=Join-Path $GccDirectory 'gcc.exe';$windres=Join-Path $GccDirectory 'windres.exe'}
else {$gcc=(Get-Command gcc.exe).Source;$windres=(Get-Command windres.exe).Source}
$env:PATH=(Split-Path $gcc -Parent)+';'+$env:PATH
function Require-Exit([string]$File,[string]$Arguments,[int]$Expected=0) {
    $process=Start-Process -FilePath $File -ArgumentList $Arguments -PassThru -WindowStyle Hidden
    if(-not $process.WaitForExit(30000)) {throw "Timed out: $([IO.Path]::GetFileName($File))"}
    if($process.ExitCode -ne $Expected) {throw "Exit $($process.ExitCode), expected ${Expected}: $([IO.Path]::GetFileName($File))"}
}
$testRoot=Join-Path $project 'build/test area'
$udpDirectory=Join-Path $testRoot 'udp'
$fixtureDirectory=Join-Path $testRoot 'Phoenix Fixture'
$installDirectory=Join-Path $testRoot 'Installed Helper'
foreach($path in @($udpDirectory,$fixtureDirectory)) {New-Item -ItemType Directory -Path $path -Force | Out-Null}
Push-Location $project
try {
    & $gcc -std=c11 -Wall -Wextra -Werror -O2 -static tests/udp.c -lws2_32 -o (Join-Path $udpDirectory 'udp.exe')
    if($LASTEXITCODE) {throw 'UDP test compile failed.'}
    & $windres tests/fixture.rc -O coff -o (Join-Path $testRoot 'fixture.res')
    if($LASTEXITCODE) {throw 'Fixture resource compile failed.'}
    & $gcc -Wall -Wextra -Werror -O2 -static -municode tests/fixture.c (Join-Path $testRoot 'fixture.res') -lws2_32 -o (Join-Path $fixtureDirectory 'DiscordDevelopment.exe')
    if($LASTEXITCODE) {throw 'Fixture compile failed.'}
    & $gcc -Wall -Wextra -Werror -O2 -static -shared tests/slow-loader.c -o (Join-Path $fixtureDirectory 'slow-loader.dll')
    if($LASTEXITCODE) {throw 'Slow-loader fixture compile failed.'}
    Copy-Item -LiteralPath build/PhoenixDroverBridge.dll -Destination $udpDirectory -Force
    Push-Location $udpDirectory
    try {
        # Remove only this test's known fixture, after constraining its location.
        $paddingPath=Join-Path $udpDirectory 'drover-packet.bin'
        if(Test-Path -LiteralPath $paddingPath) {Remove-Item -LiteralPath $paddingPath}
        & '.\udp.exe'
        if($LASTEXITCODE) {throw 'UDP methods test failed.'}
        $padding=New-Object byte[] 1200
        for($i=0;$i -lt $padding.Length;$i++) {$padding[$i]=0xa5}
        [IO.File]::WriteAllBytes($paddingPath,$padding)
        & '.\udp.exe' --padding
        if($LASTEXITCODE) {throw 'Optional padding test failed.'}
    } finally {Pop-Location}
    & './tests/launcher.ps1' -Launcher (Join-Path $project 'build/DroverPhoenix.exe')
    & './tests/sunbird-install.ps1' -Launcher (Join-Path $project 'build/DroverPhoenix.exe')
    Require-Exit (Join-Path $project 'build/DroverPhoenix.exe') ('--validate-folder "'+$fixtureDirectory+'"')
    Write-Output 'PASS: native x64 Phoenix fixture accepted.'
    if(Test-Path 'HKCU:\Software\DroverPhoenix') {throw 'Remove an existing Drover for Phoenix installation before running installer integration tests.'}
    $setup=Join-Path $project 'dist/DroverPhoenix-Setup-0.1.2-x64.exe'
    $invalid=Join-Path $testRoot 'Rejected Install'
    Require-Exit $setup ('/S /SUNBIRD=0 /PHOENIX="C:\Windows\System32" /D='+$invalid) 2
    if(Test-Path -LiteralPath (Join-Path $invalid 'DroverPhoenix.exe')) {throw 'Invalid target produced an installation.'}
    Require-Exit $setup ('/S /SUNBIRD=0 /PHOENIX="'+$fixtureDirectory+'" /D='+$installDirectory)
    $launcher=Join-Path $installDirectory 'DroverPhoenix.exe'
    Require-Exit $launcher '--check'
    $settings=Get-Content -LiteralPath (Join-Path $installDirectory 'settings.ini') -Raw
    if(-not $settings.Contains($fixtureDirectory)) {throw 'Configured folder did not round-trip.'}
    Write-Output 'PASS: silent install, spaced paths and local configuration.'
    $blockedFixture=Start-Process -FilePath (Join-Path $fixtureDirectory 'DiscordDevelopment.exe') -ArgumentList ('"'+(Join-Path $fixtureDirectory 'slow-loader.dll')+'"') -WindowStyle Hidden -PassThru
    $monitor=$null;$ready=$null
    try {
        for($retry=0;$retry -lt 30;$retry++) {
            try {$ready=[Threading.EventWaitHandle]::OpenExisting('Local\DroverPhoenix.TestLoaderBlocked');break} catch {Start-Sleep -Milliseconds 50}
        }
        if(-not $ready -or -not $ready.WaitOne(1000)) {throw 'Slow-loader fixture did not become ready.'}
        $monitor=Start-Process -FilePath $launcher -WindowStyle Hidden -PassThru
        Start-Sleep -Milliseconds 900
        Require-Exit $launcher '--stop'
        $monitor.Refresh()
        if(-not $monitor.HasExited) {throw 'Stop returned while the monitor was still loading a DLL.'}
        Write-Output 'PASS: stop waits for a monitor whose DLL load is delayed.'
    } finally {
        if($ready) {$ready.Dispose()}
        if(-not $blockedFixture.HasExited) {Stop-Process -Id $blockedFixture.Id -ErrorAction SilentlyContinue}
        $blockedFixture.WaitForExit()
        if($monitor -and -not $monitor.HasExited) {Stop-Process -Id $monitor.Id -ErrorAction SilentlyContinue}
    }
    $fixture=Start-Process -FilePath (Join-Path $fixtureDirectory 'DiscordDevelopment.exe') -WindowStyle Hidden -PassThru
    try {
        Require-Exit $launcher '--once'
        $live=Get-Process -Id $fixture.Id -ErrorAction Stop
        if(-not ($live.Modules | Where-Object {$_.FileName -eq (Join-Path $installDirectory 'PhoenixDroverBridge.dll')})) {throw 'Bridge not loaded into the controlled fixture.'}
        Require-Exit $launcher '--in-use' 1
        Require-Exit (Join-Path $installDirectory 'Uninstall.exe') ('/S _?='+$installDirectory) 2
        if(-not (Test-Path -LiteralPath $launcher)) {throw 'Blocked uninstall removed files.'}
        Write-Output 'PASS: selected process receives bridge; uninstall blocked while DLL is loaded.'
    } finally {
        if(-not $fixture.HasExited) {Stop-Process -Id $fixture.Id -ErrorAction SilentlyContinue}
        $fixture.WaitForExit()
    }
    [IO.File]::WriteAllText((Join-Path $installDirectory 'keep-me.txt'),'Unrelated file: preserve on uninstall.')
    Require-Exit (Join-Path $installDirectory 'Uninstall.exe') '/S'
    for($retry=0;$retry -lt 30 -and (Test-Path -LiteralPath $launcher);$retry++) {Start-Sleep -Milliseconds 100}
    if(Test-Path -LiteralPath $launcher) {throw 'Uninstall left its launcher.'}
    if(-not (Test-Path -LiteralPath (Join-Path $installDirectory 'keep-me.txt'))) {throw 'Uninstall removed an unrelated file.'}
    if(Test-Path 'HKCU:\Software\DroverPhoenix') {throw 'Uninstall left its installation registry key.'}
    Write-Output 'PASS: uninstall removes only helper files and registry entries.'
} finally {Pop-Location}
