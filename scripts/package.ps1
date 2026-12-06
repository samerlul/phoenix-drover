$ErrorActionPreference='Stop'
$project=Split-Path $PSScriptRoot -Parent
$version='0.1.2'
$dist=Join-Path $project 'dist'
$setup=Join-Path $dist "DroverPhoenix-Setup-$version-x64.exe"
$zipPath=Join-Path $dist "DroverPhoenix-Source-$version.zip"
if(-not (Test-Path -LiteralPath $setup)) {throw 'Build the installer first.'}
$files=@()
foreach($directory in @('src','installer','scripts','tests','vendor','.github')) {
    $path=Join-Path $project $directory
    if(Test-Path -LiteralPath $path) {$files+=Get-ChildItem -LiteralPath $path -Recurse -File}
}
foreach($name in @('README.md','LICENSE','.gitignore')) {$files+=Get-Item -LiteralPath (Join-Path $project $name)}
$privatePattern='(?i)C:\\Users\\[^\\\s"'']+|gh[pousr]_[A-Za-z0-9_]{20,}|mfa\.[A-Za-z0-9_-]{30,}|-----BEGIN (?:RSA |EC |OPENSSH )?PRIVATE KEY|(?:api[_-]?key|authorization)\s*[:=]\s*["''][A-Za-z0-9_./+-]{20,}'
foreach($file in $files) {
    if([regex]::IsMatch([IO.File]::ReadAllText($file.FullName),$privatePattern)) {throw "Sensitive data scan failed: $($file.Name)"}
}
foreach($name in @('DroverPhoenix.exe','PhoenixDroverBridge.dll')) {
    $data=[IO.File]::ReadAllBytes((Join-Path $project ('build/'+$name)))
    foreach($encoding in @([Text.Encoding]::ASCII,[Text.Encoding]::Unicode)) {
        if([regex]::IsMatch($encoding.GetString($data),'(?i)C:\\Users\\|gh[pousr]_[A-Za-z0-9_]{20,}|-----BEGIN (?:RSA |EC |OPENSSH )?PRIVATE KEY')) {throw "Binary privacy scan failed: $name"}
    }
}
Add-Type -AssemblyName System.IO.Compression
$stream=[IO.File]::Open($zipPath,[IO.FileMode]::Create)
$zip=[IO.Compression.ZipArchive]::new($stream,[IO.Compression.ZipArchiveMode]::Create)
try {
    foreach($file in $files) {
        $relative=$file.FullName.Substring($project.Length+1).Replace('\','/')
        $entry=$zip.CreateEntry('DroverPhoenix/'+$relative,[IO.Compression.CompressionLevel]::Optimal)
        $output=$entry.Open();$input=[IO.File]::OpenRead($file.FullName)
        try {$input.CopyTo($output)} finally {$input.Dispose();$output.Dispose()}
    }
} finally {$zip.Dispose();$stream.Dispose()}
$lines=foreach($path in @($setup,$zipPath)) {
    $hash=(Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant()
    "$hash  $([IO.Path]::GetFileName($path))"
}
[IO.File]::WriteAllText((Join-Path $dist "DroverPhoenix-SHA256SUMS-$version.txt"),(($lines -join "`n")+"`n"),(New-Object Text.UTF8Encoding $false))
Write-Output "Packaged v$version; source and custom binaries passed privacy scans."
