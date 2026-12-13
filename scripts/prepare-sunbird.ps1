$ErrorActionPreference='Stop'
$project=Split-Path $PSScriptRoot -Parent
$metadata=Get-Content -LiteralPath (Join-Path $project 'vendor/sunbird.json') -Raw | ConvertFrom-Json
$destination=Join-Path $project 'build/sunbird'
New-Item -ItemType Directory -Path $destination -Force | Out-Null

function Test-FileHash([string]$Path,[string]$Expected) {
    return ((Test-Path -LiteralPath $Path -PathType Leaf) -and
        ((Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash -eq $Expected))
}

function Save-VerifiedDownload([string]$Url,[string]$Hash,[string]$Path) {
    if(Test-FileHash $Path $Hash) {return}

    $temporary=$Path+'.'+[IO.Path]::GetRandomFileName()+'.download'
    try {
        Invoke-WebRequest -Uri $Url -OutFile $temporary -UseBasicParsing -TimeoutSec 120
        if(-not (Test-FileHash $temporary $Hash)) {throw "Sunbird download hash mismatch: $Url"}
        Move-Item -LiteralPath $temporary -Destination $Path -Force
    } finally {
        if(Test-Path -LiteralPath $temporary) {Remove-Item -LiteralPath $temporary}
    }
}

Save-VerifiedDownload $metadata.launcher_url $metadata.launcher_sha256 (Join-Path $destination 'sunbird.exe')
$loader=Join-Path $destination 'phoenix.dll'
if(-not (Test-FileHash $loader $metadata.loader_sha256)) {
    $tar=(Join-Path ([Environment]::SystemDirectory) 'tar.exe')
    $archive=Join-Path $project "build/sunbird-$($metadata.launcher_version)-site.tar.gz"
    Save-VerifiedDownload $metadata.loader_archive_url $metadata.loader_archive_sha256 $archive

    $staging=Join-Path $destination ([IO.Path]::GetRandomFileName())
    New-Item -ItemType Directory -Path $staging | Out-Null
    $extracted=Join-Path $staging ([IO.Path]::GetFileName($metadata.loader_archive_member))
    try {
        & $tar -xf $archive -C $staging --strip-components 1 -- $metadata.loader_archive_member
        if($LASTEXITCODE -ne 0) {throw 'Could not extract the Sunbird runtime from the release archive.'}
        if(-not (Test-FileHash $extracted $metadata.loader_sha256)) {throw 'Sunbird runtime hash mismatch.'}
        Move-Item -LiteralPath $extracted -Destination $loader -Force
    } finally {
        if(Test-Path -LiteralPath $extracted -PathType Leaf) {Remove-Item -LiteralPath $extracted}
        [IO.Directory]::Delete($staging)
    }
}

Copy-Item -LiteralPath (Join-Path $project 'vendor/LICENSE-Sunbird.txt') -Destination (Join-Path $destination 'LICENSE-Sunbird.txt') -Force
[IO.File]::WriteAllText((Join-Path $destination 'version.txt'),$metadata.loader_version,(New-Object Text.UTF8Encoding $false))
$notice="Sunbird, unmodified Windows x64 launcher $($metadata.launcher_version) and loader $($metadata.loader_version).`nCopyright Sunbird contributors. Licensed under EUPL-1.2; see LICENSE-Sunbird.txt.`nCorresponding source: $($metadata.source_url)`nProject: https://github.com/sunbird-tools/sunbird`nBundled as a separate, optional component by Phoenix Drover. No Sunbird source or binaries have been modified.`n"
[IO.File]::WriteAllText((Join-Path $destination 'NOTICE-PhoenixDrover.txt'),$notice,(New-Object Text.UTF8Encoding $false))
Write-Output 'Verified official Sunbird launcher and loader prepared.'
