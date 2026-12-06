param([string]$GccDirectory, [string]$NsisPath)
$ErrorActionPreference='Stop'
$project=Split-Path $PSScriptRoot -Parent
function Resolve-Compiler([string]$Name) {
    if($GccDirectory) { return Join-Path $GccDirectory $Name }
    return (Get-Command $Name -ErrorAction Stop).Source
}
$gcc=Resolve-Compiler 'gcc.exe'
$windres=Resolve-Compiler 'windres.exe'
# windres invokes the GCC preprocessor as a child process.
$env:PATH=(Split-Path $gcc -Parent)+';'+$env:PATH
if(-not $NsisPath) {
    $command=Get-Command makensis.exe -ErrorAction SilentlyContinue
    if($command) {$NsisPath=$command.Source}
    else {$NsisPath=Join-Path ${env:ProgramFiles(x86)} 'NSIS\makensis.exe'}
}
if(-not (Test-Path -LiteralPath $NsisPath)) {throw 'NSIS makensis.exe not found. Pass -NsisPath.'}
Push-Location $project
try {
    New-Item -ItemType Directory -Path build,dist -Force | Out-Null
    & './scripts/prepare-sunbird.ps1'
    $phoenix=Get-Content -LiteralPath vendor/phoenix.json -Raw | ConvertFrom-Json
    $phoenixHeader='#define PHOENIX_SETUP_URL L"'+$phoenix.url+'"'+"`n"+'#define PHOENIX_SETUP_SHA256 "'+$phoenix.sha256+'"'+"`n"+'#define PHOENIX_SETUP_BYTES '+$phoenix.bytes+'ULL'+"`n"
    [IO.File]::WriteAllText((Join-Path $project 'build/phoenix_config.h'),$phoenixHeader,(New-Object Text.UTF8Encoding $false))
    & $windres src/app.rc -O coff -o build/app.res
    if($LASTEXITCODE) {throw 'Resource build failed.'}
    & $gcc -std=c11 -Wall -Wextra -Werror -O2 -s -static -municode -mwindows -Ibuild src/launcher.c src/sunbird.c src/phoenix.c build/app.res -lshell32 -lversion -lwinhttp -lbcrypt -o build/DroverPhoenix.exe
    if($LASTEXITCODE) {throw 'Launcher build failed.'}
    & $gcc -std=c11 -Wall -Wextra -Werror -O2 -s -static -shared src/bridge.c -lws2_32 -o build/PhoenixDroverBridge.dll
    if($LASTEXITCODE) {throw 'Bridge build failed.'}
    # Fresh non-secret padding, never copied from a Discord session or profile.
    $padding=New-Object byte[] 1200
    $random=[Security.Cryptography.RandomNumberGenerator]::Create()
    try {$random.GetBytes($padding)} finally {$random.Dispose()}
    [IO.File]::WriteAllBytes((Join-Path $project 'build/drover-packet.bin'),$padding)
    & $NsisPath /V2 installer/setup.nsi
    if($LASTEXITCODE) {throw 'Installer build failed.'}
    $setup=Get-Item dist/DroverPhoenix-Setup-0.1.2-x64.exe
    $checksum=(Get-FileHash -LiteralPath $setup.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
    [IO.File]::WriteAllText((Join-Path $project 'dist/SHA256SUMS.txt'),"$checksum  $($setup.Name)`n",(New-Object Text.UTF8Encoding $false))
    Write-Output "Built $($setup.Name)"
} finally {Pop-Location}
