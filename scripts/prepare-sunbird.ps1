$ErrorActionPreference='Stop'
$project=Split-Path $PSScriptRoot -Parent
$metadata=Get-Content -LiteralPath (Join-Path $project 'vendor/sunbird.json') -Raw | ConvertFrom-Json
$destination=Join-Path $project 'build/sunbird'
New-Item -ItemType Directory -Path $destination -Force | Out-Null
function Verified-Download([string]$Url,[string]$Hash,[string]$Name) {
    $path=Join-Path $destination $Name
    if(Test-Path -LiteralPath $path) {
        if((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -eq $Hash) {return}
    }
    $temporary=$path+'.download'
    try {
        Invoke-WebRequest -Uri $Url -OutFile $temporary
        if((Get-FileHash -LiteralPath $temporary -Algorithm SHA256).Hash -ne $Hash) {throw "Official Sunbird download hash mismatch: $Name"}
        Move-Item -LiteralPath $temporary -Destination $path -Force
    } finally {
        if(Test-Path -LiteralPath $temporary) {Remove-Item -LiteralPath $temporary}
    }
}
Verified-Download $metadata.launcher_url $metadata.launcher_sha256 'sunbird.exe'
Verified-Download $metadata.loader_url $metadata.loader_sha256 'phoenix.dll'
Copy-Item -LiteralPath (Join-Path $project 'vendor/LICENSE-Sunbird.txt') -Destination (Join-Path $destination 'LICENSE-Sunbird.txt') -Force
[IO.File]::WriteAllText((Join-Path $destination 'version.txt'),$metadata.loader_version,(New-Object Text.UTF8Encoding $false))
$notice="Sunbird, unmodified Windows x64 launcher $($metadata.launcher_version) and loader $($metadata.loader_version).`nCopyright Sunbird contributors. Licensed under EUPL-1.2; see LICENSE-Sunbird.txt.`nCorresponding source: $($metadata.source_url)`nProject: https://github.com/sunbird-tools/sunbird`nBundled as a separate, optional component by Phoenix Drover. No Sunbird source or binaries have been modified.`n"
[IO.File]::WriteAllText((Join-Path $destination 'NOTICE-PhoenixDrover.txt'),$notice,(New-Object Text.UTF8Encoding $false))
Write-Output 'Verified official Sunbird launcher and loader prepared.'
