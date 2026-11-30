#Requires -Version 5.1
$ErrorActionPreference = 'Stop'

if ($PSVersionTable.PSVersion.Major -ne 5) {
    throw "This test must run in Windows PowerShell 5.1; got $($PSVersionTable.PSVersion)."
}

$repoRoot = Split-Path -Parent $PSScriptRoot
$winFlasher = Join-Path $repoRoot 'scripts\windows\PB626.ps1'
$cmdFile = Join-Path $repoRoot 'scripts\windows\PB626.cmd'
$usbNameHelper = Join-Path $repoRoot 'scripts\windows\Set-PB626UsbName.ps1'
foreach ($path in @($winFlasher, $usbNameHelper)) {
    $tokens = $null
    $parseErrors = $null
    [void][System.Management.Automation.Language.Parser]::ParseFile(
        $path, [ref]$tokens, [ref]$parseErrors
    )
    if ($parseErrors.Count) {
        throw "PowerShell 5.1 parser errors in $path : $($parseErrors -join '; ')"
    }
}

$cmdText = [IO.File]::ReadAllText($cmdFile)
if ($cmdText -notmatch 'powershell\.exe' -or $cmdText -match 'pwsh\.exe') { throw 'PB626.cmd must launch built-in Windows PowerShell.' }

# Execute actual console script in a child Windows PowerShell 5.1 process:
# missing files and invalid profile must fail without requesting UAC.
$temp=Join-Path ([IO.Path]::GetTempPath()) ('pb626-menu-'+[guid]::NewGuid().ToString('N'))
try {
    $null=New-Item -ItemType Directory -Path $temp
    Copy-Item -LiteralPath $winFlasher -Destination (Join-Path $temp 'PB626.ps1')
    $scriptPath=Join-Path $temp 'PB626.ps1'
    $engine=Join-Path $PSHOME 'powershell.exe'
    $output=@(& $engine -NoProfile -NonInteractive -ExecutionPolicy Bypass -File $scriptPath -Action Validate)
    if ($LASTEXITCODE -eq 0 -or ($output -join ' ') -notmatch 'ERROR') { throw 'Missing profile was not rejected' }
    Set-Content -LiteralPath (Join-Path $temp 'PROFILE') -Value 'standard' -Encoding ASCII
    $output=@(& $engine -NoProfile -NonInteractive -ExecutionPolicy Bypass -File $scriptPath -Action Bootloader)
    if ($LASTEXITCODE -eq 0 -or ($output -join ' ') -notmatch 'Use Install to update the paired') { throw 'Paired firmware allowed isolated BT0 update' }
    Set-Content -LiteralPath (Join-Path $temp 'PROFILE') -Value 'invalid' -Encoding ASCII
    $output=@(& $engine -NoProfile -NonInteractive -ExecutionPolicy Bypass -File $scriptPath -Action Validate)
    if ($LASTEXITCODE -eq 0 -or ($output -join ' ') -notmatch 'Unknown firmware profile') { throw 'Invalid profile allowed' }
} finally { Remove-Item -LiteralPath $temp -Recurse -Force }
Write-Host 'WINDOWS CONSOLE OFFLINE FAILURE PATHS PASS' -ForegroundColor Green

# Expected negative child exits have already been asserted above.
exit 0
