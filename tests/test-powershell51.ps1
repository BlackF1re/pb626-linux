#Requires -Version 5.1
param([string]$KitDir)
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
# Guard the ordering and sound coverage without opening a real input dialog.
$ast=[System.Management.Automation.Language.Parser]::ParseFile($winFlasher,[ref]$tokens,[ref]$parseErrors)
$promptCalls=@($ast.FindAll({param($n) $n -is [System.Management.Automation.Language.CommandAst] -and $n.GetCommandName() -eq 'Read-Host'},$true))
if ($promptCalls.Count -ne 2) { throw 'Interactive prompts must use Read-Prompt.' }
foreach ($call in $promptCalls) {
    $parent=$call.Parent
    while ($parent -and $parent -isnot [System.Management.Automation.Language.FunctionDefinitionAst]) { $parent=$parent.Parent }
    if (!$parent -or $parent.Name -ne 'Read-Prompt') { throw 'Unsounded prompt found.' }
}
$source=[IO.File]::ReadAllText($winFlasher)
$approval=$source.IndexOf('STEP 0 / Personalization and approval')
$verify=$source.IndexOf('$verifyWatch=[Diagnostics.Stopwatch]::StartNew()')
$fel=$source.IndexOf('if (!$UseRunningRecovery) { Start-ColdRecovery }')
if ($approval -lt 0 -or $verify -le $approval -or $fel -le $verify) { throw 'Install prompt ordering regressed.' }
if ($KitDir) {
    $kit=(Resolve-Path -LiteralPath $KitDir).Path
    # Load only the function under test, never execute the launcher or use
    # real credentials. Exercise the actual bundled OpenSSL and Python pipe.
    $hashFunction=$ast.Find({param($n) $n -is [System.Management.Automation.Language.FunctionDefinitionAst] -and $n.Name -eq 'Get-InstallHash'},$true)
    if (!$hashFunction) { throw 'Missing hash preparation function' }
    . ([scriptblock]::Create($hashFunction.Extent.Text))
    $pipeFunction=$ast.Find({param($n) $n -is [System.Management.Automation.Language.FunctionDefinitionAst] -and $n.Name -eq 'Invoke-PreparedPython'},$true)
    if (!$pipeFunction) { throw 'Missing byte-exact stdin transport' }
    . ([scriptblock]::Create($pipeFunction.Extent.Text))
    $fixture='PB626-test-'+[char]0x044F
    $secure=ConvertTo-SecureString $fixture -AsPlainText -Force
    try { $hash=Get-InstallHash $secure (Join-Path $kit 'host\openssl.exe') }
    finally { $secure.Dispose() }
    $code='import sys, pathlib, importlib, subprocess; kit=pathlib.Path(sys.argv[1]); sys.path.insert(0,str(kit)); d=importlib.import_module("install-direct"); h=d.prepared_password(sys.stdin.buffer); salt=h.split(b"$")[2].decode("ascii"); expected=subprocess.check_output([str(kit/"host/openssl.exe"),"passwd","-6","-salt",salt,"-stdin"],input=("PB626-test-"+chr(0x044f)+"\n").encode("utf-8")).strip(); assert h.strip()==expected'
    $oldEncoding=$OutputEncoding
    try {
        $OutputEncoding=[Text.Encoding]::ASCII
        # Write the test program to a temporary file: Windows PowerShell
        # native quoting for Python -c varies between host versions.
        $tmp=Join-Path ([IO.Path]::GetTempPath()) ('pb626-prepared-'+[guid]::NewGuid().ToString('N')+'.py')
        [IO.File]::WriteAllText($tmp,$code,[Text.Encoding]::ASCII)
        $codeResult=Invoke-PreparedPython (Join-Path $kit 'host\python\python.exe') @($tmp,$kit) $hash
        if ($codeResult -ne 0) { throw 'Actual prepared-password handoff failed.' }
    } finally {
        $OutputEncoding=$oldEncoding
        $hash=$null
        if ($tmp) { Remove-Item -LiteralPath $tmp -Force -ErrorAction SilentlyContinue }
    }
    Write-Host 'WINDOWS PASSWORD HASH AND STDIN HANDOFF PASS' -ForegroundColor Green
}
Write-Host 'WINDOWS CONSOLE OFFLINE FAILURE PATHS PASS' -ForegroundColor Green

# Expected negative child exits have already been asserted above.
exit 0
