param([Parameter(Mandatory=$true)][string]$Launcher)
$ErrorActionPreference = 'Stop'
function Run([string[]]$Arguments) {
    $process = Start-Process -FilePath $Launcher -ArgumentList $Arguments -PassThru -Wait
    return $process.ExitCode
}
if ((Run @('--check')) -eq 0) { throw 'A missing configuration was accepted.' }
if ((Run @('--validate-folder', '"C:\Windows\System32"')) -eq 0) { throw 'A non-Phoenix folder was accepted.' }
Write-Output 'PASS: missing configuration and non-Phoenix targets rejected.'
