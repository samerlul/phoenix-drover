param([Parameter(Mandatory=$true)][string]$Launcher)
$ErrorActionPreference='Stop'
$testRoot=Join-Path (Split-Path $Launcher -Parent) ('sunbird-copy-'+[Guid]::NewGuid().ToString('N'))
$stage=Join-Path $testRoot 'stage'
$bundle=Join-Path $stage 'sunbird'
$destination=Join-Path $testRoot 'Installed Sunbird'
New-Item -ItemType Directory -Path $bundle -Force | Out-Null
$support=Join-Path $stage 'InstallerSupport.exe'
Copy-Item -LiteralPath $Launcher -Destination $support
$names=@('sunbird.exe','phoenix.dll','version.txt','LICENSE-Sunbird.txt','NOTICE-PhoenixDrover.txt')
foreach($name in $names) {[IO.File]::WriteAllText((Join-Path $bundle $name),"Fixture: $name")}
function Install-To([string]$Path,[int]$Expected=0) {
    $process=Start-Process -FilePath $support -ArgumentList ('--install-sunbird "'+$Path+'"') -WindowStyle Hidden -PassThru -Wait
    if($process.ExitCode -ne $Expected) {throw "Sunbird installation exit $($process.ExitCode), expected $Expected."}
}
Install-To $destination
foreach($name in $names) {
    if([IO.File]::ReadAllText((Join-Path $destination $name)) -ne "Fixture: $name") {throw "Missing or changed bundled file: $name"}
}
Write-Output 'PASS: Sunbird and attribution files preinstalled into a fresh folder.'
[IO.File]::WriteAllText((Join-Path $destination 'sunbird.exe'),'Existing installation: keep unchanged.')
[IO.File]::WriteAllText((Join-Path $destination 'preferences.ini'),'Existing user settings.')
Install-To $destination
if([IO.File]::ReadAllText((Join-Path $destination 'sunbird.exe')) -ne 'Existing installation: keep unchanged.') {throw 'Existing Sunbird overwritten.'}
if([IO.File]::ReadAllText((Join-Path $destination 'preferences.ini')) -ne 'Existing user settings.') {throw 'Existing settings changed.'}
Write-Output 'PASS: existing Sunbird and user settings preserved.'
$partial=Join-Path $testRoot 'Partial Existing Folder'
New-Item -ItemType Directory -Path $partial | Out-Null
[IO.File]::WriteAllText((Join-Path $partial 'phoenix.dll'),'Preserve pre-existing file.')
Install-To $partial 2
if(Test-Path -LiteralPath (Join-Path $partial 'sunbird.exe')) {throw 'Failed install left newly copied executable.'}
if([IO.File]::ReadAllText((Join-Path $partial 'phoenix.dll')) -ne 'Preserve pre-existing file.') {throw 'Rollback changed existing file.'}
Write-Output 'PASS: partial-folder conflict rolls back new files and preserves existing files.'
