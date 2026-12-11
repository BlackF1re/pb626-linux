# Windows PowerShell 5.1+. Calibration uses portable Python; qualification does not.
[CmdletBinding()]
param(
    [ValidateSet('Qualify','Calibrate','Validate')][string]$Action = 'Qualify',
    [string]$State = '',
    [switch]$MeasurePower,
    [ValidateSet('hang','kernel','retry')][string]$Pending,
    [ValidateSet('nominal','individual','distribution')][string]$Profile = 'individual',
    [string]$Port = '',
    [switch]$ValidateOnly
)
$ErrorActionPreference = 'Stop'
$kit = $PSScriptRoot
if ($ValidateOnly) { $Action = 'Validate' }
if ($Action -eq 'Calibrate') {
    $arguments = @('-B', (Join-Path $kit 'pb626-uv-lab.py'), 'run', '--kit', $kit)
    if ($Port) { $arguments += @('--port', $Port) }
    if ($State) { $arguments += @('--state', $State) }
    if ($MeasurePower) { $arguments += '--measure-power' }
    if ($Pending) { $arguments += @('--pending', $Pending) }
    & (Join-Path $kit 'host\python\python.exe') @arguments
    exit $LASTEXITCODE
}
if ($State -or $MeasurePower -or $Pending) { throw 'Calibration options require -Action Calibrate.' }
$ValidateOnly = $Action -eq 'Validate'
$serial = $null
$tmp = $null
$log = $null
$script:rx = ''
$script:passed = $false
function Note([string]$s) { Write-Host $s; if ($null -ne $log) { $log.WriteLine($s) } }
function Hash([string]$path) { (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant() }
function KitFile([string]$name) { Join-Path $kit ($name.Replace('/','\')) }
function Fel([string[]]$a, [int]$seconds = 40, [switch]$Execute) {
    $psi = [Diagnostics.ProcessStartInfo]::new()
    $psi.FileName = $felExe
    $psi.WorkingDirectory = $tmp
    $psi.Arguments = $a -join ' '
    $psi.UseShellExecute = $false
    $psi.RedirectStandardOutput = $true
    $psi.RedirectStandardError = $true
    $psi.CreateNoWindow = $true
    $proc = [Diagnostics.Process]::Start($psi)
    try {
        $out = $proc.StandardOutput.ReadToEndAsync(); $err = $proc.StandardError.ReadToEndAsync()
        if (-not $proc.WaitForExit($seconds * 1000)) {
            try { $proc.Kill() } catch {}
            if ($Execute) { Note 'FEL execute timed out; checking ACM only. Do not repeat SPL.'; return '' }
            throw 'FEL timeout; cold power-cycle required.'
        }
        $proc.WaitForExit()
        $output = $out.Result + $err.Result
        if ($proc.ExitCode -ne 0 -and -not $Execute) { throw ('FEL failed: ' + $output) }
        if ($Execute) { Note ('Execute returned ' + $proc.ExitCode) }
        return $output
    } finally { $proc.Dispose() }
}
function Upload([string]$file, [long]$base, [string]$label) {
    [byte[]]$data = [IO.File]::ReadAllBytes($file)
    for ($offset = 0; $offset -lt $data.Length; $offset += 65536) {
        $length = [Math]::Min(65536, $data.Length - $offset)
        [byte[]]$block = New-Object byte[] $length
        [Array]::Copy($data, $offset, $block, 0, $length)
        $chunk = Join-Path $tmp 'chunk.bin'; $back = Join-Path $tmp 'readback.bin'
        [IO.File]::WriteAllBytes($chunk, $block)
        if (Test-Path -LiteralPath $back) { Remove-Item -LiteralPath $back }
        $address = '0x{0:x8}' -f ($base + $offset)
        $null = Fel @('write',$address,'chunk.bin','read',$address,[string]$length,'readback.bin')
        if (-not (Test-Path -LiteralPath $back) -or (Hash $back) -ne (Hash $chunk)) { throw "RAM verify failed at $address" }
        $done = $offset + $length
        if ($done % 1048576 -eq 0 -or $done -eq $data.Length) { Note "$label $done/$($data.Length) bytes verified" }
    }
}
function Read-Until([string]$pattern, [int]$seconds, [switch]$Activity) {
    $timer = [Diagnostics.Stopwatch]::StartNew()
    while ($timer.Elapsed.TotalSeconds -lt $seconds) {
        $part = $serial.ReadExisting()
        if ($part.Length -gt 0) {
            $log.Write($part); Write-Host -NoNewline $part
            $script:rx += $part
        }
        while (($i = $script:rx.IndexOf([char]10)) -ge 0) {
            $line = $script:rx.Substring(0,$i).TrimEnd([char]13)
            $script:rx = $script:rx.Substring($i+1)
            if ($line -eq "Q_PASS $Profile fixed=18 pairs=306 random=50 ondemand=75") { $script:passed = $true }
            if ($Activity -and $line -match '^(Q_(STAGE|FIXED_PASS|PAIR_PASS|RANDOM_PASS|ONDEMAND_PASS|TEMP|ERROR|FAIL|KERNEL_FAULT|PASS|GOV|RESIDENCY)|UV_STRESS_OK)\b') { $timer.Restart() }
            if ($line -match $pattern) { return $line }
        }
        if ($script:rx.Length -gt 1048576) { throw 'Serial line too long' }
        Start-Sleep -Milliseconds 50
    }
    throw 'No expected response / progress. STOP; cold power-cycle. Do not retry in this boot.'
}
function Send-Checked([string]$command, [int]$seconds = 20) {
    $tag = 'QACK_' + [Guid]::NewGuid().ToString('N')
    $serial.Write($command + '; rc=$?; printf ''\n' + $tag + '=%s\n'' "$rc"' + [char]10)
    $reply = Read-Until ('^' + $tag + '=[0-9]+$') $seconds
    if ($reply -ne ($tag + '=0')) { throw "Target command failed: $reply" }
}
try {
    $manifest = @{}
    foreach ($line in (Get-Content -LiteralPath (KitFile 'SHA256SUMS'))) {
        if ($line -notmatch '^([0-9a-fA-F]{64})\s+\*?(?:\./)?(.+)$') { throw 'Invalid manifest row' }
        $name = $Matches[2]; $digest = $Matches[1].ToLowerInvariant()
        if ($name -match '(^/|\\|:|(^|/)\.\.(/|$))' -or $manifest.ContainsKey($name)) { throw 'Invalid or duplicate manifest path' }
        $manifest[$name] = $digest
        if ((Hash (KitFile $name)) -ne $digest) { throw "Kit SHA256 mismatch: $name" }
    }
    foreach ($name in @('HardwareLab.ps1','recovery/BUILD-COMMIT','recovery/pb626-uv.dtb','recovery/pb626-megi-zImage','recovery/pb626-megi-initramfs.cpio.gz','host/direct-entry.bin','host/sunxi-fel.exe','fel-inputs/pb626-spl.bin',"profiles/$Profile.txt")) {
        if (-not $manifest.ContainsKey($name)) { throw "Missing manifest file: $name" }
    }
    $revision = (Get-Content -Raw -LiteralPath (KitFile 'recovery/BUILD-COMMIT')).Trim()
    if ($revision -notmatch '^[0-9a-f]{40}$') { throw 'Invalid build revision' }
    $spl = KitFile 'fel-inputs/pb626-spl.bin'; $entry = KitFile 'host/direct-entry.bin'
    if ((Get-Item -LiteralPath $spl).Length -ne 24576 -or (Hash $spl) -ne '7543ab1379d19cd07cd01e7ea3ff7d257aada22f770d0e937a6ae0605732a38f') { throw 'SPL pin mismatch' }
    if ((Get-Item -LiteralPath $entry).Length -ne 52 -or (Hash $entry) -ne '1a0044b4533ce91bb1f19f5fef9f1356242d3855cadd4087cc1c6a6ac22a21dd') { throw 'Entry pin mismatch' }
    $kernel = KitFile 'recovery/pb626-megi-zImage'; $tree = KitFile 'recovery/pb626-uv.dtb'; $ram = KitFile 'recovery/pb626-megi-initramfs.cpio.gz'
    if ((Get-Item -LiteralPath $kernel).Length -ge 0x1200000 -or (Get-Item -LiteralPath $tree).Length -ge 0x1e00000 -or (Get-Item -LiteralPath $ram).Length -ge 4194304) { throw 'RAM payload too large' }
    # The lab build's Python validator independently checks the DTB structure in CI.
    # This no-Python launcher accepts only the matching, hash-verified lab kit.
    $dtbs = @(Get-ChildItem -LiteralPath (KitFile 'recovery') -Filter '*.dtb')
    if ($dtbs.Count -ne 1 -or $dtbs[0].Name -ne 'pb626-uv.dtb') { throw 'Not an isolated lab kit' }
    if ($ValidateOnly) { Note "Verified Hardware Lab kit $revision"; return }
    $logPath = Join-Path $kit ("qualification-$Profile-" + (Get-Date -Format 'yyyyMMdd-HHmmss') + '.log')
    $log = [IO.StreamWriter]::new($logPath, $false, [Text.UTF8Encoding]::new($false))
    $log.AutoFlush = $true
    Note "Hardware Lab qualification | $revision | $Profile | $(Get-Date -Format o)"
    $felExe = KitFile 'host/sunxi-fel.exe'
    $tmp = Join-Path ([IO.Path]::GetTempPath()) ('pb626-hardware-lab-' + [Guid]::NewGuid().ToString('N'))
    $null = New-Item -ItemType Directory -Path $tmp
    Copy-Item -LiteralPath $spl -Destination (Join-Path $tmp 'spl.bin')
    Note 'Kit verified. Close PuTTY. Cold power-cycle the reader, hold Menu and connect USB for FEL.'
    Note 'Press Enter once cold FEL is ready. Never repeat SPL in the same power cycle.'
    $null = Read-Host
    $probe = Fel @('version') 15
    Note $probe
    if ($probe -notmatch 'AWUSBFEX soc=00001625\(A13\)') { throw 'Not A13 FEL' }
    $oldEnv = $env:PB626_FEL_KEEP_MMU_OFF
    try { $env:PB626_FEL_KEEP_MMU_OFF = '1'; Note (Fel @('-v','version','spl','spl.bin','version') 40) }
    finally { $env:PB626_FEL_KEEP_MMU_OFF = $oldEnv }
    Upload $kernel 0x42000000 'Kernel'; Upload $tree 0x43200000 'Lab DTB'; Upload $ram 0x45000000 'Initramfs'; Upload $entry 0x41000000 'Entry'
    $null = Fel @('-v','version','execute','0x41000000') 25 -Execute
    Note 'Waiting for USB ACM...'
    $timer = [Diagnostics.Stopwatch]::StartNew()
    $selected = $null
    while ($timer.Elapsed.TotalSeconds -lt 90) {
        $ports = @(Get-CimInstance Win32_PnPEntity | Where-Object { $_.PNPDeviceID -match 'VID_0525&PID_A4A7' -and $_.Name -match '\(COM\d+\)' } | ForEach-Object { if ($_.Name -match '\((COM\d+)\)') { $Matches[1] } } | Sort-Object -Unique)
        if ($Port) { if ($ports -contains $Port) { $selected = $Port; break } }
        elseif ($ports.Count -eq 1) { $selected = $ports[0]; break }
        elseif ($ports.Count -gt 1) { throw 'Multiple UV ACM ports. Specify -Port COMx.' }
        Start-Sleep -Seconds 1
    }
    if (-not $selected) { throw 'UV ACM not found. Do not repeat SPL.' }
    $serial = [IO.Ports.SerialPort]::new($selected,115200,[IO.Ports.Parity]::None,8,[IO.Ports.StopBits]::One)
    $serial.Handshake = [IO.Ports.Handshake]::None; $serial.DtrEnable = $true; $serial.RtsEnable = $false
    $serial.WriteTimeout = 5000; $serial.Open()
    Start-Sleep -Milliseconds 500
    $serial.Write([string][char]10)
    Send-Checked ('test "$(cat /etc/pb626-image-id)" = pb626-hardware-lab-v1 && test "$(cat /etc/pb626-uv-build)" = ' + $revision + ' && test "$(tr -d ''\000'' </sys/firmware/devicetree/base/chosen/pb626,emmc-backup)" = uv-lab-v2 && test ! -e /sys/firmware/devicetree/base/chosen/pb626,emmc-root')
    # Embedded script and tables are covered by the initramfs hash.
    Note 'Beginning full qualification. No automatic retries or voltage changes after failure.'
    $serial.Write("sh /usr/libexec/pb626-qualify.sh $revision $Profile" + '; rc=$?; printf ''\nQ_EXIT=%s\n'' "$rc"' + [char]10)
    $result = Read-Until '^Q_EXIT=[0-9]+$' 90 -Activity
    if ($result -ne 'Q_EXIT=0' -or -not $script:passed) { throw 'Qualification failed or incomplete.' }
    Note 'PASS: all scheduled tests finished. Cold power-cycle to return to stock. Native storage unchanged.'
} catch {
    Note ('STOP: ' + $_.Exception.Message)
    if (-not $ValidateOnly) { Note 'Do not issue more commands to the reader. Cold power-cycle before any new trial.' }
    exit 1
} finally {
    if ($null -ne $serial) { $serial.Dispose() }
    if ($null -ne $tmp -and (Test-Path -LiteralPath $tmp)) { Remove-Item -LiteralPath $tmp -Recurse -Force }
    if ($null -ne $log) { Note "Log: $logPath"; $log.Dispose() }
}
